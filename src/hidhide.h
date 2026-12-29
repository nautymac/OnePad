// OnePad - HidHide integration: hide the controller's real Xbox 360 (XUSB + HID) nodes from Steam (or from every
// process but OnePad), so Steam and its games only see the emulated Steam Deck controller.
#pragma once
#include "common.h"
#include <setupapi.h>
#include <cfgmgr32.h>
#include <tlhelp32.h>
#include <thread>

namespace onepad {

inline std::vector<std::wstring> FindInstanceIds(const wchar_t* enumerator, const std::wstring& prefix, bool presentOnly = true) {
    std::vector<std::wstring> out;
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, enumerator, nullptr, (presentOnly ? DIGCF_PRESENT : 0) | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) return out;
    SP_DEVINFO_DATA dd{}; dd.cbSize = sizeof dd;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &dd); i++) {
        wchar_t id[512]; if (!SetupDiGetDeviceInstanceIdW(set, &dd, id, 512, nullptr)) continue;
        if (_wcsnicmp(id, prefix.c_str(), prefix.size()) == 0) out.push_back(id);
    }
    SetupDiDestroyDeviceInfoList(set);
    return out;
}

inline bool ProcessRunning(const wchar_t* exeName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{}; pe.dwSize = sizeof pe; bool found = false;
    if (Process32FirstW(snap, &pe)) do { if (_wcsicmp(pe.szExeFile, exeName) == 0) { found = true; break; } } while (Process32NextW(snap, &pe));
    CloseHandle(snap); return found;
}

// Restart a device node (DICS_PROPCHANGE) so processes that already hold it re-open through the filter.
inline bool RestartDevNode(const std::wstring& instanceId) {
    HDEVINFO set = SetupDiGetClassDevsW(nullptr, nullptr, nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) return false;
    bool ok = false; SP_DEVINFO_DATA dd{}; dd.cbSize = sizeof dd;
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &dd); i++) {
        wchar_t id[512]; if (!SetupDiGetDeviceInstanceIdW(set, &dd, id, 512, nullptr)) continue;
        if (_wcsicmp(id, instanceId.c_str()) != 0) continue;
        SP_PROPCHANGE_PARAMS pc{}; pc.ClassInstallHeader.cbSize = sizeof(SP_CLASSINSTALL_HEADER); pc.ClassInstallHeader.InstallFunction = DIF_PROPERTYCHANGE;
        pc.StateChange = DICS_PROPCHANGE; pc.Scope = DICS_FLAG_GLOBAL;
        ok = SetupDiSetClassInstallParamsW(set, &dd, &pc.ClassInstallHeader, sizeof pc) && SetupDiCallClassInstaller(DIF_PROPERTYCHANGE, set, &dd);
        if (!ok) LOGW("hidhide: restart of %ls failed (%lu)", id, GetLastError());
        SP_DEVINSTALL_PARAMS_W dp{}; dp.cbSize = sizeof dp;   // Windows reports success but postpones the restart while a program holds the device open
        if (ok && SetupDiGetDeviceInstallParamsW(set, &dd, &dp) && (dp.Flags & (DI_NEEDREBOOT | DI_NEEDRESTART)))
            LOGW("hidhide: restart of %ls postponed by Windows: a program still holds it open (Event Viewer > System > Kernel-PnP 225 names it; if it is Steam, restart Steam once)", id);
        break;
    }
    SetupDiDestroyDeviceInfoList(set);
    return ok;
}

