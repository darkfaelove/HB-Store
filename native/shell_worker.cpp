// HB Store's isolated, opt-in SceShell worker. No global HTTP hooks.
#include "transport.hpp"
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/appmgr.h>
#include <curl/curl.h>
#include <atomic>
#include <cstdio>

extern "C" {
unsigned int _newlib_heap_size_user = 8 * 1024 * 1024;
void *__dso_handle = nullptr;
void _init_vita_heap(void);
void _init_vita_reent(void);
void _init_vita_malloc(void);
void _init_vita_io(void);
void _free_vita_io(void);
void _free_vita_malloc(void);
void _free_vita_reent(void);
void _free_vita_heap(void);
void __libc_init_array(void);
void __libc_fini_array(void);
void _init(void) {}
void _fini(void) {}
// A private runtime must never turn its own fatal error into ExitProcess on
// SceShell. Leave the failed helper resident instead of killing the system UI.
[[noreturn]] void __wrap__exit(int status) {
    sceKernelExitThread(status);
    for(;;) sceKernelDelayThread(1000000);
}
[[noreturn]] void __wrap_sceKernelExitProcess(int status) {
    __wrap__exit(status);
}
void _free_vita_newlib(void) {
    _free_vita_io(); _free_vita_malloc(); _free_vita_reent(); _free_vita_heap();
}
}
static std::atomic<bool> stopping{false};
static SceUID worker = -1;

static int run(SceSize, void *) {
    // Never initialize newlib on SceShell's loader/main thread: reentrancy
    // initialization writes the calling thread's TLS. This is our own thread.
    _init_vita_heap();
    _init_vita_reent();
    _init_vita_malloc();
    _init_vita_io();
    __libc_init_array();
    hb::make_dirs();
    if(curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK) {
        // A reboot/interrupted worker leaves jobs claimed. Restart from zero;
        // no unvalidated range-resume, and no partial file is marked complete.
        for(const auto &id : hb::list_jobs(".running"))
            rename(hb::job_path(id, ".running").c_str(),
                   hb::job_path(id, ".ready").c_str());
        while(!stopping.load()) {
            hb::heartbeat(sceKernelGetSystemTimeWide());
            auto ids = hb::list_jobs(".ready");
            for(const auto &id : ids) {
                if(stopping.load()) break;
                hb::Job job;
                const auto ready = hb::job_path(id, ".ready");
                const auto active = hb::job_path(id, ".running");
                if(!hb::read_job(ready, job) || std::string(job.id) != id) {
                    rename(ready.c_str(), hb::job_path(id, ".invalid").c_str());
                    continue;
                }
                if(rename(ready.c_str(), active.c_str()) != 0) continue;
                hb::download_job(job, stopping);
                rename(active.c_str(), hb::job_path(id, ".done").c_str());
            }
            sceKernelDelayThread(300000);
        }
        curl_global_cleanup();
    }
    remove((std::string(hb::ROOT) + "/shell.heartbeat").c_str());
    __libc_fini_array();
    _free_vita_io();
    _free_vita_malloc();
    _free_vita_reent();
    _free_vita_heap();
    return sceKernelExitThread(0);
}
extern "C" int module_start(SceSize, void *) {
    if(worker >= 0) return SCE_KERNEL_START_FAILED;
    SceUID shell = -1;
    if(sceAppMgrGetIdByName(&shell, "NPXS19999") < 0 ||
       shell != sceKernelGetProcessId()) return SCE_KERNEL_START_FAILED;
    worker = sceKernelCreateThread("HBStore HTTPS worker", run, 0x10000100,
                                  256 * 1024, 0, 0, nullptr);
    if(worker < 0) return SCE_KERNEL_START_FAILED;
    if(sceKernelStartThread(worker, 0, nullptr) < 0) {
        sceKernelDeleteThread(worker); worker = -1;
        return SCE_KERNEL_START_FAILED;
    }
    return SCE_KERNEL_START_SUCCESS;
}
extern "C" int module_stop(SceSize, void *) {
    stopping.store(true);
    SceUInt timeout = 2000000;
    // A timeout refuses unloading: never unmap an executing worker.
    if(worker >= 0 && sceKernelWaitThreadEnd(worker, nullptr, &timeout) < 0)
        return SCE_KERNEL_STOP_CANCEL;
    if(worker >= 0) sceKernelDeleteThread(worker);
    return SCE_KERNEL_STOP_SUCCESS;
}
