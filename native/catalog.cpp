#include "catalog.hpp"
#include <jansson.h>
#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace hb {
bool https_url(const std::string &url) {
    if(url.size() < 9 || url.size() > 2047 || url.compare(0, 8, "https://") != 0)
        return false;
    for(unsigned char c : url)
        if(c <= 32 || c == 127 || c == '\\') return false;
    const auto end = url.find_first_of("/?#", 8);
    auto authority = url.substr(8, end == std::string::npos ? end : end - 8);
    return !authority.empty() && authority.find('@') == std::string::npos &&
           authority.front() != ':' && authority.front() != '.';
}

std::vector<std::vector<std::string>> parse_csv(const std::string &body) {
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> row;
    std::string field;
    bool quoted = false;
    for(size_t i = 0; i < body.size(); ++i) {
        char c = body[i];
        if(c == '"') {
            if(quoted && i + 1 < body.size() && body[i + 1] == '"') {
                field += '"'; ++i;
            } else quoted = !quoted;
        } else if(!quoted && c == ',') {
            row.push_back(field); field.clear();
        } else if(!quoted && (c == '\n' || c == '\r')) {
            if(c == '\r' && i + 1 < body.size() && body[i + 1] == '\n') ++i;
            row.push_back(field); field.clear();
            if(row.size() > 1) rows.push_back(row);
            row.clear();
        } else field += c;
    }
    if(quoted) return {}; // Do not use a truncated quoted record.
    if(!field.empty() || !row.empty()) {
        row.push_back(field); if(row.size() > 1) rows.push_back(row);
    }
    return rows;
}

static std::string value(const json_t *obj, const char *key) {
    auto *v = json_object_get(obj, key);
    if(json_is_string(v)) return json_string_value(v);
    if(json_is_integer(v)) return std::to_string(json_integer_value(v));
    return {};
}

bool parse_catalog(Source source, const std::string &body,
                   std::vector<Entry> &out, std::string &error) {
    std::vector<Entry> next;
    error.clear();
    if(body.size() > 12 * 1024 * 1024) { error = "Catalog exceeds 12 MiB"; return false; }
    if(source == Source::VitaDB) {
        json_error_t json_error;
        json_t *doc = json_loadb(body.data(), body.size(), JSON_REJECT_DUPLICATES, &json_error);
        if(!json_is_array(doc)) {
            if(doc) json_decref(doc);
            error = "VitaDB did not return a valid JSON catalog"; return false;
        }
        size_t index;
        json_t *obj;
        json_array_foreach(doc, index, obj) {
            if(!json_is_object(obj)) continue;
            Entry e;
            e.id = value(obj, "id"); e.name = value(obj, "name");
            e.author = value(obj, "author"); e.version = value(obj, "version");
            e.description = value(obj, "long_description");
            e.url = value(obj, "url");
            e.data_url = value(obj, "data");
            if(!e.name.empty() && https_url(e.url)) next.push_back(std::move(e));
        }
        json_decref(doc);
    } else {
        auto rows = parse_csv(body);
        if(rows.empty()) { error = "CBPS did not return a CSV catalog"; return false; }
        // Resolve the real CBPS schema by header. Column 6 is a URL mirror,
        // NOT the package type; the current type column is 14.
        std::map<std::string, size_t> columns;
        for(size_t i = 0; i < rows[0].size(); ++i) columns[rows[0][i]] = i;
        for(const char *key : {"id", "title", "credits", "download_url", "type", "depends"})
            if(!columns.count(key)) { error = "CBPS CSV schema is unsupported"; return false; }
        auto get = [&](const std::vector<std::string> &r, const char *key) -> std::string {
            const auto it = columns.find(key);
            return it != columns.end() && it->second < r.size() ? r[it->second] : "";
        };
        auto download = [&](const std::vector<std::string> &r) {
            for(const char *key : {"download_url", "download_url_mirror"}) {
                std::istringstream choices(get(r, key));
                std::string url;
                while(std::getline(choices, url, '|')) if(https_url(url)) return url;
            }
            return std::string{};
        };
        std::map<std::string, std::string> data;
        for(const auto &r : rows)
            if(get(r, "type") == "DATA" && !download(r).empty())
                data[get(r, "id")] = download(r);
        for(const auto &r : rows) {
            auto url = download(r);
            if(get(r, "type") != "VPK" || url.empty() || get(r, "visible") == "False") continue;
            Entry e;
            e.id = get(r, "id"); e.name = get(r, "title");
            e.author = get(r, "credits"); e.url = url;
            // CBPS descriptions may be URLs rather than inline text.
            e.description = get(r, "download_readme");
            auto it = data.find(get(r, "depends"));
            if(it != data.end()) e.data_url = it->second;
            if(!e.name.empty()) next.push_back(std::move(e));
        }
    }
    if(next.empty()) {
        error = source == Source::VitaDB
            ? "VitaDB returned no usable HTTPS entries; existing list kept"
            : "CBPS returned no usable HTTPS entries; existing list kept";
        return false;
    }
    std::sort(next.begin(), next.end(), [](const Entry &a, const Entry &b) {
        return a.name < b.name;
    });
    out.swap(next);
    return true;
}
}