class HidHide {
public:
    ~HidHide() { if (replugThread_.joinable()) replugThread_.join(); }
    bool Locate(const std::string& override) {
        std::wstring p = Widen(override);
        if (p.empty()) {
            wchar_t buf[MAX_PATH] = {}; DWORD n = sizeof buf; HKEY k;
            if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Nefarius Software Solutions e.U.\\HidHide", 0, KEY_READ | KEY_WOW64_64KEY, &k) == ERROR_SUCCESS) {
                if (RegQueryValueExW(k, L"Path", nullptr, nullptr, (BYTE*)buf, &n) == ERROR_SUCCESS) {
                    p = buf; if (!p.empty() && p.back() != L'\\') p += L'\\'; p += L"x64\\HidHideCLI.exe";
                }
                RegCloseKey(k);
            }
            if (p.empty() || GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) p = L"C:\\Program Files\\Nefarius Software Solutions\\HidHide\\x64\\HidHideCLI.exe";
        }
        cli_ = p; available_ = GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES;
        LOGI("hidhide: cli %ls -> %s", p.c_str(), available_ ? "found" : "missing");
        return available_;
    }
    bool Available() const { return available_; }
    bool Cloaked() const { return cloaked_; }

    // direct_apps: may read the real pad even while it is hidden from everyone else.
    void SetExtraApps(const std::vector<std::wstring>& apps) { extraApps_ = Usable(apps); }
    // Steam's own processes: must never see the real pad, in either mode.
    void SetSteamApps(const std::vector<std::wstring>& apps) { steamApps_ = Usable(apps); if (steamApps_.empty()) LOGW("hidhide: no usable Steam path, cannot hide the real pad from Steam only"); }

    // Inverse mode (HidHide "inverse application list"): the registered apps are the ONLY ones that cannot see the
    // hidden pad. Register just Steam, and every game/emulator/desktop app reads the real pad directly (lowest latency)
    // while Steam still sees only the virtual Deck. Nothing per app to configure.
    //   on  -> hidden from Steam only
    //   off -> hidden from everyone but OnePad and direct_apps (while Steam turns the pad into input for the program in front)
    // The Xbox node is re-plugged so whoever already holds the pad has to re-open it through the filter.
    bool InverseActive() const { return appsKnown_ && inverseActive_; }
    void SwitchInverse(bool on) {
        if (!available_ || (appsKnown_ && on == inverseActive_)) return;
        uint64_t now = GetTickCount64(); if (now < retryTick_) return;
        if (!RegisterApps(on)) { retryTick_ = now + 10000; LOGW("hidhide: switch to inverse %s not confirmed, retrying in 10 s (HidHide Configuration Client open?)", on ? "ON" : "OFF"); return; }
        Replug(hidden_);
        LOGI("hidhide: %s", on ? "inverse ON - real pad hidden from Steam only (apps read it directly)" : "inverse OFF - real pad hidden from every app (Steam handles the pad)");
    }

    // Put every Xbox node of the controller on HidHide's list. Windows gives the pad another instance (IG_00 <-> IG_01) when it
    // re-enumerates - after sleep, a reconnect or our own re-plug - and one that is not on the list is visible to Steam as a second
    // controller. So this is repeated for a while after each of those (see WatchNodes), not just once at the start.
    void HideNodes() {
        if (!available_) return;
        std::vector<std::wstring> fresh;
        auto add = [&](const wchar_t* enumerator, const wchar_t* prefix) {   // present or not: a known node is then hidden before it comes back
            for (auto& id : FindInstanceIds(enumerator, prefix, false)) if (std::find(hidden_.begin(), hidden_.end(), id) == hidden_.end()) fresh.push_back(id);
        };
        add(L"USB", L"USB\\VID_2993&PID_0012&MI_00");
        add(L"USB", L"USB\\VID_2993&PID_0012&IG_");   // USB-level child of MI_00
        add(L"HID", L"HID\\VID_2993&PID_0012&IG_");   // DirectInput "Controller"
        if (fresh.empty()) return;
        std::wstring args; for (auto& id : fresh) args += L"--dev-hide \"" + id + L"\" ";
        if (!Run(args)) { WatchNodes(); return; }   // not remembered: the next pass tries again
        hidden_.insert(hidden_.end(), fresh.begin(), fresh.end());
        if (cloaked_) { LOGI("hidhide: %zu new Xbox node(s) hidden", fresh.size()); Replug(fresh); }   // someone may have opened it already
    }
    void WatchNodes() { watchUntil_ = GetTickCount64() + 20000; }                        // the controller (re)appeared or was re-plugged
    void Tick() { if (cloaked_ && GetTickCount64() < watchUntil_) HideNodes(); }

    void Prepare() {   // application list and nodes; the cloak itself is switched separately
        if (!available_) return;
        if (!appsKnown_) RegisterApps(false);
        HideNodes();
        if (hidden_.empty()) LOGW("hidhide: controller Xbox nodes not present yet");
    }
    void SetCloak(bool on) {
        if (!available_) return;
        if (on) Prepare();
        if (on == cloaked_ && cloakKnown_) return;
        Run(on ? L"--cloak-on" : L"--cloak-off");
        cloaked_ = on; cloakKnown_ = true;
        Replug(hidden_);   // processes that already hold the pad (Steam, games) must re-open it through the filter
        LOGI("hidhide: cloak %s (%zu nodes)", on ? "ON - real Xbox pad hidden" : "OFF - real Xbox pad visible", hidden_.size());
    }
    void Release() {   // uncloak and forget the nodes (on exit / --restore)
        if (!available_) return;
        Run(L"--cloak-off");
        if (inverseActive_) { Run(L"--inv-off"); for (auto& a : steamApps_) Run(L"--app-unreg \"" + a + L"\""); }
        for (auto& id : hidden_) Run(L"--dev-unhide \"" + id + L"\"");
        Replug(hidden_);
        cloaked_ = false; cloakKnown_ = true; hidden_.clear(); appsKnown_ = inverseActive_ = false;
    }

