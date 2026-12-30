// Minimal MHXX CLOUD panel: test the connection, list /MH存档/MHXXS, upload the live Switch save and download a
// selected archive. Network calls run on a worker so the menu stays responsive.
#include "cloud_panel.h"
#include "cloud.h"
#include "config.h"
#include "imgui.h"
#include <SDL3/SDL.h>
#include <sys/stat.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <future>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace fs = std::filesystem;
#ifdef _WIN32
constexpr const char *cloud_library = "mhxx_cloud.dll";
#else
constexpr const char *cloud_library = "libmhxx_cloud.so";
#endif
constexpr const char *cloud_folder = "MHXXS";

struct Api {
    decltype(&cloud_list) list{};
    decltype(&cloud_test) test{};
    decltype(&cloud_download) download{};
    decltype(&cloud_upload) upload{};
    bool load() {
        static SDL_SharedObject *dll;
        if (!dll) {
            auto root = SDL_GetBasePath();
            if (!root) return false;
            dll = SDL_LoadObject((std::string(root) + cloud_library).c_str());
        }
        if (!dll) return false;
        list = reinterpret_cast<decltype(list)>(SDL_LoadFunction(dll, "cloud_list"));
        test = reinterpret_cast<decltype(test)>(SDL_LoadFunction(dll, "cloud_test"));
        download = reinterpret_cast<decltype(download)>(SDL_LoadFunction(dll, "cloud_download"));
        upload = reinterpret_cast<decltype(upload)>(SDL_LoadFunction(dll, "cloud_upload"));
        return list && test && download && upload;
    }
};
struct Result {
    std::string message;
    std::vector<std::string> names, dates;
};
struct Panel {
    Api api;
    bool visible = false, ready = false, busy = false, remember = true, credentials_loaded = false;
    char user[256]{}, password[256]{};
    std::string system, status, selection;
    std::vector<std::string> names, dates;
    std::future<Result> worker;
} ui;

std::string stamp() {
    auto now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char date[32]{};
    std::strftime(date, sizeof date, "%Y%m%d_%H%M%S_", &tm);
    return date + std::to_string(std::chrono::system_clock::now().time_since_epoch().count() % 1000000000);
}
bool privacy_masked() { return config_live_streamer_mode() != STREAMER_OFF && config_live_streamer_privacy() != 0; }
std::string credentials_path() {
    char cfg[1024];
    config_path(cfg, sizeof cfg);
    return std::string(cfg) + ".cloud";
}
void load_credentials() {
    if (ui.credentials_loaded) return;
    ui.credentials_loaded = true;
    std::ifstream in(credentials_path());
    if (!in) return;
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("user=", 0) == 0) {
            std::string v = line.substr(5);
            if (v.size() < sizeof ui.user) std::strncpy(ui.user, v.c_str(), sizeof ui.user - 1);
        } else if (line.rfind("password=", 0) == 0) {
            std::string v = line.substr(9);
            if (v.size() < sizeof ui.password) std::strncpy(ui.password, v.c_str(), sizeof ui.password - 1);
        }
    }
}
void save_credentials() {
    const std::string path = credentials_path();
    if (!ui.remember) {
        std::error_code ec;
        fs::remove(path, ec);
        return;
    }
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << "user=" << ui.user << "\npassword=" << ui.password << "\n";
    out.close();
#ifdef _WIN32
    // (best effort: the file stays in the settings folder)
#else
    ::chmod(path.c_str(), 0600);
#endif
}
std::string backup_current() {
    std::error_code ec;
    const fs::path save = fs::u8path(ui.system);
    if (!fs::exists(save, ec)) return "";
    const fs::path dir = save.parent_path().parent_path() / "MHXXCloud" / "backups";
    fs::create_directories(dir, ec);
    if (ec) return "";
    const fs::path dest = dir / ("backup_" + stamp() + ".system");
    fs::copy_file(save, dest, fs::copy_options::overwrite_existing, ec);
    if (ec) return "";
    return dest.u8string();
}
enum class Job { Test, List, Upload, Download };
void start(Job job) {
    if (ui.busy || !ui.ready) return;
    if (!ui.user[0] || !ui.password[0]) {
        ui.status = "Enter the JianguoYun account and app password first.";
        return;
    }
    if (job == Job::Download && ui.selection.empty()) {
        ui.status = "Select a cloud save first.";
        return;
    }
    save_credentials();
    const std::string user = ui.user, pass = ui.password, save = ui.system, name = ui.selection;
    ui.busy = true;
    ui.status = "Working...";
    ui.worker = std::async(std::launch::async, [=]() -> Result {
        char error[1024]{};
        auto checked = [&](int rc) {
            if (rc) throw std::runtime_error(error[0] ? error : "cloud operation failed");
        };
        if (job == Job::Test) {
            checked(ui.api.test(user.c_str(), pass.c_str(), error, sizeof error));
            return {"Connection OK.", {}, {}};
        }
        if (job == Job::List) {
            std::vector<CloudItem> rows(500);
            int count = 0;
            checked(ui.api.list(user.c_str(), pass.c_str(), cloud_folder, rows.data(), (int)rows.size(), &count, error,
                                sizeof error));
            Result out;
            for (int i = 0; i < count; i++) {
                out.names.emplace_back(rows[i].name);
                out.dates.emplace_back(rows[i].modified);
            }
            out.message = "Listed " + std::to_string(count) + " save(s).";
            return out;
        }
        if (job == Job::Upload) {
            std::string title = std::string("Relink_") + cloud_folder + "_" + stamp() + ".zip";
            checked(ui.api.upload(user.c_str(), pass.c_str(), cloud_folder, save.c_str(), nullptr, title.c_str(), error,
                                  sizeof error));
            return {"Uploaded and verified: " + title, {}, {}};
        }
        std::error_code ec;
        const fs::path live = fs::u8path(save);
        if (fs::exists(live, ec)) {
            const fs::path dir = live.parent_path().parent_path() / "MHXXCloud" / "backups";
            fs::create_directories(dir, ec);
            if (ec) throw std::runtime_error("cannot create the backup folder: " + ec.message());
            const fs::path dest = dir / ("backup_" + stamp() + ".system");
            fs::copy_file(live, dest, fs::copy_options::overwrite_existing, ec);
            if (ec) throw std::runtime_error("cannot back up the current save: " + ec.message());
        }
        checked(ui.api.download(user.c_str(), pass.c_str(), cloud_folder, name.c_str(), save.c_str(), nullptr, error,
                                sizeof error));
        return {"Downloaded and verified. The current save was backed up first. Read it again from the title screen.", {}, {}};
    });
}
void poll() {
    if (!ui.busy || ui.worker.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
    try {
        Result r = ui.worker.get();
        ui.status = r.message;
        if (!r.names.empty()) {
            ui.names = std::move(r.names);
            ui.dates = std::move(r.dates);
        }
    } catch (const std::exception &e) {
        ui.status = e.what();
    }
    ui.busy = false;
}
}  // namespace

