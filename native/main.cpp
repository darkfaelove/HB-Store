#include "catalog.hpp"
#include "transport.hpp"
#include <vita2d.h>
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/appmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <taihen.h>
#include <curl/curl.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

extern "C" { unsigned int _newlib_heap_size_user = 64 * 1024 * 1024; }
namespace {
vita2d_pgf *font;
constexpr unsigned BG = RGBA8(13, 19, 29, 255);
constexpr unsigned FG = RGBA8(231, 238, 245, 255);
constexpr unsigned MUTED = RGBA8(151, 170, 188, 255);
constexpr unsigned GREEN = RGBA8(84, 222, 179, 255);
constexpr unsigned BLUE = RGBA8(35, 65, 88, 255);
constexpr unsigned ORANGE = RGBA8(255, 190, 100, 255);
std::vector<hb::Entry> lists[2];
int source = 0, selected = 0, job_selected = 0;
enum class View { Browser, Details, EnableWorker, Queue, ConfirmApp, ConfirmData };
View view = View::Browser;
std::string message = "TRIANGLE loads the catalog. SQUARE explains Shell mode.";

std::string clip(const std::string &s, size_t n = 95) {
    std::string out;
    for(unsigned char c : s) {
        if(out.size() >= n) { out += "..."; break; }
        out += c < 32 ? ' ' : c;
    }
    return out;
}
void text(int x, int y, const std::string &s, unsigned color = FG, float scale = 0.8f) {
    vita2d_pgf_draw_text(font, x, y, color, scale, s.c_str());
}
std::string cache_path() {
    return std::string(hb::ROOT) + (source ? "/cbps.csv" : "/vitadb.json");
}
std::string read_small(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    if(!f) return {};
    f.seekg(0, std::ios::end);
    const auto size = f.tellg();
    if(size <= 0 || size > 12 * 1024 * 1024) return {};
    f.seekg(0);
    std::string body(static_cast<size_t>(size), '\0');
    if(!f.read(&body[0], body.size())) return {};
    return body;
}
void draw() {
    const bool online = hb::shell_alive(sceKernelGetSystemTimeWide());
    vita2d_start_drawing();
    vita2d_clear_screen();
    vita2d_draw_rectangle(0, 0, 960, 74, RGBA8(19, 31, 44, 255));
    text(24, 36, "HB Store", GREEN, 1.35f);
    text(205, 33, "Homebrew Store  /  VitaSDK alpha 0.2.0", MUTED);
    text(680, 60, online ? "Shell worker: ONLINE" : "Shell worker: OFF",
         online ? GREEN : ORANGE);
    auto &entries = lists[source];
    if(view == View::Browser) {
        text(24, 102, std::string(source ? "CBPS DB" : "VitaDB") + "  |  " +
             std::to_string(entries.size()) + " HTTPS entries", GREEN);
        const int top = selected / 8 * 8;
        for(int row = 0; row < 8 && top + row < static_cast<int>(entries.size()); ++row) {
            const int i = top + row, y = 132 + row * 40;
            if(i == selected) vita2d_draw_rectangle(15, y - 20, 930, 39, BLUE);
            text(28, y, clip(entries[i].name, 75));
            text(30, y + 16, clip(entries[i].author, 95), MUTED, 0.62f);
        }
        if(entries.empty()) {
            text(28, 163, "No cached catalog. Connect Wi-Fi and press TRIANGLE.");
            text(28, 195, "HTTPS uses Mbed TLS and the system CA bundle.");
            text(28, 227, "tls_fixer Full can refresh that certificate bundle.", MUTED);
        }
        text(24, 477, "UP/DOWN Select   LEFT/RIGHT Page   L/R Source   X Details", MUTED, 0.72f);
        text(24, 501, "TRIANGLE Refresh   SQUARE Shell mode   SELECT Queue   START Exit", MUTED, 0.72f);
    } else if(view == View::EnableWorker) {
        text(24, 115, "Experimental SceShell download worker", ORANGE, 1.0f);
        text(24, 164, "This loads HB Store's private helper into SceShell.");
        text(24, 199, "It uses its own curl/Mbed TLS, not a shared Sony HTTP patch.");
        text(24, 234, "It may affect Shell stability. No taiHEN configuration is changed.");
        text(24, 269, "It runs until reboot; queued files can outlive the HB Store app.");
        text(24, 304, "Reopen HB Store and re-enable after reboot to retry interrupted jobs.");
        text(24, 354, "Downloads are saved only. Install VPK files with VitaShell.");
        text(24, 417, "X Enable for this session      O Cancel", GREEN);
    } else if(view == View::Queue) {
        text(24, 106, "Downloads  |  X cancels a queued/running job  |  O Back", GREEN);
        const auto ids = hb::list_jobs(".status");
        const int top = job_selected / 8 * 8;
        for(int row = 0; row < 8 && top + row < static_cast<int>(ids.size()); ++row) {
            const int i = top + row, y = 140 + row * 40;
            hb::Status s;
            if(!hb::read_status(ids[i], s)) continue;
            if(i == job_selected) vita2d_draw_rectangle(15, y - 20, 930, 39, BLUE);
            const char *state = s.state == 2 ? "SAVED" : s.state == 1 ? "RUNNING" :
                                s.state == -2 ? "CANCELLED" : s.state < 0 ? "FAILED" : "WAITING";
            std::string label = ids[i];
            hb::Job job;
            for(const char *ext : {".ready", ".running", ".done"})
                if(hb::read_job(hb::job_path(ids[i], ext), job)) { label = clip(job.title, 60); break; }
            text(28, y, std::string(state) + "  " + label + "  " +
                 std::to_string(s.bytes / 1024) + " KiB", s.state < 0 ? ORANGE : FG);
            text(28, y + 17, clip(s.message, 100), MUTED, 0.62f);
        }
        text(24, 480, "Saved files: ux0:data/HBStore/downloads", MUTED, 0.76f);
        text(24, 503, "Data archives are .data files; extraction is manual.", MUTED, 0.72f);
    } else if(!entries.empty()) {
        const auto &e = entries[selected];
        text(24, 115, clip(e.name, 70), GREEN, 1.0f);
        text(24, 150, clip("By " + e.author + "   Version " + e.version, 100), MUTED);
        std::string desc = clip(e.description, 560);
        for(size_t line = 0; line < 6 && line * 85 < desc.size(); ++line)
            text(24, 191 + line * 29, desc.substr(line * 85, 85), FG, 0.76f);
        if(view == View::ConfirmApp || view == View::ConfirmData) {
            text(24, 390, "Queue this download in SceShell?", ORANGE, 1.0f);
            text(24, 427, view == View::ConfirmData ? "Data file; manual extraction required."
                                                  : "VPK file; install later with VitaShell.", MUTED);
            text(24, 478, "X Confirm download      O Cancel", GREEN);
        } else {
            text(24, 421, clip(e.url, 110), MUTED, 0.65f);
            text(24, 478, "X Queue VPK    TRIANGLE Queue data (if available)    O Back", GREEN, 0.76f);
        }
    }
    vita2d_draw_rectangle(0, 519, 960, 25, RGBA8(19, 31, 44, 255));
    text(15, 537, clip(message, 126), MUTED, 0.65f);
    vita2d_end_drawing(); vita2d_swap_buffers(); sceDisplayWaitVblankStart();
}
void refresh() {
    message = "Loading catalog over verified HTTPS (up to 60 seconds)...";
    draw();
    std::string body, error;
    const auto s = source ? hb::Source::CBPS : hb::Source::VitaDB;
    if(hb::fetch_catalog(source ? hb::CBPS_URL : hb::VITADB_URL, body, error) &&
       hb::parse_catalog(s, body, lists[source], error)) {
        selected = 0;
        if(!hb::atomic_write(cache_path(), body.data(), body.size()))
            message = "Catalog loaded, but writing the cache failed.";
        else message = "Catalog updated. HTTP-only entries are not offered.";
    } else message = clip(error, 123);
}
void enable_shell() {
    if(hb::shell_alive(sceKernelGetSystemTimeWide())) {
        message = "Shell worker is already online."; return;
    }
    SceUID pid = -1;
    int result = sceAppMgrGetIdByName(&pid, "NPXS19999");
    if(result >= 0)
        result = taiLoadStartModuleForPid(pid,
            "ux0:app/HBST00001/module/hbstore_shell.suprx", 0, nullptr, 0);
    if(result < 0) {
        char out[96];
        snprintf(out, sizeof(out), "Cannot load helper: 0x%08X. No job was queued.", result);
        message = out; return;
    }
    message = "Helper loaded; waiting for its readiness heartbeat...";
    draw();
    for(int i = 0; i < 40; ++i) {
        if(hb::shell_alive(sceKernelGetSystemTimeWide())) {
            message = "Shell worker online. Downloads can continue after HB Store exits.";
            return;
        }
        sceKernelDelayThread(100000);
    }
    message = "No helper heartbeat. Do not assume Shell downloads are available.";
}
void enqueue(bool data) {
    if(!hb::shell_alive(sceKernelGetSystemTimeWide())) {
        message = "Enable Shell mode first (SQUARE in the browser).";
        return;
    }
    if(hb::list_jobs(".ready").size() + hb::list_jobs(".running").size() >= 32) {
        message = "Queue limit reached (32). Cancel or finish pending jobs."; return;
    }
    const auto &e = lists[source][selected];
    const auto &url = data ? e.data_url : e.url;
    if(!hb::https_url(url)) { message = "No supported HTTPS download URL."; return; }
    hb::Job job;
    const auto unique = sceKernelGetSystemTimeWide();
    snprintf(job.id, sizeof(job.id), "%016llx", static_cast<unsigned long long>(unique));
    snprintf(job.title, sizeof(job.title), "%s", e.name.c_str());
    snprintf(job.url, sizeof(job.url), "%s", url.c_str());
    job.data = data ? 1 : 0;
    message = hb::enqueue(job) ? "Download queued. SELECT shows its actual progress."
                               : "Could not publish the download job.";
}
}