private:
    // Make HidHide's application list exactly the wanted set and set the mode that goes with it:
    //   inverse  -> Steam processes only (they are the ones that must NOT see the pad)
    //   normal   -> OnePad (rumble via XInput) + direct_apps (they are the ones that MAY see the pad)
    // HidHide lets a program open the pad when (listed XOR inverse). With Steam listed, "--inv-off" on its own therefore whitelists Steam,
    // and so does registering Steam before "--inv-on"; Steam grabs a visible pad within a second and never lets go (every press arrives
    // twice until Steam is restarted). So list and mode go into ONE HidHideCLI call, which applies them back to back when it exits.
    bool RegisterApps(bool inverse) {
        wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
        std::vector<std::wstring> normal = Usable({exe}); for (auto& a : extraApps_) if (!Contains(steamApps_, a)) normal.push_back(a);
        const std::vector<std::wstring>& want = inverse ? steamApps_ : normal;
        // Out goes everything else: what HidHide lists (spelled as stored, see ParseApps) and, should that query fail, the other mode's set.
        std::string text; Run(L"--app-list", &text);
        std::vector<std::wstring> drop = Usable(ParseApps(text)); const auto& other = inverse ? normal : steamApps_; drop.insert(drop.end(), other.begin(), other.end());
        std::wstring args;
        for (auto& d : drop) if (!Contains(want, d) && d.find(L"HidHideCLI.exe") == std::wstring::npos) args += L"--app-unreg \"" + d + L"\" ";
        for (auto& w : want) args += L"--app-reg \"" + w + L"\" ";
        args += inverse ? L"--inv-on" : L"--inv-off";
        if (!Run(args)) return false;
        // HidHideCLI exits with 0 even when it rejected the call, so look at the result.
        if (!Run(L"--inv-state --app-list", &text)) return false;
        bool ok = (text.find("--inv-on") != std::string::npos) == inverse;
        std::vector<std::wstring> now = ParseApps(text);
        for (auto& a : steamApps_) if (Contains(now, a) != inverse) ok = false;
        if (ok) { inverseActive_ = inverse; appsKnown_ = true; }
        return ok;
    }
    // Paths HidHideCLI accepts. One bad path makes it drop the whole call (with exit code 0): it wants an absolute path to an ".exe" on a
    // mounted local volume, with an upper-case drive letter (Steam's registry SteamPath is lower case, "d:/steam").
    static std::vector<std::wstring> Usable(const std::vector<std::wstring>& in) {
        std::vector<std::wstring> out;
        for (auto p : in) {
            wchar_t vol[64]; bool ok = p.size() > 7 && p[1] == L':' && p[2] == L'\\' && p.find(L'"') == std::wstring::npos && _wcsicmp(p.c_str() + p.size() - 4, L".exe") == 0;
            if (ok) { p[0] = (wchar_t)towupper(p[0]); ok = GetVolumeNameForVolumeMountPointW(p.substr(0, 3).c_str(), vol, 64) != 0; }
            if (ok) out.push_back(p); else LOGW("hidhide: path skipped (need a full path to an .exe on a local drive): %ls", p.c_str());
        }
        return out;
    }
    static bool Contains(const std::vector<std::wstring>& v, const std::wstring& s) { for (auto& x : v) if (_wcsicmp(x.c_str(), s.c_str()) == 0) return true; return false; }

    // Re-plug nodes so that programs holding them must re-open them through the filter. A restart may enumerate the pad as a new instance.
    // Done in the background: when a program refuses to let go of the pad, Windows waits more than 5 s before it gives up, and input
    // routing and the tray menu must not stand still for that long.
    void Replug(const std::vector<std::wstring>& ids) {
        WatchNodes();
        std::lock_guard<std::mutex> g(replugMutex_);
        for (auto& id : ids) if (!Contains(replugIds_, id)) replugIds_.push_back(id);
        if (replugBusy_ || replugIds_.empty()) return;   // a running thread picks them up
        if (replugThread_.joinable()) replugThread_.join();
        replugBusy_ = true;
        replugThread_ = std::thread([this] {
            for (;;) {
                std::vector<std::wstring> now;
                { std::lock_guard<std::mutex> g(replugMutex_); if (replugIds_.empty()) { replugBusy_ = false; return; } now.swap(replugIds_); }
                bool usb = false;
                for (auto& id : now) if (id.rfind(L"USB\\", 0) == 0) { usb = true; RestartDevNode(id); }
                if (!usb) for (auto& id : now) RestartDevNode(id);   // USB nodes take their HID children along
            }
        });
    }

    // Run HidHideCLI without a window; out (optional) receives what it prints.
    bool Run(const std::wstring& args, std::string* out = nullptr) {
        std::wstring cmd = L"\"" + cli_ + L"\" " + args;
        STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; PROCESS_INFORMATION pi{};
        HANDLE rd = nullptr, wr = nullptr, nul = INVALID_HANDLE_VALUE;
        if (out) {
            out->clear();
            SECURITY_ATTRIBUTES sa{}; sa.nLength = sizeof sa; sa.bInheritHandle = TRUE;
            if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
            SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
            nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);   // HidHideCLI checks the type of its stdin and fails without a valid one
            si.dwFlags |= STARTF_USESTDHANDLES; si.hStdInput = nul; si.hStdOutput = wr; si.hStdError = wr;
        }
        std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
        bool started = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, out != nullptr, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi) != 0;
        if (!started) LOGE("hidhide: launch failed %lu", GetLastError());
        if (out) { CloseHandle(wr); if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul); }
        DWORD code = 1;
        if (started) {
            if (out) { char b[4096]; DWORD n; while (ReadFile(rd, b, sizeof b, &n, nullptr) && n) out->append(b, n); }
            if (WaitForSingleObject(pi.hProcess, 10000) == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code); else TerminateProcess(pi.hProcess, 1);
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }
        if (out) CloseHandle(rd);
        LOGI("hidhide: %ls -> %lu", args.substr(0, 700).c_str(), code);
        return code == 0;
    }
    // "--app-list" output, one registered path per entry, spelled exactly as HidHide stores it
    // (HidHide dedupes case-insensitively on --app-reg but --app-unreg must match the stored spelling).
    static std::vector<std::wstring> ParseApps(const std::string& text) {
        std::vector<std::wstring> out; size_t p = 0;
        while ((p = text.find("--app-reg \"", p)) != std::string::npos) {
            p += 11; size_t q = text.find('"', p); if (q == std::string::npos) break;
            out.push_back(Widen(text.substr(p, q - p))); p = q + 1;
        }
        return out;
    }
    std::wstring cli_; bool available_ = false, cloaked_ = false, cloakKnown_ = false;
    bool inverseActive_ = false, appsKnown_ = false; uint64_t retryTick_ = 0, watchUntil_ = 0;
    std::vector<std::wstring> hidden_, extraApps_, steamApps_;
    std::thread replugThread_; std::mutex replugMutex_; std::vector<std::wstring> replugIds_; bool replugBusy_ = false;
};

} // namespace onepad
