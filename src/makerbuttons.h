// OnePad - what the maker's software does with the two system buttons of the 3D One, and how to keep it from doing so.
//
// The Windows service GearService ("3D Zone Service") watches the controller: when the abxylute button (Home) is let go it starts the game
// launcher 3D Zone, for the settings button (Setup) the sidebar app Prd.exe - each only if it is not running yet. While Prd.exe runs, hidden or
// not, it shows and hides its sidebar at the settings button by itself. A running Prd.exe takes one-word commands on a named pipe (a second
// copy of it uses that): Main, Hide, Close ...
// So the service is paused while OnePad runs and started again when it exits; nothing is changed permanently. If only one of the two is
// switched off, OnePad opens the other one in the service's place.
#pragma once
#include "common.h"
#include "hidhide.h"
#include <atomic>
#include <initializer_list>

namespace onepad {

class MakerButtons {
public:
    enum { Home = 1, Setup = 2 };
    static bool Installed() { SC_HANDLE s = Service(SERVICE_QUERY_STATUS); if (!s) return false; CloseServiceHandle(s); return true; }

    void SetOptions(bool homeOpens, bool setupOpens) { homeOpens_ = homeOpens; setupOpens_ = setupOpens; Tick(); }
    // Every two seconds: the maker's own task starts the service again after sleep, and 3D Zone starts the sidebar app.
    void Tick() {
        bool pause = !homeOpens_ || !setupOpens_;
        if (pause && Running()) { paused_ = Control(true); LOGI("maker buttons: GearService %s", paused_ ? "paused while OnePad runs" : "could not be paused"); }
        else if (!pause && paused_) Resume();
        if (!setupOpens_ && ProcessRunning(L"Prd.exe") && !SidebarInUse()) {   // idle in the background: it would open at the next press
            if (++idle_ == 2) LOGI("maker buttons: closing the idle sidebar app%s", Tell("Close") ? "" : " (it does not listen)");
            if (idle_ == 5) { LOGI("maker buttons: it is still there, ending it: %s", End(L"Prd.exe") ? "done" : "failed"); idle_ = 0; }
        } else idle_ = 0;
    }
    // Which buttons were let go (Home, Setup) or pressed (the same << 2), 0 = none. Called for every controller report.
    int Changes(uint8_t buttons1) {
        uint8_t was = last_.exchange(buttons1), up = was & (uint8_t)~buttons1, down = buttons1 & (uint8_t)~was;
        return (up & 0x40 ? Home : 0) | (up & 0x80 ? Setup : 0) | (down & 0x40 ? Home << 2 : 0) | (down & 0x80 ? Setup << 2 : 0);
    }
    // A button changed: from the press on, look out for what may come up although it is switched off. What was already open stays open.
    void OnChange(int change) {
        if (change >> 2) { watch_ = change >> 2; barWas_ = GameBarUp(); sidebarWas_ = Sidebar(); sent_ = 0; }
        until_ = GetTickCount64() + 4000;
        if (change & (Home | Setup)) Open(change & (Home | Setup));
    }
    // For the log, after the abxylute button with the Game Bar switched off. Winhanced has a setting of its own for the guide button.
    bool GameBarOff(int pressed) const { return (pressed & Home) && !GameBarButton(); }
    int Pressed() const { return watch_; }
    std::string GameBarText() const {
        return std::string("Game Bar ") + (GameBarUp() ? "is up" : "is not up") + (barWas_ ? " (and was before)" : "") + (ProcessRunning(L"GameBar.exe") ? "" : ", not running")
             + (ProcessRunning(L"WHService.exe") || ProcessRunning(L"Winhanced.exe") ? ", Winhanced is running" : "");
    }
    bool AnyOff() const { return !homeOpens_ || !setupOpens_ || !GameBarButton(); }
    // Every 30 ms after a button; false = no longer needed.
    bool Watch() {
        ULONGLONG now = GetTickCount64(); if (now > until_ || !watch_) { watch_ = 0; return false; }
        if (now < next_ || sent_ >= 3) return true;
        if ((watch_ & Setup) && !setupOpens_ && !sidebarWas_ && Sidebar()) {
            sent_++; next_ = now + 500; LOGI("maker buttons: the sidebar opened, hiding it%s", Tell("Hide") ? "" : " (it does not listen)");
        }
        // Windows' own switch is not always enough, at least until the next restart. Win+G closes the Game Bar, Esc if that did not.
        if (int up = (watch_ & Home) && !GameBarButton() ? GameBarUp() & ~barWas_ : 0) {   // Win+G on a hidden one would open it, so only now
            LOGI("maker buttons: the Game Bar opened although it is switched off, closing it (%s, %s)", sent_ ? "Esc" : "Win+G", up & 1 ? "in front" : "not in front");
            if (!sent_) Keys({VK_LWIN, 'G'}); else if (up & 1) Keys({VK_ESCAPE});   // Esc goes to whatever is in front
            sent_++;
            next_ = now + 700;
        }
        return true;
    }
    void Open(int button) {   // in the service's place
        if (!paused_) return;
        if ((button & Home) && homeOpens_ && !ProcessRunning(L"gear.exe")) Launch(L"cmd.exe /s /c \"\"" + Dir() + L"GearLaunch.bat\"\"");   // doubled: cmd drops the outer quotes, "(x86)" needs the inner ones
        if ((button & Setup) && setupOpens_ && !ProcessRunning(L"Prd.exe")) Launch(L"\"" + Dir() + L"Settings\\Prd.exe\" Main");
    }
    void Resume() { if (paused_) { paused_ = false; LOGI("maker buttons: GearService %s", Control(false) ? "started again" : "could not be started"); } }