int main() {
    hb::make_dirs();
    if(curl_global_init(CURL_GLOBAL_DEFAULT) != CURLE_OK) return 1;
    if(vita2d_init() < 0) { curl_global_cleanup(); return 1; }
    vita2d_set_clear_color(BG);
    font = vita2d_load_default_pgf();
    if(!font) { vita2d_fini(); curl_global_cleanup(); return 1; }
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_DIGITAL);
    for(source = 0; source < 2; ++source) {
        auto body = read_small(cache_path());
        std::string error;
        if(!body.empty()) hb::parse_catalog(source ? hb::Source::CBPS : hb::Source::VitaDB,
                                           body, lists[source], error);
    }
    source = 0;
    uint32_t previous = 0;
    uint64_t repeat_at = 0;
    bool running = true;
    while(running) {
        draw();
        SceCtrlData pad{};
        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t pressed = pad.buttons & ~previous;
        const uint32_t arrows = SCE_CTRL_UP | SCE_CTRL_DOWN | SCE_CTRL_LEFT | SCE_CTRL_RIGHT;
        const uint64_t now = sceKernelGetSystemTimeWide();
        if(pad.buttons & arrows) {
            if(pressed & arrows) repeat_at = now + 350000;
            else if(now >= repeat_at) { pressed |= pad.buttons & arrows; repeat_at = now + 100000; }
        }
        previous = pad.buttons;
        if(pressed & SCE_CTRL_START) running = false;
        if(view == View::EnableWorker) {
            if(pressed & SCE_CTRL_CIRCLE) view = View::Browser;
            if(pressed & SCE_CTRL_CROSS) { enable_shell(); view = View::Browser; }
        } else if(view == View::Queue) {
            const auto ids = hb::list_jobs(".status");
            if(pressed & SCE_CTRL_UP) --job_selected;
            if(pressed & SCE_CTRL_DOWN) ++job_selected;
            job_selected = std::max(0, std::min(job_selected, static_cast<int>(ids.size()) - 1));
            if((pressed & SCE_CTRL_CROSS) && !ids.empty()) {
                hb::Status status;
                if(hb::read_status(ids[job_selected], status) && status.state >= 0 && status.state < 2) {
                    char cancel = 1;
                    message = hb::atomic_write(hb::job_path(ids[job_selected], ".cancel"), &cancel, 1)
                        ? "Cancellation requested; wait for CANCELLED status."
                        : "Could not request cancellation.";
                }
            }
            if(pressed & SCE_CTRL_CIRCLE) view = View::Browser;
        } else if(view == View::ConfirmApp || view == View::ConfirmData) {
            if(pressed & SCE_CTRL_CROSS) {
                enqueue(view == View::ConfirmData); view = View::Details;
            }
            if(pressed & SCE_CTRL_CIRCLE) view = View::Details;
        } else if(view == View::Details) {
            if(pressed & SCE_CTRL_CIRCLE) view = View::Browser;
            if(pressed & SCE_CTRL_CROSS) view = View::ConfirmApp;
            if(pressed & SCE_CTRL_TRIANGLE) view = View::ConfirmData;
        } else {
            if(pressed & (SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER)) {
                source = 1 - source; selected = 0;
            }
            if(pressed & SCE_CTRL_UP) --selected;
            if(pressed & SCE_CTRL_DOWN) ++selected;
            if(pressed & SCE_CTRL_LEFT) selected -= 8;
            if(pressed & SCE_CTRL_RIGHT) selected += 8;
            selected = std::max(0, std::min(selected, static_cast<int>(lists[source].size()) - 1));
            if((pressed & SCE_CTRL_CROSS) && !lists[source].empty()) view = View::Details;
            if(pressed & SCE_CTRL_TRIANGLE) refresh();
            if(pressed & SCE_CTRL_SQUARE) view = View::EnableWorker;
            if(pressed & SCE_CTRL_SELECT) view = View::Queue;
        }
    }
    vita2d_wait_rendering_done();
    vita2d_free_pgf(font);
    vita2d_fini();
    curl_global_cleanup();
    return 0;
}
