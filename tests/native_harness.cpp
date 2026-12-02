#include "../native/catalog.hpp"
#include "../native/transport.hpp"
#include <curl/curl.h>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>

static void tests() {
    using namespace hb;
    assert(https_url("https://example.com/file.vpk"));
    for(const char *u : {"http://example.com/a", "file:///etc/passwd",
                         "https://u:p@example.com/a", "https://x/\r\nx",
                         "https:///empty", "https://:443/x", "https://x\\bad"})
        assert(!https_url(u));
    assert(!https_url("https://example.com/" + std::string(2048, 'x')));
    auto rows = parse_csv("a,b,c\r\n1,\"two, three\",\"quote \"\"yes\"\"\"\r\n2,\"multi\nline\",3");
    assert(rows.size() == 3 && rows[1][1] == "two, three");
    assert(rows[1][2] == "quote \"yes\"" && rows[2][1] == "multi\nline");
    assert(parse_csv("a,b\n1,\"unfinished").empty());
    std::vector<Entry> entries;
    std::string error;
    const char *valid = R"([{"id":7,"name":"Example","author":"A","url":"https://example.com/a.vpk","data":"https://example.com/a.zip"}])";
    assert(parse_catalog(Source::VitaDB, valid, entries, error));
    assert(entries.size() == 1 && entries[0].id == "7");
    for(const char *bad : {"[]", "{}", "not JSON", "[null]", R"([{"name":"bad","url":"http://x/v.vpk"}])"}) {
        assert(!parse_catalog(Source::VitaDB, bad, entries, error));
        assert(entries.size() == 1 && entries[0].name == "Example");
    }
    std::string csv =
        "id,title,credits,download_url,download_url_mirror,download_readme,type,depends,visible\n"
        "APP000001,\"Game, One\",Author,https://example.com/a.vpk,None,Readme,VPK,DATA001,True\n"
        "DATA001,Data,Author,https://example.com/data.zip,None,None,DATA,None,True\n"
        "APP000002,Mirror,Author,http://old/a,https://example.com/b.vpk,None,VPK,None,True\n"
        "APP000003,Hidden,Author,https://example.com/c.vpk,None,None,VPK,None,False\n";
    assert(parse_catalog(Source::CBPS, csv, entries, error));
    assert(entries.size() == 2 && entries[0].name == "Game, One");
    assert(entries[0].data_url == "https://example.com/data.zip");
    assert(entries[1].url == "https://example.com/b.vpk");
    assert(!parse_catalog(Source::CBPS, "unexpected,columns\n1,2\n", entries, error));
    assert(entries.size() == 2);
    make_dirs();
    Job job;
    strcpy(job.id, "0000000000000001");
    strcpy(job.title, "Test");
    strcpy(job.url, "https://example.com/a.vpk");
    assert(valid_job(job));
    assert(output_path(job) == std::string(DOWNLOADS) + "/0000000000000001.vpk");
    assert(job_path("../../bad", ".ready").empty());
    assert(enqueue(job));
    Job read;
    assert(read_job(job_path(job.id, ".ready"), read));
    assert(read.magic == JOB_MAGIC && !strcmp(read.url, job.url));
    Job invalid = job;
    memset(invalid.url, 'x', sizeof(invalid.url));
    assert(!valid_job(invalid) && !enqueue(invalid));
    assert(atomic_write(job_path(job.id, ".ready"), &job, sizeof(job) - 1));
    assert(!read_job(job_path(job.id, ".ready"), read));
    Status status;
    assert(read_status(job.id, status) && status.state == 0);
    assert(atomic_write(job_path(job.id, ".status"), &status, sizeof(status) - 1));
    assert(!read_status(job.id, status));
    heartbeat(10000000);
    assert(shell_alive(11000000));
    assert(!shell_alive(9000000) && !shell_alive(16000000));
    assert(sizeof(Job) == 2272 && sizeof(Status) == 288);
    std::cout << "parser, source, queue, record and heartbeat checks passed\n";
}
int main(int argc, char **argv) {
    if(argc < 2) return 2;
    std::string command = argv[1];
    if(command == "unit") { tests(); return 0; }
    if(command == "parse" && argc == 4) {
        std::ifstream f(argv[3]); std::stringstream ss; ss << f.rdbuf();
        std::vector<hb::Entry> out; std::string error;
        bool ok = hb::parse_catalog(std::string(argv[2]) == "cbps" ? hb::Source::CBPS : hb::Source::VitaDB,
                                    ss.str(), out, error);
        std::cout << (ok ? std::to_string(out.size()) : error) << "\n";
        return ok ? 0 : 1;
    }
    if(argc < 3 || curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 2;
    int exit_code = 0;
    if(command == "fetch") {
        std::string body, error;
        bool ok = hb::fetch_catalog(argv[2], body, error);
        std::cout << (ok ? std::to_string(body.size()) : error) << "\n";
        exit_code = ok ? 0 : 1;
    } else if(command == "download") {
        hb::make_dirs(); hb::Job job;
        strcpy(job.id, "0000000000000002"); strcpy(job.title, "Network test");
        snprintf(job.url, sizeof(job.url), "%s", argv[2]);
        std::atomic<bool> stop{false};
        if(argc > 3 && std::string(argv[3]) == "cancel") {
            char cancel = 1;
            assert(hb::atomic_write(hb::job_path(job.id, ".cancel"), &cancel, 1));
        }
        bool ok = hb::download_job(job, stop);
        hb::Status status;
        if(!hb::read_status(job.id, status)) return 3;
        std::cout << status.state << " " << status.bytes << "\n";
        exit_code = ok ? 0 : 1;
    } else exit_code = 2;
    curl_global_cleanup(); return exit_code;
}