    // Windows' own setting (Settings > Gaming > Game Bar): the controller's guide button opens the Game Bar. On when it was never touched.
    static bool GameBarButton() { DWORD v = 1, n = sizeof v; RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"UseNexusForGameBarEnabled", RRF_RT_REG_DWORD, nullptr, &v, &n); return v != 0; }
    static bool SetGameBarButton(bool on) {
        DWORD v = on ? 1 : 0; return RegSetKeyValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"UseNexusForGameBarEnabled", REG_DWORD, &v, sizeof v) == ERROR_SUCCESS;
    }
private:
    static std::wstring Dir() { return L"C:\\Program Files (x86)\\Gear\\"; }
    static SC_HANDLE Service(DWORD access) {
        SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT); if (!m) return nullptr;
        SC_HANDLE s = OpenServiceW(m, L"GearService", access); CloseServiceHandle(m); return s;
    }
    static bool Running() {
        SC_HANDLE s = Service(SERVICE_QUERY_STATUS); if (!s) return false;
        SERVICE_STATUS st{}; bool r = QueryServiceStatus(s, &st) && st.dwCurrentState == SERVICE_RUNNING; CloseServiceHandle(s); return r;
    }
    static bool Control(bool stop) {
        SC_HANDLE s = Service(SERVICE_START | SERVICE_STOP); if (!s) return false;
        SERVICE_STATUS st{}; bool r = stop ? ControlService(s, SERVICE_CONTROL_STOP, &st) != 0 : StartServiceW(s, 0, nullptr) || GetLastError() == ERROR_SERVICE_ALREADY_RUNNING;
        CloseServiceHandle(s); return r;
    }
    // Is the Game Bar up? Bit 1: in front, bit 2: one of its windows is on the screen (it can come up without taking the focus). A store app's
    // window can belong to ApplicationFrameHost.exe with the app's own window inside; EnumWindows leaves such windows out, FindWindowEx does not.
    static int GameBarUp() {
        const wchar_t* core = L"Windows.UI.Core.CoreWindow"; int up = 0;
        HWND f = GetForegroundWindow();
        if (f && OnScreen(f)) { HWND in = FindWindowExW(f, nullptr, core, nullptr); if (IsGameBar(f) || (in && IsGameBar(in))) up |= 1; }
        HWND w = nullptr; for (int i = 0; i < 200 && (w = FindWindowExW(nullptr, w, core, nullptr)) != nullptr; i++) if (OnScreen(w) && IsGameBar(w)) { up |= 2; break; }
        return up;
    }
    static bool IsGameBar(HWND w) { return IsExe(w, L"GameBar.exe") || IsExe(w, L"XboxGameBarWidgets.exe"); }
    static bool OnScreen(HWND w) {   // store apps' windows stay "visible" while Windows keeps them cloaked
        typedef HRESULT(WINAPI* Get)(HWND, DWORD, PVOID, DWORD);
        static Get get = (Get)(void*)GetProcAddress(LoadLibraryW(L"dwmapi.dll"), "DwmGetWindowAttribute");
        DWORD cloaked = 0; if (get) get(w, 14 /* DWMWA_CLOAKED */, &cloaked, sizeof cloaked);
        return IsWindowVisible(w) && !cloaked;
    }
    static bool IsExe(HWND w, const wchar_t* exe) {
        DWORD pid = 0; GetWindowThreadProcessId(w, &pid); HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return false;
        wchar_t p[MAX_PATH] = L""; DWORD n = MAX_PATH; bool r = false;
        if (QueryFullProcessImageNameW(h, 0, p, &n)) { const wchar_t* b = wcsrchr(p, L'\\'); r = b && !_wcsicmp(b + 1, exe); }
        CloseHandle(h); return r;
    }
    static void Keys(std::initializer_list<int> keys) {   // press in order, let go in reverse
        INPUT in[8]{}; UINT n = 0;
        for (int k : keys) { in[n].type = INPUT_KEYBOARD; in[n].ki.wVk = (WORD)k; in[n].ki.wScan = (WORD)MapVirtualKeyW(k, MAPVK_VK_TO_VSC); in[n].ki.dwFlags = k == VK_LWIN ? KEYEVENTF_EXTENDEDKEY : 0; n++; }
        for (UINT d = n; d--;) { in[n] = in[d]; in[n].ki.dwFlags |= KEYEVENTF_KEYUP; n++; }
        SendInput(n, in, sizeof(INPUT));
    }
    // Windows of Prd.exe that are on the screen. Its performance overlay counts (closing the app would take it away: then the sidebar is only
    // hidden when it opens), its notices do not: they are there without anybody using the app.
    static bool Sidebar() { HWND w = FindWindowW(nullptr, L"TX_PRD_SIDEBAR"); return w && OnScreen(w); }
    static bool SidebarInUse() {
        bool used = false;
        EnumWindows([](HWND w, LPARAM l) -> BOOL {
            RECT r; wchar_t t[64] = L""; GetWindowTextW(w, t, 64);
            if (!IsWindowVisible(w) || !GetWindowRect(w, &r) || r.right - r.left < 2 || r.bottom - r.top < 2) return TRUE;
            for (auto n : {L"TX_PRD_NOTIFY", L"TX_PRD_PrdPrompt"}) if (!wcscmp(t, n)) return TRUE;
            if (IsExe(w, L"Prd.exe")) *(bool*)l = true;
            return !*(bool*)l;
        }, (LPARAM)&used);
        return used;
    }
    static bool Tell(const char* word) {
        HANDLE p = CreateFileW(L"\\\\.\\pipe\\PrdComName", GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr); if (p == INVALID_HANDLE_VALUE) return false;
        DWORD n; bool ok = WriteFile(p, word, (DWORD)strlen(word), &n, nullptr) != 0; CloseHandle(p); return ok;
    }
    static bool End(const wchar_t* exe) {
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (snap == INVALID_HANDLE_VALUE) return false;
        PROCESSENTRY32W pe{}; pe.dwSize = sizeof pe; bool ok = false;
        if (Process32FirstW(snap, &pe)) do {
            if (_wcsicmp(pe.szExeFile, exe) != 0) continue;
            HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID); if (h) { ok = TerminateProcess(h, 0) != 0; CloseHandle(h); }
        } while (Process32NextW(snap, &pe));
        CloseHandle(snap); return ok;
    }
    static void Launch(std::wstring cmd) {
        STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; std::wstring dir = Dir();
        bool ok = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir.c_str(), &si, &pi) != 0;
        LOGI("maker buttons: %s%s", Narrow(cmd).c_str(), ok ? "" : " could not be started"); if (ok) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    }
    bool homeOpens_ = true, setupOpens_ = true, paused_ = false; int idle_ = 0; std::atomic<uint8_t> last_{0};
    int watch_ = 0, sent_ = 0; ULONGLONG until_ = 0, next_ = 0; int barWas_ = 0; bool sidebarWas_ = false;
};

} // namespace onepad
