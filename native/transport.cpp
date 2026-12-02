#include "transport.hpp"
#include <curl/curl.h>
#ifdef HBSTORE_HOST_TEST
#include <chrono>
#include <cstdlib>
static uint64_t time_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
#else
#include <psp2/kernel/processmgr.h>
static uint64_t time_us() { return sceKernelGetSystemTimeWide(); }
#endif
#include <cstdio>
#include <cstring>
#include <climits>

namespace hb {
static CURL *handle(const char *url, char *error) {
    CURL *c = curl_easy_init();
    if(!c) return nullptr;
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "HBStore/0.2.0-alpha (PS Vita)");
    curl_easy_setopt(c, CURLOPT_CAINFO, CA_PATH);
#ifdef HBSTORE_HOST_TEST
    // Only compiled in the host test harness; never in the Vita binaries.
    if(const char *ca = getenv("HBSTORE_TEST_CA")) curl_easy_setopt(c, CURLOPT_CAINFO, ca);
#endif
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(c, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "https");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 8L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 16L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 45L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_ERRORBUFFER, error);
    return c;
}
static size_t append(char *data, size_t size, size_t count, void *ptr) {
    auto &body = *static_cast<std::string *>(ptr);
    if(size && count > SIZE_MAX / size) return 0;
    const auto n = size * count;
    if(n > 12 * 1024 * 1024 || body.size() > 12 * 1024 * 1024 - n) return 0;
    body.append(data, n); return n;
}
bool fetch_catalog(const char *url, std::string &body, std::string &error) {
    char detail[CURL_ERROR_SIZE] = {};
    CURL *c = handle(url, detail);
    if(!c) { error = "Cannot allocate HTTPS client"; return false; }
    body.clear();
    curl_easy_setopt(c, CURLOPT_TIMEOUT, 60L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, append);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &body);
    auto result = curl_easy_perform(c);
    error = result == CURLE_OK ? "" : (detail[0] ? detail : curl_easy_strerror(result));
    curl_easy_cleanup(c);
    return result == CURLE_OK;
}
struct Transfer {
    const Job *job;
    FILE *file;
    Status status;
    std::atomic<bool> *stopping;
    uint64_t last = 0;
};
static size_t save(char *data, size_t size, size_t count, void *ptr) {
    auto &t = *static_cast<Transfer *>(ptr);
    if(size && count > SIZE_MAX / size) return 0;
    const auto n = size * count;
    constexpr uint64_t max_file = 4ULL * 1024 * 1024 * 1024 - 1;
    if(n > max_file || t.status.bytes > max_file - n) return 0;
    const auto written = fwrite(data, 1, n, t.file);
    t.status.bytes += written;
    return written;
}
static int progress(void *ptr, curl_off_t total, curl_off_t,
                    curl_off_t, curl_off_t) {
    auto &t = *static_cast<Transfer *>(ptr);
    auto now = time_us();
    if(now - t.last >= 500000) {
        t.last = now;
        t.status.total = total > 0 ? static_cast<uint64_t>(total) : 0;
        atomic_write(job_path(t.job->id, ".status"), &t.status, sizeof(t.status));
        heartbeat(now);
    }
    FILE *f = fopen(job_path(t.job->id, ".cancel").c_str(), "rb");
    if(f) fclose(f);
    return t.stopping->load() || f != nullptr;
}
bool download_job(const Job &job, std::atomic<bool> &stopping) {
    if(!valid_job(job)) return false;
    const auto path = output_path(job), partial = path + ".part";
    Transfer t{&job, nullptr, {}, &stopping};
    t.status.state = 1;
    snprintf(t.status.message, sizeof(t.status.message), "%s", job.title);
    atomic_write(job_path(job.id, ".status"), &t.status, sizeof(t.status));
    char detail[CURL_ERROR_SIZE] = {};
    CURL *c = handle(job.url, detail);
    t.file = fopen(partial.c_str(), "wb");
    CURLcode result = CURLE_FAILED_INIT;
    if(c && t.file) {
        curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, save);
        curl_easy_setopt(c, CURLOPT_WRITEDATA, &t);
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, progress);
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, &t);
        result = curl_easy_perform(c);
    }
    if(t.file && fclose(t.file) != 0) result = CURLE_WRITE_ERROR;
    if(c) curl_easy_cleanup(c);
    if(result == CURLE_OK && !job.data) {
        unsigned char signature[4] = {};
        FILE *f = fopen(partial.c_str(), "rb");
        size_t n = f ? fread(signature, 1, 4, f) : 0;
        if(f) fclose(f);
        if(n != 4 || memcmp(signature, "PK\003\004", 4) != 0) {
            result = CURLE_BAD_CONTENT_ENCODING;
            snprintf(detail, sizeof(detail), "Not a VPK/ZIP file; discarded");
        }
    }
    if(result == CURLE_OK && (t.status.bytes == 0 || rename(partial.c_str(), path.c_str()) != 0)) {
        result = CURLE_WRITE_ERROR;
        snprintf(detail, sizeof(detail), "Cannot finalize the downloaded file");
    }
    if(result == CURLE_OK) {
        t.status.state = 2;
        snprintf(t.status.message, sizeof(t.status.message), "Saved: %s", path.c_str());
    } else {
        remove(partial.c_str());
        t.status.state = result == CURLE_ABORTED_BY_CALLBACK ? -2 : -1;
        snprintf(t.status.message, sizeof(t.status.message), "%s",
                 detail[0] ? detail : curl_easy_strerror(result));
    }
    atomic_write(job_path(job.id, ".status"), &t.status, sizeof(t.status));
    remove(job_path(job.id, ".cancel").c_str());
    return result == CURLE_OK;
}
}
