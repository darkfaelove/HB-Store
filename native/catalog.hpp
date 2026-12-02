#pragma once
#include <string>
#include <vector>

namespace hb {
enum class Source { VitaDB, CBPS };
struct Entry {
    std::string id, name, author, version, description, url, data_url;
};
constexpr const char *VITADB_URL =
    "https://www.rinnegatamante.eu/vitadb/list_hbs_json.php";
constexpr const char *CBPS_URL =
    "https://raw.githubusercontent.com/KuromeSan/cbps-db/master/cbpsdb.csv";
bool https_url(const std::string &url);
bool parse_catalog(Source source, const std::string &body,
                   std::vector<Entry> &out, std::string &error);
std::vector<std::vector<std::string>> parse_csv(const std::string &body);
}
