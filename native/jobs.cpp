#include "jobs.hpp"
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <dirent.h>
#include <algorithm>
#include <ctime>

namespace hb {
bool valid_id(const std::string &id) {
    if(id.size() != 16) return false;
    for(char c : id) if(!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}
bool valid_job(const Job &job) {
    if(job.magic != JOB_MAGIC || job.version != JOB_VERSION || job.data > 1 ||
       job.id[16] != 0 || !valid_id(job.id) || !memchr(job.title, 0, sizeof(job.title)) ||
       !memchr(job.url, 0, sizeof(job.url))) return false;
    std::string url(job.url);
    if(url.compare(0, 8, "https://") != 0 || url.size() < 9) return false;
    for(unsigned char c : url) if(c <= 32 || c == 127 || c == '\\') return false;
    const auto end = url.find_first_of("/?#", 8);
    const auto host = url.substr(8, end == std::string::npos ? end : end - 8);
    return !host.empty() && host.find('@') == std::string::npos &&
           host.front() != ':' && host.front() != '.';
}
void make_dirs() {
    mkdir("ux0:data", 0777); mkdir(ROOT, 0777); mkdir(QUEUE, 0777); mkdir(DOWNLOADS, 0777);
}
std::string job_path(const std::string &id, const char *extension) {
    if(!valid_id(id)) return {};
    return std::string(QUEUE) + "/" + id + extension;
}
std::string output_path(const Job &job) {
    if(!valid_job(job)) return {};
    return std::string(DOWNLOADS) + "/" + job.id + (job.data ? ".data" : ".vpk");
}
bool atomic_write(const std::string &path, const void *data, size_t size) {
    if(path.empty()) return false;
    const auto temp = path + ".tmp";
    FILE *f = fopen(temp.c_str(), "wb");
    if(!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    if(fclose(f) != 0) ok = false;
    if(ok) ok = rename(temp.c_str(), path.c_str()) == 0;
    if(!ok) remove(temp.c_str());
    return ok;
}
template<typename T> static bool read_record(const std::string &path, T &out) {
    if(path.empty()) return false;
    FILE *f = fopen(path.c_str(), "rb");
    if(!f) return false;
    bool ok = fread(&out, 1, sizeof(out), f) == sizeof(out);
    ok = fgetc(f) == EOF && ok;
    fclose(f); return ok;
}
bool read_job(const std::string &path, Job &job) {
    return read_record(path, job) && valid_job(job);
}
bool read_status(const std::string &id, Status &status) {
    return read_record(job_path(id, ".status"), status) &&
           status.magic == JOB_MAGIC && status.version == JOB_VERSION &&
           status.state >= -2 && status.state <= 2 &&
           memchr(status.message, 0, sizeof(status.message));
}
bool enqueue(const Job &job) {
    if(!valid_job(job)) return false;
    // The ready rename publishes the complete record, never a partial URL.
    Status s;
    snprintf(s.message, sizeof(s.message), "%s", job.title);
    return atomic_write(job_path(job.id, ".status"), &s, sizeof(s)) &&
           atomic_write(job_path(job.id, ".ready"), &job, sizeof(job));
}
std::vector<std::string> list_jobs(const char *extension) {
    std::vector<std::string> out;
    DIR *d = opendir(QUEUE);
    if(!d) return out;
    while(auto *e = readdir(d)) {
        std::string name(e->d_name);
        if(name.size() == 16 + strlen(extension) &&
           name.substr(16) == extension && valid_id(name.substr(0, 16)))
            out.push_back(name.substr(0, 16));
    }
    closedir(d); std::sort(out.begin(), out.end()); return out;
}
bool shell_alive(uint64_t now) {
    struct { uint64_t mono, wall; } beat{};
    const auto wall = static_cast<uint64_t>(time(nullptr));
    return read_record(std::string(ROOT) + "/shell.heartbeat", beat) &&
           now >= beat.mono && now - beat.mono < 5000000 &&
           wall >= beat.wall && wall - beat.wall < 5;
}
void heartbeat(uint64_t now) {
    const struct { uint64_t mono, wall; } beat{now, static_cast<uint64_t>(time(nullptr))};
    atomic_write(std::string(ROOT) + "/shell.heartbeat", &beat, sizeof(beat));
}
}