bool cloud_visible() { return ui.visible; }
void cloud_hide() { ui.visible = false; }
void cloud_open(const std::string &system) {
    ui.system = system;
    load_credentials();
    ui.visible = true;
    if (!ui.ready) ui.ready = ui.api.load();
    ui.status = ui.ready ? "Choose Test, List, Upload or Download."
                         : std::string("Cannot load ") + cloud_library + " (run make cloud).";
}
void cloud_draw(bool back) {
    poll();
    ImGui::SetNextWindowSize(ImVec2(680, 520), ImGuiCond_Appearing);
    ImGui::Begin("MHXX CLOUD", nullptr, ImGuiWindowFlags_NoCollapse);
    ImGui::TextUnformatted("JianguoYun WebDAV cloud saves for MHXX Switch (MHXXS)");
    ImGui::Separator();
    ImGui::InputText("Account", ui.user, sizeof ui.user);
    ImGui::InputText("App password", ui.password, sizeof ui.password, ImGuiInputTextFlags_Password);
    ImGui::Checkbox("Remember account", &ui.remember);
    ImGui::TextUnformatted(privacy_masked() ? "Save: ****" : ("Save: " + ui.system).c_str());
    if (ImGui::Button("Test connection")) start(Job::Test);
    ImGui::SameLine();
    if (ImGui::Button("List cloud saves")) start(Job::List);
    ImGui::SameLine();
    if (ImGui::Button("Upload current save")) start(Job::Upload);
    ImGui::SameLine();
    if (ImGui::Button("Backup current save")) {
        const std::string b = backup_current();
        ui.status = b.empty() ? "Could not back up the current save." : "Backed up to " + (privacy_masked() ? "****" : b);
    }
    ImGui::Separator();
    ImGui::BeginChild("##cloud_list", ImVec2(0, 260), true);
    for (size_t i = 0; i < ui.names.size(); i++) {
        if (ImGui::Selectable(ui.names[i].c_str(), ui.selection == ui.names[i])) ui.selection = ui.names[i];
        if (i < ui.dates.size() && !ui.dates[i].empty()) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", ui.dates[i].c_str());
        }
    }
    ImGui::EndChild();
    if (ImGui::Button("Download selected")) start(Job::Download);
    ImGui::SameLine();
    if (ImGui::Button("Close") || back) cloud_hide();
    ImGui::Separator();
    ImGui::TextWrapped("%s", ui.busy ? "Working..." : ui.status.c_str());
    ImGui::End();
}
