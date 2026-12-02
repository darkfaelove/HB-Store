#pragma once
#include "jobs.hpp"
#include <atomic>
#include <string>
namespace hb {
bool fetch_catalog(const char *url, std::string &body, std::string &error);
bool download_job(const Job &job, std::atomic<bool> &stopping);
}
