#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace hb {
constexpr const char *ROOT = "ux0:data/HBStore";
constexpr const char *QUEUE = "ux0:data/HBStore/queue";
constexpr const char *DOWNLOADS = "ux0:data/HBStore/downloads";
constexpr const char *CA_PATH = "vs0:data/external/cert/CA_LIST.cer";
constexpr uint32_t JOB_MAGIC = 0x324A4248;
constexpr uint32_t JOB_VERSION = 1;
struct Job {
    uint32_t magic = JOB_MAGIC, version = JOB_VERSION, data = 0;
    char id[17] = {}, title[192] = {}, url[2048] = {};
};
struct Status {
    uint32_t magic = JOB_MAGIC, version = JOB_VERSION;
    int32_t state = 0; // 0 waiting, 1 running, 2 saved, -1 failed, -2 cancelled
    uint64_t bytes = 0, total = 0;
    char message[256] = {};
};
static_assert(sizeof(Job) == 2272, "Unexpected version-1 job layout");
static_assert(sizeof(Status) == 288, "Unexpected version-1 status layout");
bool valid_id(const std::string &id);
bool valid_job(const Job &job);
void make_dirs();
std::string job_path(const std::string &id, const char *extension);
std::string output_path(const Job &job);
bool atomic_write(const std::string &path, const void *data, size_t size);
bool read_job(const std::string &path, Job &job);
bool read_status(const std::string &id, Status &status);
bool enqueue(const Job &job);
std::vector<std::string> list_jobs(const char *extension);
bool shell_alive(uint64_t now);
void heartbeat(uint64_t now);
}
