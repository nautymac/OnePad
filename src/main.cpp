// OnePad - abxylute 3D One trackpad / grip / gyro translation service (tray application)
#include "common.h"
#include "config.h"
#include "vendor.h"
#include "devctl.h"
#include "output.h"
#include "engine.h"
#include "deck.h"
#include "eyehint.h"
#include "lights.h"
#include "hidhide.h"
#include "makerbuttons.h"
#include "autostart.h"
#include <shellapi.h>
#include <commctrl.h>

using namespace onepad;

namespace {

const UINT WM_TRAY = WM_APP + 10;
const UINT WM_APPLY = WM_APP + 11;
const UINT WM_DEVICE = WM_APP + 12;
const UINT WM_SAVEBIAS = WM_APP + 13;
const UINT WM_MAKERBUTTON = WM_APP + 20;
const UINT WM_DECK = WM_APP + 14;
const UINT ID_TIMER = 1;
const UINT ID_WATCH = 2;   // short-lived: what comes up after a system button

enum MenuId {
    ID_ENABLED = 1, ID_PAD_R = 100, ID_PAD_L = 200, ID_HAPTIC_R = 300, ID_HAPTIC_L = 301, ID_STEAM_HAPTICS = 310, ID_DOT = 320, ID_ZONE = 330, ID_SIDEBAR = 331, ID_GAMEBAR = 332, ID_SWAP = 333,
    ID_GYRO = 400, ID_GYRO_CAL = 420, ID_GYRO_STOCK = 421, ID_OPEN_CFG = 500, ID_RELOAD = 501, ID_OPEN_LOG = 502, ID_RESTORE_FW = 503, ID_REPORT = 504, ID_STATUS = 600, ID_BATTERY = 601, ID_DECK = 700, ID_DECK_STATUS = 701, ID_DESKTOP_STEAM = 705, ID_STEAM_ONLY = 706, ID_AUTOSTART = 710, ID_LANG = 720, ID_LIGHTS = 730, ID_LIGHTS_RESET = 731, ID_EXIT = 999
};

struct FirmwareBackup { bool valid = false; uint8_t tpMode[2] = {1, 1}; bool tpOn[2] = {true, true}; uint8_t keymap[2][2] = {{28, 32}, {28, 32}}; };

class App {
public:
    int Run(HINSTANCE hinst, const std::string& args) {
        dataDir_ = DataDir(); cfgPath_ = dataDir_ + L"onepad.ini"; backupPath_ = dataDir_ + L"firmware-backup.ini";
        Log::I().Open(dataDir_ + L"onepad.log");
        bool console = args.find("--console") != std::string::npos;
        if (console) { AllocConsole(); FILE* f; freopen_s(&f, "CONOUT$", "w", stdout); Log::I().SetConsole(true); }
        LOGI("==== OnePad start (elevated=%d) args='%s'", IsElevated() ? 1 : 0, args.c_str());
        SetUiLang(Lower(IniGet(ReadIni(cfgPath_), "general", "language", "auto")));   // first: message boxes may follow right away
        if (args.find("--config") != std::string::npos) { EnsureConfig(); ShellExecuteW(nullptr, L"open", L"notepad.exe", cfgPath_.c_str(), nullptr, SW_SHOW); return 0; }
        if (args.find("--autostart") != std::string::npos) {   // from the installer, which cannot start OnePad when it asks for a reboot
            EnsureConfig();
            if (ReadIni(cfgPath_).empty()) { Autostart::Install(); return 0; }   // unreadable: never overwrite it
            LoadConfig(cfgPath_, cfg_);
            if (!cfg_.autostartReset) { cfg_.autostart = cfg_.autostartReset = true; SaveConfig(cfgPath_, cfg_); }   // on once for everyone, then the user's choice counts
            if (cfg_.autostart) Autostart::Install();
            return 0;
        }
        if (!vendor_.Load()) { MessageBoxW(nullptr, Tr(L"sapjoyapis.dll 을 불러올 수 없습니다. bin 폴더에 DLL이 있어야 합니다.", L"Cannot load sapjoyapis.dll. The DLL must be in the bin folder."), L"OnePad", MB_ICONERROR); return 1; }
        if (args.find("--restore") != std::string::npos) { RestoreOnly(); return 0; }
        if (args.find("--uninstall") != std::string::npos) {   // stop a running instance, drop the logon task, restore the controller
            HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\OnePad.Stop"); if (ev) { SetEvent(ev); CloseHandle(ev); Sleep(4000); }
            Autostart::Uninstall(); RestoreOnly(); return 0;
        }
        if (args.find("--stop") != std::string::npos) {
            HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, L"Local\\OnePad.Stop");
            if (ev) { SetEvent(ev); CloseHandle(ev); LOGI("stop requested"); } else LOGI("stop: no running instance");
            return 0;
        }

        HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\OnePad.SingleInstance");
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            if (mutex) CloseHandle(mutex);   // do not keep the running instance's mutex alive from here
            LOGW("already running");
            MessageBoxW(nullptr, Tr(L"OnePad 가 이미 실행 중입니다. (트레이 아이콘 확인)", L"OnePad is already running (see the tray icon)."), L"OnePad", MB_ICONINFORMATION | MB_TOPMOST);
            return 0;
        }
        (void)mutex;
        if (!IsElevated()) LOGW("not elevated: HID collection nodes cannot be disabled; pointer/wheel from the pads will leak to Windows");

        EnsureConfig();
        LoadConfig(cfgPath_, cfg_);
        RefreshConfigComments();
        Log::I().SetDebug(cfg_.debug);
        engine_.SetConfig(cfg_);
        ApplyEnabled();
        engine_.onApplyNeeded = [this] { PostMessageW(hwnd_, WM_APPLY, 0, 0); };
        engine_.onBiasUpdated = [this] { PostMessageW(hwnd_, WM_SAVEBIAS, 0, 0); };

        WNDCLASSW wc{}; wc.lpfnWndProc = &App::WndProcThunk; wc.hInstance = hinst; wc.lpszClassName = L"OnePadTrayWindow";
        RegisterClassW(&wc);
        hwnd_ = CreateWindowExW(0, wc.lpszClassName, L"OnePad", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hinst, this);
        LOGI("window=%p (err %lu)", hwnd_, GetLastError());
        stopEvent_ = CreateEventW(nullptr, TRUE, FALSE, L"Local\\OnePad.Stop");
        AddTray(hinst);

        if (!vendor_.Create([this](const VendorState& s) { OnVendorState(s); },
                            [this](bool arrived) { PostMessageW(hwnd_, WM_DEVICE, arrived ? 1 : 0, 0); })) {
            LOGE("SAPJoy_Create failed");
        }
        hidhide_.Locate(cfg_.hidhide.cli);
        { std::vector<std::wstring> w; for (auto& a : cfg_.hidhide.directApps) w.push_back(Widen(a)); hidhide_.SetExtraApps(w); hidhide_.SetSteamApps(SteamExes()); }
        UpdateCloak(true);
        if (cfg_.deck.enabled) StartDeck();
        // Self-registering logon autostart: the first run installs the Task Scheduler entry, nothing else to do by hand.
        autostartOn_ = Autostart::Installed();
        if (cfg_.autostart && !autostartOn_) { autostartOn_ = Autostart::Install(); LOGI("autostart: %s", autostartOn_ ? "registered" : "registration failed"); }
        SetTimer(hwnd_, ID_TIMER, 500, nullptr);
        eyeHint_.SetMode(EyeHint::FromString(cfg_.screen3d.dot));
        makerButtons_.SetOptions(cfg_.buttons.homeOpensZone, cfg_.buttons.setupOpensSidebar);

        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
        Shutdown();
        return 0;
    }

private:
    static LRESULT CALLBACK WndProcThunk(HWND h, UINT m, WPARAM w, LPARAM l) {
        App* self;
        if (m == WM_NCCREATE) { self = (App*)((CREATESTRUCTW*)l)->lpCreateParams; SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self); self->hwnd_ = h; }
        else self = (App*)GetWindowLongPtrW(h, GWLP_USERDATA);
        return self ? self->WndProc(h, m, w, l) : DefWindowProcW(h, m, w, l);
    }
    LRESULT WndProc(HWND h, UINT m, WPARAM w, LPARAM l) {
        switch (m) {
            case WM_TRAY:
                if (LOWORD(l) == WM_RBUTTONUP || LOWORD(l) == WM_LBUTTONUP || LOWORD(l) == WM_CONTEXTMENU) ShowMenu();
                return 0;
            case WM_COMMAND: OnCommand(LOWORD(w)); return 0;
            case WM_APPLY: Apply(); return 0;
            case WM_DEVICE:
                if (w) {
                    devicePresent_ = true; lastApplied_ = FirmwareBackup(); keymapApplied_ = false; Backup();
                    if (!cfg_.enabled && PendingRestore()) RestoreFirmware();   // a previous exit could not reach the absent controller
                    Apply();
                    lamps_.Again(); lightsStale_ = true; lightsTries_ = 0;
                    hidhide_.WatchNodes(); // its Xbox side may come back as another instance
                    AttachDeck();          // the virtual Steam Deck exists only while the 3D One is connected
                    UpdateCloak(true); UpdateTip();
                }
                else {
                    devicePresent_ = false;
                    // No 3D One: unplug the virtual Deck only if it stays away (sleep/reconnect cycles must not churn the vhci).
                    detachDueTick_ = GetTickCount64() + (uint64_t)std::max(0, cfg_.deck.detachDelaySec) * 1000;
                    UpdateCloak(true); UpdateTip();
                }
                return 0;
            case WM_SAVEBIAS: { double b[2][3]; bool v[2]; engine_.GetBias(b, v); memcpy(cfg_.gyro.bias, b, sizeof b); cfg_.gyro.biasValid[0] = v[0]; cfg_.gyro.biasValid[1] = v[1]; SaveConfig(cfgPath_, cfg_); CalibrationDone(); return 0; }
            case WM_MAKERBUTTON:
                if ((int)w >> 2) frontAtPress_ = GetForegroundWindow();
                makerButtons_.OnChange((int)w); SetTimer(hwnd_, ID_WATCH, 30, nullptr); return 0;
            case WM_DECK: deckClaimed_ = w != 0; ApplyEnabled(); UpdateTip(); return 0;
            case WM_TIMER:
                if (w == ID_WATCH) {
                    int pressed = makerButtons_.Pressed(); if (makerButtons_.Watch()) return 0;
                    KillTimer(hwnd_, ID_WATCH);
                    if (makerButtons_.GameBarOff(pressed)) LOGI("abxylute button: %s", makerButtons_.GameBarText().c_str());
                    if (GetForegroundWindow() != frontAtPress_ && makerButtons_.AnyOff()) LOGI("system button: something else came to the front, %s", FrontText().c_str());
                    return 0;
                }
                if (stopEvent_ && WaitForSingleObject(stopEvent_, 0) == WAIT_OBJECT_0) { LOGI("stop event received (restart expected: keeping HidHide cloak so Steam cannot re-adopt the real pad)"); keepCloak_ = true; PostQuitMessage(0); return 0; }
                if (++cloakTicks_ % 4 == 0) UpdateCloak(false);
                TrackForeground(); FollowEffect();
                ApplyEnabled();   // foreground may have changed (game <-> desktop)
                if (++timerTicks_ % 4 == 0) { FollowSteam(); FollowLights(); makerButtons_.Tick(); UpdateTip(); }
                if (applyRetry_ && timerTicks_ % 4 == 0 && cfg_.enabled && vendor_.Present()) { applyRetry_ = false; Apply(); }
                if (!vendor_.Present() && deckAttached_ && detachDueTick_ && GetTickCount64() >= detachDueTick_) { detachDueTick_ = 0; LOGI("deck: controller absent for %d s, unplugging virtual controller", cfg_.deck.detachDelaySec); DetachDeck(); }
                if (deckAttached_ && timerTicks_ % 60 == 0 && !DeckEnumerated()) { LOGW("deck: health check: attached but not enumerated, recovering"); deckAttached_ = false; deck_.ResetClaim(); AttachDeck(); }
                return 0;
            case WM_CLOSE: case WM_QUERYENDSESSION: if (m == WM_QUERYENDSESSION) { sessionEnds_ = true; Shutdown(); return TRUE; } PostQuitMessage(0); return 0;
            case WM_DESTROY: PostQuitMessage(0); return 0;
        }
        if (m == taskbarCreated_) { AddTray((HINSTANCE)GetModuleHandleW(nullptr)); return 0; }
        return DefWindowProcW(h, m, w, l);
    }

    void EnsureConfig() { if (GetFileAttributesW(cfgPath_.c_str()) == INVALID_FILE_ATTRIBUTES) { SaveConfig(cfgPath_, Config()); LOGI("default config written: %ls", cfgPath_.c_str()); } }

    // An ini without the language key comes from the installer or an older version, with Korean comments: write it once in the UI language.
    void RefreshConfigComments() {
        IniData d = ReadIni(cfgPath_);
        if (d.empty() || !IniGet(d, "general", "language", "").empty()) return;   // unreadable (never overwrite it) or already done
        SaveConfig(cfgPath_, cfg_); LOGI("config: rewritten once with comments in the UI language");
    }

    void AddTray(HINSTANCE hinst) {
        taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
        NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = hwnd_; n.uID = 1; n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; n.uCallbackMessage = WM_TRAY;
        n.hIcon = (HICON)LoadImageW(hinst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
        if (!n.hIcon) n.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
        wcscpy_s(n.szTip, L"OnePad"); BOOL ok = Shell_NotifyIconW(NIM_ADD, &n); trayAdded_ = true;
        LOGI("tray icon %s (icon=%p)", ok ? "added" : "FAILED", n.hIcon);
        UpdateTip();
    }
    // Each half has its own battery; level in percent, as the vendor SDK delivers it. Empty while neither half reports one.
    std::wstring BatteryText() {
        uint32_t b = battery_; int l = b & 0xFF, r = (b >> 16) & 0xFF;
        if (!engine_.DevicePresent() || (!l && !r)) return L"";
        auto pct = [](int v) { return v >= 1 && v <= 100 ? std::to_wstring(v) + L"%" : std::wstring(L"?"); };
        return std::wstring(Tr(L"배터리: 왼쪽 ", L"Battery: left ")) + pct(l) + Tr(L", 오른쪽 ", L", right ") + pct(r);
    }
    void LogBattery() {   // on change, at most once a minute (the status byte is not documented: keep the raw values for reference)
        uint32_t b = battery_; uint64_t now = GetTickCount64();
        if (b == batteryLogged_ || now < batteryLogTick_ || !engine_.DevicePresent()) return;
        batteryLogged_ = b; batteryLogTick_ = now + 60000;
        LOGI("battery: left level=%u status=%u, right level=%u status=%u", b & 0xFF, (b >> 8) & 0xFF, (b >> 16) & 0xFF, b >> 24);
    }
    void UpdateTip() {
        LogBattery();
        if (!trayAdded_) return;
        NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = hwnd_; n.uID = 1; n.uFlags = NIF_TIP;
        std::wstring tip = L"OnePad - ";
        tip += !cfg_.enabled ? Tr(L"비활성", L"disabled") : !engine_.DevicePresent() ? Tr(L"컨트롤러 없음", L"no controller") : deckClaimed_ ? Tr(L"Steam이 Deck 컨트롤러 점유 중", L"Steam is using the Deck controller") : Tr(L"동작 중", L"running");
        if (cfg_.deck.enabled) tip += usbip_.Attached() ? Tr(L"\nDeck 에뮬: 연결됨", L"\nDeck emulation: connected") : deckWaits_ ? Tr(L"\nDeck 에뮬: Steam 대기 중", L"\nDeck emulation: waiting for Steam") : Tr(L"\nDeck 에뮬: 미연결", L"\nDeck emulation: not connected");
        std::wstring bat = BatteryText(); if (!bat.empty()) tip += L"\n" + bat;
        if (cfg_.enabled && engine_.DevicePresent()) { tip += L"\nR: " + Widen(PadModeName(engine_.EffectiveMode(true))) + L"  L: " + Widen(PadModeName(engine_.EffectiveMode(false))); }
        wcsncpy_s(n.szTip, tip.c_str(), _TRUNCATE); Shell_NotifyIconW(NIM_MODIFY, &n);
    }
    void CalibrationDone() {
        if (!calibrationAsked_) return;   // only answer the user, not the automatic calibration on the first start
        calibrationAsked_ = false;
        Notify(engine_.CalibratedSteady() ? Tr(L"자이로 마우스 보정 완료.", L"Gyro mouse calibrated.") : Tr(L"기기가 움직여 자이로 보정이 정확하지 않습니다. 평평한 곳에 내려놓고 다시 보정하세요.", L"The device was moving, so the gyro calibration is not accurate. Put it down on a table and calibrate again."));
    }
    void Notify(const wchar_t* text) {
        NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = hwnd_; n.uID = 1; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_INFO;
        wcscpy_s(n.szInfoTitle, L"OnePad"); wcsncpy_s(n.szInfo, text, _TRUNCATE); Shell_NotifyIconW(NIM_MODIFY, &n);
        LOGI("notify: %s", Narrow(text).c_str());
    }
    static const char* SteamHapticsName(int i) { return i == 1 ? "rumble" : i == 2 ? "pulse" : "off"; }
    void RemoveTray() { if (!trayAdded_) return; NOTIFYICONDATAW n{}; n.cbSize = sizeof n; n.hWnd = hwnd_; n.uID = 1; Shell_NotifyIconW(NIM_DELETE, &n); trayAdded_ = false; }

    static const wchar_t* PadModeLabel(PadMode m) {
        switch (m) {
            case PadMode::Mouse: return Tr(L"마우스 (터치패드)", L"Mouse (trackpad)"); case PadMode::Scroll: return Tr(L"스크롤", L"Scroll"); case PadMode::DPad: return Tr(L"D패드 (키)", L"D-pad (keys)");
            case PadMode::NativeTouchpad: return Tr(L"펌웨어: 터치패드 (Windows 포인터)", L"Firmware: touchpad (Windows pointer)"); case PadMode::NativeWheel: return Tr(L"펌웨어: 휠", L"Firmware: wheel");
            case PadMode::NativeLeftStick: return Tr(L"펌웨어: 왼쪽 스틱", L"Firmware: left stick"); case PadMode::NativeRightStick: return Tr(L"펌웨어: 오른쪽 스틱", L"Firmware: right stick"); case PadMode::Off: return Tr(L"끔", L"Off");
        }
        return L"?";
    }
    HMENU PadMenu(int base, const PadConfig& pc) {
        HMENU m = CreatePopupMenu();
        for (int i = 0; i < 8; i++) AppendMenuW(m, MF_STRING | (pc.mode == (PadMode)i ? MF_CHECKED : 0), base + i, PadModeLabel((PadMode)i));
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        for (int i = 0; i < 8; i++) AppendMenuW(m, MF_STRING | (pc.shiftMode == (PadMode)i ? MF_CHECKED : 0), base + 10 + i, (std::wstring(Tr(L"시프트: ", L"Shift: ")) + PadModeLabel((PadMode)i)).c_str());
        AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        // 2026-11-07: re-centred on the value in use (0.8 = "보통"); the user wanted room below it.
        static const double sens[] = {0.4, 0.5, 0.65, 0.8, 1.0, 1.2, 1.6};
        static const int steps[] = {80, 64, 50, 40, 32, 25, 20};   // scroll mode: pad units per wheel notch (40 = "보통", bigger = slower)
        const wchar_t* sensName[] = {Tr(L"가장 느림", L"slowest"), Tr(L"매우 느림", L"very slow"), Tr(L"느림", L"slow"), Tr(L"보통", L"normal"), Tr(L"빠름", L"fast"), Tr(L"매우 빠름", L"very fast"), Tr(L"최대", L"fastest")};
        bool scroll = pc.mode == PadMode::Scroll;   // scroll ignores `sensitivity`; its speed is scroll_step
        for (int i = 0; i < 7; i++) {
            wchar_t lbl[64];
            const wchar_t* def = (scroll ? steps[i] == 50 : std::fabs(sens[i] - 0.8) < 0.01) ? Tr(L" — 기본", L" — default") : L"";   // defaults chosen 2026-11-07
            if (scroll) swprintf(lbl, 64, Tr(L"스크롤 속도: %s (step %d)%s", L"Scroll speed: %s (step %d)%s"), sensName[i], steps[i], def);
            else swprintf(lbl, 64, Tr(L"민감도: %s (%.2f)%s", L"Sensitivity: %s (%.2f)%s"), sensName[i], sens[i], def);
            bool on = scroll ? pc.scrollStep == steps[i] : std::fabs(pc.sensitivity - sens[i]) < 0.05;
            AppendMenuW(m, MF_STRING | (on ? MF_CHECKED : 0), base + 20 + i, lbl);
        }
        if (pc.mode == PadMode::Mouse) {
            AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(m, MF_STRING | (pc.hold != TapAction::None ? MF_CHECKED : 0), base + 30, Tr(L"길게 누르기 = 오른쪽 클릭", L"Long press = right click"));
        }
        return m;
    }
    void ShowMenu() {
        HMENU menu = CreatePopupMenu();
        std::wstring status = engine_.DevicePresent() ? (Tr(L"컨트롤러 연결됨  펌웨어 ", L"Controller connected  firmware ") + Widen(vendor_.Version(SapRight))) : Tr(L"컨트롤러 없음", L"No controller");
        AppendMenuW(menu, MF_STRING | MF_DISABLED, ID_STATUS, status.c_str());
        std::wstring bat = BatteryText(); if (!bat.empty()) AppendMenuW(menu, MF_STRING | MF_DISABLED, ID_BATTERY, bat.c_str());
        AppendMenuW(menu, MF_STRING | (cfg_.enabled ? MF_CHECKED : 0), ID_ENABLED, Tr(L"활성", L"Enabled"));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)PadMenu(ID_PAD_R, cfg_.right), Tr(L"오른쪽 패드", L"Right pad"));
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)PadMenu(ID_PAD_L, cfg_.left), Tr(L"왼쪽 패드", L"Left pad"));
        HMENU hap = CreatePopupMenu();
        AppendMenuW(hap, MF_STRING | (cfg_.right.haptics ? MF_CHECKED : 0), ID_HAPTIC_R, Tr(L"오른쪽 패드 진동", L"Right pad vibration"));
        AppendMenuW(hap, MF_STRING | (cfg_.left.haptics ? MF_CHECKED : 0), ID_HAPTIC_L, Tr(L"왼쪽 패드 진동", L"Left pad vibration"));
        AppendMenuW(hap, MF_SEPARATOR, 0, nullptr);
        const wchar_t* sh[] = {Tr(L"Steam 트랙패드 햅틱: 끔", L"Steam's trackpad haptics: off"), Tr(L"Steam 트랙패드 햅틱: 짧은 진동", L"Steam's trackpad haptics: short rumble"), Tr(L"Steam 트랙패드 햅틱: 펄스", L"Steam's trackpad haptics: pulse")};
        for (int i = 0; i < 3; i++) AppendMenuW(hap, MF_STRING | (cfg_.deck.steamHaptics == SteamHapticsName(i) ? MF_CHECKED : 0), ID_STEAM_HAPTICS + i, sh[i]);
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)hap, Tr(L"햅틱", L"Haptics"));
        HMENU gy = CreatePopupMenu();
        bool off = cfg_.gyro.mode == GyroMode::Off;
        AppendMenuW(gy, MF_STRING | MF_GRAYED, 0, Tr(L"마우스 포인터를 움직이는 기능입니다. Steam 자이로는 별개이며 Steam에서 설정합니다", L"Moves the mouse pointer. This is not Steam's gyro: set that up in Steam"));
        AppendMenuW(gy, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(gy, MF_STRING | (off ? MF_CHECKED : 0), ID_GYRO + 0, Tr(L"끔", L"Off"));
        AppendMenuW(gy, MF_STRING | (!off && cfg_.gyro.activate == GyroActivate::Always ? MF_CHECKED : 0), ID_GYRO + 1, Tr(L"마우스: 항상", L"Mouse: always"));
        AppendMenuW(gy, MF_STRING | (!off && cfg_.gyro.activate == GyroActivate::Grip ? MF_CHECKED : 0), ID_GYRO + 2, Tr(L"마우스: 백버튼(L4/R4, gyro_hold) 누르는 동안", L"Mouse: while a back button is held (L4/R4 set to gyro_hold)"));
        AppendMenuW(gy, MF_STRING | (!off && cfg_.gyro.activate == GyroActivate::RightTouch ? MF_CHECKED : 0), ID_GYRO + 3, Tr(L"마우스: 오른쪽 패드 터치 중", L"Mouse: while the right pad is touched"));
        AppendMenuW(gy, MF_STRING | (!off && cfg_.gyro.activate == GyroActivate::Toggle ? MF_CHECKED : 0), ID_GYRO + 4, Tr(L"마우스: 토글(gyro_toggle 백버튼)", L"Mouse: toggle (back button set to gyro_toggle)"));
        AppendMenuW(gy, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(gy, MF_STRING, ID_GYRO_CAL, engine_.Calibrating() ? Tr(L"자이로 마우스 보정 중...", L"Calibrating gyro mouse...") : Tr(L"자이로 마우스 보정 (기기를 내려놓고 2초)", L"Calibrate gyro mouse (put the device down for 2 seconds)"));
        double b[2][3]; bool v[2]; engine_.GetBias(b, v); bool stock = true; for (auto& side : b) for (double x : side) if (x != 0) stock = false;
        AppendMenuW(gy, MF_STRING | (stock && !engine_.Calibrating() ? MF_CHECKED | MF_GRAYED : 0), ID_GYRO_STOCK, Tr(L"자이로 마우스 기본 상태로 복원 (보정 없음)", L"Restore gyro mouse to stock (no calibration)"));
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)gy, Tr(L"자이로 마우스", L"Gyro Mouse"));
        HMENU light = CreatePopupMenu();
        LightEffect saved; bool canReset = vendor_.Present() && (LoadLightBackup(false, saved) || LoadLightBackup(true, saved));
        AppendMenuW(light, MF_STRING | (cfg_.lights.windows ? MF_CHECKED : 0), ID_LIGHTS, Tr(L"Windows에서 색상 제어 (동적 조명)", L"Let Windows control the colour (Dynamic Lighting)"));
        AppendMenuW(light, MF_STRING | (canReset ? 0 : MF_GRAYED), ID_LIGHTS_RESET, Tr(L"기본 색상 복원", L"Restore default colour"));
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)light, Tr(L"조명", L"Lights"));
        if (GetFileAttributesW(L"C:\\Program Files (x86)\\AstraDepth3D\\AstraDepth3D.exe") != INVALID_FILE_ATTRIBUTES || ProcessRunning(L"AstraDepth3D.exe")) {
            HMENU dot = CreatePopupMenu(); int cur = EyeHint::FromString(cfg_.screen3d.dot);
            const wchar_t* dn[] = {Tr(L"항상 표시", L"Always show"), Tr(L"눈 위치가 맞지 않을 때만 표시", L"Only when your eyes are out of position"), Tr(L"숨기기", L"Never show")};
            for (int i = 0; i < 3; i++) AppendMenuW(dot, MF_STRING | (cur == i ? MF_CHECKED : 0), ID_DOT + i, dn[i]);
            AppendMenuW(menu, MF_POPUP, (UINT_PTR)dot, Tr(L"3D 표시 점", L"3D Indicator Dot"));
        }
        HMENU btn = CreatePopupMenu();
        AppendMenuW(btn, MF_STRING | (cfg_.deck.homeIsGuide ? 0 : MF_CHECKED), ID_SWAP, Tr(L"Steam에서 두 버튼 바꾸기 (Steam Deck 위치)", L"Swap the two buttons in Steam (as on a Steam Deck)"));
        AppendMenuW(btn, MF_SEPARATOR, 0, nullptr);
        if (MakerButtons::Installed()) {
            AppendMenuW(btn, MF_STRING | (cfg_.buttons.homeOpensZone ? MF_CHECKED : 0), ID_ZONE, Tr(L"abxylute 버튼: 3D Zone 열기", L"abxylute button opens 3D Zone"));
            AppendMenuW(btn, MF_STRING | (cfg_.buttons.setupOpensSidebar ? MF_CHECKED : 0), ID_SIDEBAR, Tr(L"설정 버튼: 사이드바 열기", L"Settings button opens the sidebar"));
        }
        AppendMenuW(btn, MF_STRING | (MakerButtons::GameBarButton() ? MF_CHECKED : 0), ID_GAMEBAR, Tr(L"abxylute 버튼: Xbox Game Bar 열기", L"abxylute button opens the Xbox Game Bar"));
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)btn, Tr(L"시스템 버튼", L"System Buttons"));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING | (cfg_.deck.enabled ? MF_CHECKED : 0), ID_DECK, Tr(L"Steam Deck 컨트롤러 에뮬레이션", L"Steam Deck controller emulation"));
        if (cfg_.deck.enabled) {
            std::wstring ds = usbip_.Attached() ? (deckClaimed_ ? Tr(L"   상태: Steam 점유 중 (변환 정지)", L"   Status: in use by Steam (translation paused)") : Tr(L"   상태: 연결됨, 변환 동작 중", L"   Status: connected, translation active")) : deckWaits_ ? Tr(L"   상태: Steam 실행을 기다리는 중", L"   Status: waiting for Steam to start") : Tr(L"   상태: 가상 장치 미연결 (usbip-win2 설치/attach 필요)", L"   Status: virtual controller not connected (usbip-win2 installed / attached?)");
            AppendMenuW(menu, MF_STRING | MF_DISABLED, ID_DECK_STATUS, ds.c_str());
            const wchar_t* hs = !hidhide_.Available() ? Tr(L"   HidHide 미설치 (Steam에서 패드 중복)", L"   HidHide not installed (Steam will see the pad twice)")
                              : !hidhide_.Cloaked() ? Tr(L"   HidHide: 실제 Xbox 패드 보임", L"   HidHide: real Xbox pad visible")
                              : hidhide_.InverseActive() ? Tr(L"   HidHide: 실제 Xbox 패드를 Steam에서만 숨김", L"   HidHide: real Xbox pad hidden from Steam only")
                              : Tr(L"   HidHide: 실제 Xbox 패드를 모든 앱에서 숨김", L"   HidHide: real Xbox pad hidden from every app");
            AppendMenuW(menu, MF_STRING | MF_DISABLED, ID_DECK_STATUS + 1, hs);
            AppendMenuW(menu, MF_STRING | (DesktopToSteam() ? MF_CHECKED : 0), ID_DESKTOP_STEAM, Tr(L"데스크톱에서도 Steam 데스크톱 레이아웃 사용", L"Use Steam's desktop layout on the whole desktop"));
            AppendMenuW(menu, MF_STRING | (cfg_.deck.steamOnly ? MF_CHECKED : 0), ID_STEAM_ONLY, Tr(L"Steam 실행 중에만 연결", L"Connect only while Steam is running"));
        }
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        HMENU set = CreatePopupMenu();
        AppendMenuW(set, MF_STRING, ID_OPEN_CFG, Tr(L"설정 파일 열기", L"Open settings file"));
        AppendMenuW(set, MF_STRING, ID_RELOAD, Tr(L"설정 다시 읽기", L"Reload settings"));
        AppendMenuW(set, MF_STRING, ID_OPEN_LOG, Tr(L"로그 열기", L"Open log"));
        AppendMenuW(set, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(set, MF_STRING, ID_RESTORE_FW, Tr(L"펌웨어 설정 원복 (패드를 공장 동작으로)", L"Restore firmware settings (pads back to factory behaviour)"));
        AppendMenuW(set, MF_STRING, ID_REPORT, Tr(L"문제 신고 (GitHub)", L"Report a problem (GitHub)"));
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)set, Tr(L"설정", L"Settings"));
        AppendMenuW(menu, MF_STRING | (autostartOn_ ? MF_CHECKED : 0), ID_AUTOSTART, Tr(L"로그온 시 자동 시작", L"Start at logon"));
        HMENU lang = CreatePopupMenu();   // bilingual label and native names: can be found from either language
        AppendMenuW(lang, MF_STRING | (cfg_.language != "en" && cfg_.language != "ko" ? MF_CHECKED : 0), ID_LANG + 0, Tr(L"자동 (Windows 언어)", L"Auto (Windows language)"));
        AppendMenuW(lang, MF_STRING | (cfg_.language == "en" ? MF_CHECKED : 0), ID_LANG + 1, L"English");
        AppendMenuW(lang, MF_STRING | (cfg_.language == "ko" ? MF_CHECKED : 0), ID_LANG + 2, L"한국어");
        AppendMenuW(menu, MF_POPUP, (UINT_PTR)lang, L"Language / 언어");
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, ID_EXIT, Tr(L"종료", L"Exit"));
        POINT pt; GetCursorPos(&pt); SetForegroundWindow(hwnd_);
        menuOpen_ = true;
        int id = TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd_, nullptr);
        menuOpen_ = false;
        PostMessageW(hwnd_, WM_NULL, 0, 0);
        DestroyMenu(menu);
        if (id != ID_OPEN_CFG && id != ID_OPEN_LOG && id != ID_REPORT) ReturnForeground();   // those open a window of their own
        if (id) OnCommand(id);
    }
    // The menu needs OnePad's (invisible, elevated) window in front. Give the foreground back afterwards, or it stays there until the user
    // clicks something, and an elevated window in front keeps Steam from controlling the desktop.
    void ReturnForeground() {
        HWND to = IsWindow(lastFront_) && IsWindowVisible(lastFront_) && !IsIconic(lastFront_) ? lastFront_ : GetShellWindow();
        if (to) SetForegroundWindow(to);
    }
    void TrackForeground() {   // last window in front that was neither ours nor part of the taskbar
        HWND fg = GetForegroundWindow(); DWORD pid = 0; if (fg) GetWindowThreadProcessId(fg, &pid);
        if (!pid || pid == GetCurrentProcessId()) return;
        wchar_t cls[64] = L""; GetClassNameW(fg, cls, 64);
        for (auto c : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd", L"NotifyIconOverflowWindow", L"TopLevelWindowForOverflowXamlIsland", L"XamlExplorerHostIslandWindow"}) if (!wcscmp(cls, c)) return;
        lastFront_ = fg;
    }
    void OnCommand(int id) {
        if (id == ID_EXIT) { PostQuitMessage(0); return; }
        if (id == ID_ENABLED) { cfg_.enabled = !cfg_.enabled; ApplyEnabled(); SaveConfig(cfgPath_, cfg_); if (cfg_.enabled) Apply(); else RestoreFirmware(); UpdateTip(); return; }
        if (id == ID_DECK) { cfg_.deck.enabled = !cfg_.deck.enabled; SaveConfig(cfgPath_, cfg_); if (cfg_.deck.enabled) StartDeck(); else StopDeck(); UpdateTip(); return; }
        if (id == ID_STEAM_ONLY) {
            cfg_.deck.steamOnly = !cfg_.deck.steamOnly; SaveConfig(cfgPath_, cfg_); LOGI("deck: connect only while Steam runs = %d", cfg_.deck.steamOnly ? 1 : 0);
            if (cfg_.deck.steamOnly && !ProcessRunning(L"steam.exe")) WaitForSteam(); else AttachDeck();
            UpdateTip(); return;
        }
        if (id == ID_LIGHTS) {
            cfg_.lights.windows = !cfg_.lights.windows; SaveConfig(cfgPath_, cfg_); lightsLost_ = 0; lightsTries_ = 0; lightsAsked_ = cfg_.lights.windows;
            if (cfg_.lights.windows) FollowLights(); else StopLights();
            return;
        }
        if (id == ID_LIGHTS_RESET) {
            StopLights();
            bool ok = ResetLights(); LightEffect e; std::wstring dev = LightsKnownToWindows();   // Windows gets the colour too, and reads it when the device comes back
            if (!dev.empty() && (LoadLightBackup(false, e) || LoadLightBackup(true, e))) LOGI("lights: default colour in the Windows settings: %s", SetWindowsLightColor(dev, e.color) ? "set" : "could not be set");
            lightsLost_ = 0; lightsTries_ = 0; FollowLights();
            Notify(ok ? Tr(L"조명이 기본 색상으로 돌아왔습니다.", L"The stick lights have their default colour again.")
                      : Tr(L"기본 색상을 복원하지 못했습니다. 컨트롤러가 연결되어 있는지 확인하고 다시 시도하세요.", L"The default colour could not be restored. Check that both controller halves are attached and try again."));
            return;
        }
        if (id >= ID_STEAM_HAPTICS && id < ID_STEAM_HAPTICS + 3) { cfg_.deck.steamHaptics = SteamHapticsName(id - ID_STEAM_HAPTICS); SaveConfig(cfgPath_, cfg_); haptics_.SetMode(cfg_.deck.steamHaptics); return; }
        if (id == ID_ZONE || id == ID_SIDEBAR) {
            bool& o = id == ID_ZONE ? cfg_.buttons.homeOpensZone : cfg_.buttons.setupOpensSidebar; o = !o; SaveConfig(cfgPath_, cfg_);
            makerButtons_.SetOptions(cfg_.buttons.homeOpensZone, cfg_.buttons.setupOpensSidebar); return;
        }
        if (id == ID_SWAP) {
            cfg_.deck.homeIsGuide = !cfg_.deck.homeIsGuide; SaveConfig(cfgPath_, cfg_); deck_.SetHomeIsGuide(cfg_.deck.homeIsGuide);
            LOGI("system buttons in Steam: abxylute = %s, settings = %s", cfg_.deck.homeIsGuide ? "Steam" : "...", cfg_.deck.homeIsGuide ? "..." : "Steam"); return;
        }
        if (id == ID_GAMEBAR) { bool on = !MakerButtons::GameBarButton(); LOGI("Game Bar at the guide button: %s%s", on ? "on" : "off", MakerButtons::SetGameBarButton(on) ? "" : " (failed)"); return; }
        if (id >= ID_DOT && id < ID_DOT + 3) {
            static const char* n[] = {"always", "problems", "never"}; cfg_.screen3d.dot = n[id - ID_DOT]; SaveConfig(cfgPath_, cfg_); eyeHint_.SetMode((EyeHint::Mode)(id - ID_DOT)); return;
        }
        if (id == ID_REPORT) {   // through explorer.exe: it hands the page to the user's own browser, which must not run with OnePad's administrator rights
            ShellExecuteW(nullptr, L"open", L"explorer.exe", L"\"https://github.com/nautymac/OnePad/issues/new\"", nullptr, SW_SHOW); return;
        }
        if (id == ID_AUTOSTART) {
            cfg_.autostart = !autostartOn_; SaveConfig(cfgPath_, cfg_);
            autostartOn_ = cfg_.autostart ? Autostart::Install() : (Autostart::Uninstall(), false);
            return;
        }
        if (id >= ID_LANG && id <= ID_LANG + 2) {
            cfg_.language = id == ID_LANG + 1 ? "en" : id == ID_LANG + 2 ? "ko" : "auto";
            SetUiLang(cfg_.language); SaveConfig(cfgPath_, cfg_); UpdateTip();   // saving also switches the comments in onepad.ini
            return;
        }
        if (id >= ID_PAD_R && id < ID_PAD_R + 8) cfg_.right.mode = (PadMode)(id - ID_PAD_R);
        else if (id >= ID_PAD_R + 10 && id < ID_PAD_R + 18) cfg_.right.shiftMode = (PadMode)(id - ID_PAD_R - 10);
        else if (id >= ID_PAD_L && id < ID_PAD_L + 8) cfg_.left.mode = (PadMode)(id - ID_PAD_L);
        else if (id >= ID_PAD_L + 10 && id < ID_PAD_L + 18) cfg_.left.shiftMode = (PadMode)(id - ID_PAD_L - 10);
        else if ((id >= ID_PAD_R + 20 && id < ID_PAD_R + 27) || (id >= ID_PAD_L + 20 && id < ID_PAD_L + 27)) {
            static const double sens[] = {0.4, 0.5, 0.65, 0.8, 1.0, 1.2, 1.6};
            static const int steps[] = {80, 64, 50, 40, 32, 25, 20};
            bool r = id < ID_PAD_L; PadConfig& pc = r ? cfg_.right : cfg_.left; int i = id - (r ? ID_PAD_R : ID_PAD_L) - 20;
            if (pc.mode == PadMode::Scroll) pc.scrollStep = steps[i]; else pc.sensitivity = sens[i];
        }

        else if (id == ID_PAD_R + 30 || id == ID_PAD_L + 30) { PadConfig& pc = id == ID_PAD_R + 30 ? cfg_.right : cfg_.left; pc.hold = pc.hold == TapAction::None ? TapAction::Right : TapAction::None; }
        else if (id == ID_DESKTOP_STEAM) cfg_.deck.padsToSteam = cfg_.deck.buttonsToSteam = DesktopToSteam() ? "games_only" : "always";
        else if (id == ID_HAPTIC_R) cfg_.right.haptics = !cfg_.right.haptics;
        else if (id == ID_HAPTIC_L) cfg_.left.haptics = !cfg_.left.haptics;
        else if (id == ID_GYRO + 0) cfg_.gyro.mode = GyroMode::Off;
        else if (id >= ID_GYRO + 1 && id <= ID_GYRO + 4) { cfg_.gyro.mode = GyroMode::Mouse; cfg_.gyro.activate = id == ID_GYRO + 1 ? GyroActivate::Always : id == ID_GYRO + 2 ? GyroActivate::Grip : id == ID_GYRO + 3 ? GyroActivate::RightTouch : GyroActivate::Toggle; }
        else if (id == ID_GYRO_STOCK) {
            calibrationAsked_ = false; engine_.ClearCalibration();
            Notify(Tr(L"자이로 마우스가 기본 상태입니다. 포인터가 저절로 움직이면 다시 보정하세요.", L"The gyro mouse is back to stock. If the pointer drifts, calibrate it again.")); return;
        }
        else if (id == ID_GYRO_CAL) { calibrationAsked_ = true; engine_.RequestCalibration(); return; }
        else if (id == ID_OPEN_CFG) { ShellExecuteW(nullptr, L"open", L"notepad.exe", cfgPath_.c_str(), nullptr, SW_SHOW); return; }
        else if (id == ID_OPEN_LOG) { ShellExecuteW(nullptr, L"open", L"notepad.exe", (dataDir_ + L"onepad.log").c_str(), nullptr, SW_SHOW); return; }
        else if (id == ID_RELOAD) { Config c; LoadConfig(cfgPath_, c); c.gyro.bias[0][0] = c.gyro.bias[0][0]; cfg_ = c; SetUiLang(cfg_.language); Log::I().SetDebug(cfg_.debug); haptics_.SetMode(cfg_.deck.steamHaptics); eyeHint_.SetMode(EyeHint::FromString(cfg_.screen3d.dot)); makerButtons_.SetOptions(cfg_.buttons.homeOpensZone, cfg_.buttons.setupOpensSidebar); }
        else if (id == ID_RESTORE_FW) { RestoreFirmware(); return; }
        else return;
        SaveConfig(cfgPath_, cfg_);
        engine_.SetConfig(cfg_);
        ApplyEnabled();
        deck_.Configure(cfg_.deck); deck_.SetPadFlip(cfg_.left.flipX, cfg_.left.flipY, cfg_.right.flipX, cfg_.right.flipY);
        Apply();
        UpdateTip();
    }

    // Routing: while Steam holds the Deck persona, pads/grips/gyro go to Steam only when a Steam game is in the
    // foreground (games_only); on the desktop OnePad's own trackpad engine keeps working (tap, drag, scroll, gyro).
    // "always" hands the desktop to Steam too: its desktop layout then works everywhere, not just in Steam's own windows.
    bool DesktopToSteam() const { return cfg_.deck.padsToSteam == "always" || cfg_.deck.buttonsToSteam == "always"; }
    // ... as long as Steam is there to do it: a Steam that crashed or was killed never releases the controller.
    bool SteamServesDesktop() {
        if (!DesktopToSteam() || !deckClaimed_) return false;
        uint64_t now = GetTickCount64();
        if (now >= steamCheckTick_) { steamCheckTick_ = now + 2000; steamRunning_ = ProcessRunning(L"steam.exe"); }
        return steamRunning_;
    }
    // Steam sets HKCU\Software\Valve\Steam\RunningAppID while a game (including a non-Steam shortcut) is running.
    static bool SteamGameRunning() {
        HKEY k; DWORD v = 0, n = sizeof v, type = 0; bool running = false;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExW(k, L"RunningAppID", nullptr, &type, (BYTE*)&v, &n) == ERROR_SUCCESS && type == REG_DWORD) running = v != 0;
            RegCloseKey(k);
        }
        return running;
    }
    // Steam processes that open controllers: steam.exe and steamwebhelper.exe (under bin\cef\<variant>\). Used for HidHide inverse mode.
    static std::vector<std::wstring> SteamExes() {
        std::vector<std::wstring> v; wchar_t buf[MAX_PATH]; DWORD n = sizeof buf; HKEY k;
        std::wstring dir;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &k) == ERROR_SUCCESS) {
            if (RegQueryValueExW(k, L"SteamPath", nullptr, nullptr, (BYTE*)buf, &n) == ERROR_SUCCESS) dir = buf;
            RegCloseKey(k);
        }
        if (dir.empty()) dir = L"C:\\Program Files (x86)\\Steam";
        for (auto& c : dir) if (c == L'/') c = L'\\';
        v.push_back(dir + L"\\steam.exe");
        WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\bin\\cef\\*").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != L'.') {
                    std::wstring p = dir + L"\\bin\\cef\\" + fd.cFileName + L"\\steamwebhelper.exe";
                    if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) v.push_back(p);
                }
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
        return v;
    }
    static std::wstring ForegroundExePath() {
        HWND fg = GetForegroundWindow(); if (!fg) return L"";
        DWORD pid = 0; GetWindowThreadProcessId(fg, &pid); if (!pid) return L"";
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return L"";
        wchar_t path[MAX_PATH]; DWORD n = MAX_PATH; bool ok = QueryFullProcessImageNameW(h, 0, path, &n) != 0; CloseHandle(h);
        return ok ? std::wstring(path) : L"";
    }
    static bool ForegroundIsSteamClient() {   // steam.exe / steamwebhelper.exe window in front (Big Picture, library): buttons still go to Steam
        std::wstring p = ForegroundExePath(); if (p.empty()) return false;
        size_t s = p.find_last_of(L'\\'); std::wstring base = s == std::wstring::npos ? p : p.substr(s + 1);
        return _wcsicmp(base.c_str(), L"steam.exe") == 0 || _wcsicmp(base.c_str(), L"steamwebhelper.exe") == 0;
    }
    // Steam Big Picture in front: a Steam client window covering the whole monitor. Judged by geometry because its title is localized;
    // a maximized library window is not Big Picture.
    static bool ForegroundIsBigPicture() {
        HWND fg = GetForegroundWindow(); if (!fg || IsZoomed(fg) || !ForegroundIsSteamClient()) return false;
        MONITORINFO mi{}; mi.cbSize = sizeof mi; RECT r;
        if (!GetWindowRect(fg, &r) || !GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi)) return false;
        return r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top && r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom;
    }
    // Inverse mode hides the real pad from Steam only. While a Steam game runs, Big Picture is in front or Steam's desktop layout is active
    // everywhere, nobody else may read it either, or every press arrives twice: once from Steam and once from the pad. Held for a few
    // seconds so that Big Picture -> game -> Big Picture is one stretch: each switch re-plugs the pad.
    bool SteamOwnsInput() {
        uint64_t now = GetTickCount64();
        if (SteamGameRunning() || ForegroundIsBigPicture() || SteamServesDesktop()) steamOwnsUntil_ = now + 5000;
        return now < steamOwnsUntil_;
    }
    // "Direct" apps ([hidhide] direct_apps): whitelisted in HidHide so they read the real Xbox pad themselves (lowest
    // latency, no Steam/OnePad hop). While one is in front nothing is sent to Steam and OnePad's own pad engine stays on.
    bool ForegroundIsDirectApp() {
        if (cfg_.hidhide.directApps.empty()) return false;
        std::wstring p = ForegroundExePath(); if (p.empty()) return false;
        for (auto& a : cfg_.hidhide.directApps) {
            std::wstring w = Widen(a);
            if (_wcsicmp(p.c_str(), w.c_str()) == 0) return true;
            size_t s = p.find_last_of(L'\\'), t = w.find_last_of(L'\\');   // also accept a bare exe name
            if (t == std::wstring::npos && s != std::wstring::npos && _wcsicmp(p.c_str() + s + 1, w.c_str()) == 0) return true;
        }
        return false;
    }
    // Steam runs without administrator rights, so Windows drops the mouse/keyboard input it generates while an elevated window (Task
    // Manager, an installer, OnePad's own menu) is in front. OnePad is elevated and can still serve those. With UAC off nothing is "Full".
    bool ForegroundIsElevated() {
        HWND fg = GetForegroundWindow(); DWORD pid = 0; if (fg) GetWindowThreadProcessId(fg, &pid); if (!pid) return false;
        if (pid == GetCurrentProcessId()) return menuOpen_;   // our window without the menu is just the desktop
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), t = nullptr; if (!h) return false;
        TOKEN_ELEVATION_TYPE type = TokenElevationTypeDefault; DWORD n;
        if (OpenProcessToken(h, TOKEN_QUERY, &t)) { GetTokenInformation(t, TokenElevationType, &type, sizeof type, &n); CloseHandle(t); }
        CloseHandle(h); return type == TokenElevationTypeFull;
    }
    static bool ForegroundIsSteamGame() {
        HWND fg = GetForegroundWindow(); if (!fg) return false;
        DWORD pid = 0; GetWindowThreadProcessId(fg, &pid); if (!pid || pid == GetCurrentProcessId()) return false;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if (snap == INVALID_HANDLE_VALUE) return false;
        MODULEENTRY32W me{}; me.dwSize = sizeof me; bool game = false;
        if (Module32FirstW(snap, &me)) do { if (_wcsnicmp(me.szModule, L"GameOverlayRenderer", 19) == 0) { game = true; break; } } while (Module32NextW(snap, &me));
        CloseHandle(snap);
        return game;
    }
    std::string FrontText() {   // for the log: what the routing was decided on
        std::wstring p = ForegroundExePath(); size_t s = p.find_last_of(L'\\');
        return "in front: " + (p.empty() ? std::string("nothing") : Narrow(s == std::wstring::npos ? p : p.substr(s + 1))) + (ForegroundIsElevated() ? ", elevated" : "")
             + (deckClaimed_ ? "" : ", controller not claimed by Steam") + (DesktopToSteam() ? ", Steam desktop layout on" : "");
    }
    void ApplyEnabled() {
        bool direct = ForegroundIsDirectApp();
        if (direct != directApp_) { directApp_ = direct; LOGI("routing: direct app %s (real pad read by the app itself, nothing to Steam)", direct ? "in front" : "left"); }
        bool steamFront = !direct && deckClaimed_ && (ForegroundIsSteamGame() || ForegroundIsSteamClient());
        bool everywhere = !direct && !steamFront && SteamServesDesktop() && !ForegroundIsElevated();
        bool toSteam = cfg_.deck.padsToSteam != "never" && (steamFront || (everywhere && cfg_.deck.padsToSteam == "always"));
        if (toSteam != padsToSteam_) { padsToSteam_ = toSteam; LOGI("routing: pads/grips/gyro -> %s (%s)", toSteam ? "Steam" : "OnePad engine", FrontText().c_str()); }
        deck_.SetPassPads(toSteam);
        engine_.SetEnabled(cfg_.enabled && !toSteam);
        bool btn = steamFront || everywhere;
        if (btn != buttonsToSteam_) { buttonsToSteam_ = btn; LOGI("routing: buttons/sticks/triggers -> %s", btn ? "Steam" : "idle (desktop: real XInput pad serves apps)"); }
        deck_.SetPassButtons(btn);
        deck_.SetPassGrips(btn);                       // L4/R4 to Steam in games (Steam config decides), OnePad mouse clicks elsewhere
        engine_.SetGripsEnabled(cfg_.enabled && !btn);
    }

    // Hide the real Xbox pad (HidHide) according to [hidhide] mode. auto = only while Steam runs and the Deck persona is attached.
    static const wchar_t* XboxNodePrefix() { return L"USB\\VID_2993&PID_0012&MI_00"; }
    bool WantHide(const std::string& mode) {
        bool want;
        if (mode == "always" || mode == "inverse") want = true;   // inverse: like always, but hidden only from Steam (HidHide inverse list)
        else if (mode == "never") want = false;
        else {
            // auto: hide while Steam runs, and for a grace period after Steam was last seen (or since our own start).
            // Steam adopts the real pad within ~1 s of starting and then keeps it even after the cloak comes back,
            // so the cloak must already be ON when Steam (re)starts: Steam restarts/updates and the logon race stay covered.
            uint64_t now = GetTickCount64();
            if (ProcessRunning(L"steam.exe")) steamSeenTick_ = now;
            if (!steamSeenTick_) steamSeenTick_ = now;
            bool steamish = (now - steamSeenTick_) < (uint64_t)cfg_.hidhide.graceSec * 1000ULL;
            want = deckRunning_ && usbip_.Attached() && steamish;
        }
        if (!vendor_.Present() && mode != "always" && mode != "inverse") want = false;   // auto/never: controller absent -> nothing to hide; always: keep the cloak so a re-plug cannot race Steam
        return want;
    }
    void UpdateCloak(bool force) {
        // 1. Real Xbox (XUSB) node: disabled while Steam runs so Steam/WGI/games see only the Deck persona.
        bool wantX = WantHide(cfg_.xbox.mode);
        if (!xboxHideFailed_ && (force || wantX != xboxHidden_)) {
            if (SetDevNodeEnabled(XboxNodePrefix(), !wantX)) { xboxHidden_ = wantX; LOGI("xbox node %s", wantX ? "DISABLED (Steam sees only the Deck persona)" : "enabled"); }
            else if (wantX) { xboxHideFailed_ = true; LOGW("xbox node cannot be disabled on this system (xusb reports NOT_DISABLEABLE); relying on Steam Xbox-support=off + HidHide"); }
        }
        // 2. HidHide cloak: hides the real pad from games (not from Steam itself, which uses another path)
        if (!hidhide_.Available()) return;
        // inverse mode: hidden from Steam only - except while Steam owns the input (a game with RunningAppID != 0, also set for
        // non-Steam shortcuts, or Big Picture), when nothing may see the real pad next to Steam's own output (double input).
        if (cfg_.hidhide.mode == "inverse") {
            bool wantInv = !SteamOwnsInput();
            if (wantInv != hidhide_.InverseActive()) { hidhide_.SetSteamApps(SteamExes()); hidhide_.SwitchInverse(wantInv); }   // a Steam update may have moved its helper
        }
        bool want = WantHide(cfg_.hidhide.mode);
        // Startup with Steam running: never drop a cloak a previous instance left on just because the Deck is not attached yet
        // (Steam would adopt the real pad within a second and keep it until restarted).
        if (force && !want && ProcessRunning(L"steam.exe")) return;
        if (force || want != hidhide_.Cloaked()) hidhide_.SetCloak(want);
        hidhide_.Tick();
    }

    void OnVendorState(const VendorState& s) {
        battery_ = (uint32_t)(s.lBatteryLevel | s.lBatteryStatus << 8 | s.rBatteryLevel << 16 | s.rBatteryStatus << 24);
        engine_.OnState(s);
        if (int c = makerButtons_.Changes(s.buttons1)) PostMessageW(hwnd_, WM_MAKERBUTTON, c, 0);
        if (deckRunning_) {
            deck_.Update(s, (s.buttons3 & cfg_.gripLeft.bit) != 0, (s.buttons3 & cfg_.gripRight.bit) != 0);
            usbip_.Kick();   // push the new state to Steam immediately instead of at the next pacer tick
        }
    }

    // ---- Steam Deck persona over USB/IP ----
    bool RunUsbip(const std::string& args, DWORD timeoutMs = 15000, std::string* out = nullptr) {
        std::wstring cmd = L"\"" + Widen(cfg_.deck.usbipExe) + L"\" " + Widen(args);
        if (GetFileAttributesW(Widen(cfg_.deck.usbipExe).c_str()) == INVALID_FILE_ATTRIBUTES) { LOGW("usbip.exe not found: %s (usbip-win2 not installed?)", cfg_.deck.usbipExe.c_str()); return false; }
        STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE; PROCESS_INFORMATION pi{};
        std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(0);
        HANDLE rd = nullptr, wr = nullptr; SECURITY_ATTRIBUTES sa{}; sa.nLength = sizeof sa; sa.bInheritHandle = TRUE;
        if (out && CreatePipe(&rd, &wr, &sa, 0)) { SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0); si.dwFlags |= STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = wr; }
        bool started = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, wr != nullptr, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi) != 0;
        if (wr) CloseHandle(wr);
        if (!started) { LOGE("usbip.exe launch failed %lu", GetLastError()); if (rd) CloseHandle(rd); return false; }
        DWORD w = WaitForSingleObject(pi.hProcess, timeoutMs); DWORD code = 1; if (w == WAIT_OBJECT_0) GetExitCodeProcess(pi.hProcess, &code); else { TerminateProcess(pi.hProcess, 1); LOGW("usbip.exe timed out"); }
        if (rd) { char b[256]; DWORD n; while (ReadFile(rd, b, sizeof b, &n, nullptr) && n) out->append(b, n); CloseHandle(rd); }   // a line or two: fits the pipe
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        LOGI("usbip.exe %s -> exit %lu", args.c_str(), code);
        return code == 0;
    }
    void StartDeck() {
        if (deckRunning_) return;
        deck_.Configure(cfg_.deck); deck_.SetPadFlip(cfg_.left.flipX, cfg_.left.flipY, cfg_.right.flipX, cfg_.right.flipY);
        deck_.onRumble = [this](uint16_t l, uint16_t r) { haptics_.Rumble(l, r); };
        deck_.onHaptic = [this](const HapticTick& t) { haptics_.Tick(t); };
        haptics_.onPulse = [this](bool right) { vendor_.Pulse(right ? SapRight : SapLeft); };
        haptics_.SetMode(cfg_.deck.steamHaptics);
        deck_.onClaimChanged = [this](bool c) { PostMessageW(hwnd_, WM_DECK, c ? 1 : 0, 0); };
        // Clean up what a previous instance may have left in the vhci: cancel re-attach attempts, plug out stale ports.
        if (cfg_.deck.autoAttach) { RunUsbip(cfg_.deck.stopAttemptsArgs, 8000); RunUsbip(cfg_.deck.detachArgs, 8000); }
        if (!usbip_.Start(cfg_.deck.port, cfg_.deck.busid, deck_.Model())) { LOGE("deck: usbip server start failed"); return; }
        deckRunning_ = true;
        AttachDeck();
    }
    // Plug the virtual Steam Deck in only while the 3D One is present.
    // True once Windows has actually enumerated the virtual Deck (the vhci can report "attached" without it).
    bool DeckEnumerated() { return !FindInstanceIds(L"USB", L"USB\\VID_28DE&PID_1205").empty(); }
    bool WaitDeckEnumerated(int ms) { for (int t = 0; t < ms; t += 250) { if (DeckEnumerated()) return true; Sleep(250); } return DeckEnumerated(); }
    void AttachDeck() {
        if (!deckRunning_ || !cfg_.deck.autoAttach || !vendor_.Present()) return;
        detachDueTick_ = 0;                     // the controller is back: cancel a pending unplug
        if (!deckAttached_ && cfg_.deck.steamOnly && !ProcessRunning(L"steam.exe")) { deckWaits_ = true; return; }   // FollowSteam() plugs it in later
        deckWaits_ = false;
        if (deckAttached_) return;
        Sleep(200);
        deckAttached_ = RunUsbip(cfg_.deck.attachArgs);
        if (!deckAttached_) { LOGW("deck: attach failed; attach manually: usbip.exe %s", cfg_.deck.attachArgs.c_str()); return; }
        if (WaitDeckEnumerated(6000)) { LOGI("deck: virtual controller enumerated"); return; }
        // The usbip host controller sometimes keeps a stale port after detach/re-attach cycles: cycle it and plug in again.
        LOGW("deck: attached but not enumerated; restarting the usbip host controller");
        RunUsbip(cfg_.deck.detachArgs, 8000);
        for (auto& id : FindInstanceIds(L"ROOT", L"ROOT\\USB\\")) RestartDevNode(id);
        Sleep(4000);
        deckAttached_ = RunUsbip(cfg_.deck.attachArgs);
        if (deckAttached_ && WaitDeckEnumerated(8000)) LOGI("deck: virtual controller enumerated after host controller restart");
        else LOGE("deck: virtual controller still not enumerated (usbip-win2 problem?)");
    }
    // [deck] steam_only: the virtual Deck comes when Steam starts and goes detach_delay_s after it closed (a Steam restart does not unplug it).
    void FollowSteam() {
        if (!cfg_.deck.steamOnly && !deckWaits_) return;
        bool steam = ProcessRunning(L"steam.exe"); uint64_t now = GetTickCount64(); if (steam) steamUpTick_ = now;
        if (deckWaits_) { if (steam || !cfg_.deck.steamOnly) AttachDeck(); }
        else if (!steam && deckAttached_ && now - steamUpTick_ >= (uint64_t)std::max(0, cfg_.deck.detachDelaySec) * 1000) { LOGI("deck: Steam closed, unplugging the virtual controller"); WaitForSteam(); }
    }
    void WaitForSteam() { DetachDeck(); deckWaits_ = true; }
    void DetachDeck() {
        detachDueTick_ = 0;
        if (!deckRunning_ || !cfg_.deck.autoAttach || !deckAttached_) return;
        RunUsbip(cfg_.deck.detachArgs, 8000);          // proper plug-out first ...
        RunUsbip(cfg_.deck.stopAttemptsArgs, 8000);    // ... then make sure the vhci will not retry against us
        deckAttached_ = false; deckClaimed_ = false; deck_.ResetClaim(); ApplyEnabled();
    }
    void StopDeck() {
        if (!deckRunning_) return;
        DetachDeck();          // plug out while the server is still answering, never the other way round
        usbip_.Stop();
        deckRunning_ = false; deckClaimed_ = false; deckWaits_ = false; deck_.ResetClaim(); ApplyEnabled();
    }

    // ---- controller lights as a Windows lighting device, also over USB/IP, on a port of its own ----
    std::string LightsAt() { return "--tcp-port " + std::to_string(cfg_.lights.port) + " attach -r 127.0.0.1 -b 1-2 "; }
    // Every two seconds: plug it in while wanted. "detach --all" for the Deck takes it along, and the driver may bring it back by itself, so wait a moment.
    void FollowLights() {
        uint64_t now = GetTickCount64();
        if (usbipLights_.Attached()) { lightsLost_ = now; if (!lightsNamed_) LightsArrived(); return; }
        lamps_.Released(); lightsNamed_ = false;
        if (!cfg_.lights.windows || !vendor_.Present() || now < lightsLost_ + 10000) return;
        if (!lightsRunning_) {
            if (lightsTries_ >= 5) return;   // until the controller comes back or the user asks
            if (!ReadLights()) {
                lightsLost_ = now + 20000; lightsTries_++;
                if (lightsAsked_) { lightsAsked_ = false; Notify(Tr(L"컨트롤러 조명이 응답하지 않습니다. 양쪽 컨트롤러가 연결되어 있는지 확인하세요.", L"The stick lights do not answer. Check that the controller halves are attached.")); }
                return;
            }
            lamps_.onColor = [this](const Rgb* c) { SetLights(c); };
            if (!usbipLights_.Start(cfg_.lights.port, "1-2", lamps_.Model())) { lightsLost_ = now + 50000; return; }
            lamps_.Start(); lightsRunning_ = true; lightsAsked_ = false;
        }
        lightsLost_ = now + 50000;   // next try in a minute, should this one fail
        lamps_.Hold(true);           // until LightsArrived(): no flash of the accent colour
        RunUsbip(LightsAt() + "--stop", 8000);
        std::string port; bool ok = RunUsbip(LightsAt() + "--terse", 15000, &port); lightsPort_ = ok ? atoi(port.c_str()) : 0;
        LOGI("lights: Windows lighting device %s (hub port %d)", ok ? "plugged in" : "could not be plugged in", lightsPort_);
    }
    // What the lights show now, and what their own setting is. False = nothing readable, or nothing saved: then they are left alone.
    bool ReadLights() {
        for (int t = 0; t < 3; t++) {   // firmware reads fail now and then
            hasLight_[0] = vendor_.GetLight(SapLeft, ownLight_[0]); hasLight_[1] = vendor_.GetLight(SapRight, ownLight_[1]);
            if (hasLight_[0] && hasLight_[1]) break;
            Sleep(40);
        }
        bool strayed = false;
        for (int i = 0; i < 2; i++) if (hasLight_[i]) {
            LightEffect saved; if (!KeepLightBackup(i == 1, ownLight_[i])) { LOGE("lights: the original settings cannot be saved, so the lights are left alone"); return false; }
            shownLight_[i] = ownLight_[i];
            // After a crash the light may still show a colour from Windows: the original one is in the backup. Only the brightness can be set elsewhere.
            if (LoadLightBackup(i == 1, saved)) { saved.brightness = ownLight_[i].brightness; ownLight_[i] = saved; }
            strayed = strayed || !(ownLight_[i] == shownLight_[i]);
        }
        lightsStale_ = false; if (strayed) SetLights(nullptr);
        return hasLight_[0] || hasLight_[1];
    }
    // Windows has the device: name it, and the first time make the controller's own colour the one Windows starts with (it would take its accent colour).
    // Windows reads its settings when a device arrives, so it is plugged in once more for that.
    void LightsArrived() {
        std::wstring id = SetFriendlyName(L"HID", LampArray::HidId(), LampArray::UsbId(), LampArray::Name()); if (id.empty()) return;
        lightsNamed_ = true;
        if (_wcsicmp(LightsKnownToWindows().c_str(), id.c_str()) != 0) {
            Sleep(500);   // let Windows write its own first settings
            bool ok = SetWindowsLightColor(id, ownLight_[hasLight_[0] ? 0 : 1].color); SetLightsKnownToWindows(id);
            LOGI("lights: new to Windows, starting with the controller's own colour: %s", ok ? "set" : "could not be set");
            if (ok) { UnplugLights(); lightsLost_ = 0; return; }   // comes back with the next look
        }
        lamps_.Hold(false);
    }
    void UnplugLights() {
        if (usbipLights_.Attached() && lightsPort_ > 0) RunUsbip("detach -p " + std::to_string(lightsPort_), 8000);
        RunUsbip(LightsAt() + "--stop", 8000); lightsPort_ = 0; lightsNamed_ = false;
        for (int t = 0; t < 40 && usbipLights_.Attached(); t++) Sleep(50);   // the driver closes the connection a moment later
    }
    void StopLights() {
        if (!lightsRunning_) return;
        UnplugLights();
        usbipLights_.Stop(); lamps_.Stop(); lightsRunning_ = false; effect_ = 0;
        SetLights(nullptr);
    }
    bool ResetLights() {   // colour and effect as in the backup, checked by reading it back. The brightness is the user's own choice in the maker's app
        bool ok = true;
        for (int i = 0; i < 2; i++) {
            LightEffect saved, now; uint8_t side = i ? SapRight : SapLeft; if (!LoadLightBackup(i == 1, saved)) continue;
            if (vendor_.GetLight(side, now)) saved.brightness = now.brightness;
            bool done = false;
            for (int t = 0; t < 3 && !done; t++) { vendor_.SetLight(side, saved); Sleep(60); done = vendor_.GetLight(side, now) && now == saved; }
            ok = ok && done;
        }
        return ok;
    }
    void SetLights(const Rgb* c) {   // null = as they were
        std::lock_guard<std::mutex> g(lightsMutex_); windowsColor_ = c != nullptr; if (c) lightColor_ = *c; WriteLights();
    }
    void WriteLights() {   // to both halves (one may be detached); the brightness stays the user's
        bool all = lightsStale_.exchange(false);   // the controller was away: it may show something else by now
        for (int i = 0; i < 2; i++) if (hasLight_[i]) {
            LightEffect e = ownLight_[i];
            if (effect_) { e.effect = effect_; e.speed = 5; e.color = windowsLight_.color; e.brightness = (int8_t)std::max(1, e.brightness * std::clamp(windowsLight_.brightness, 0, 100) / 100); }
            else if (windowsColor_) e.color = lightColor_;
            if ((all || !(e == shownLight_[i])) && vendor_.SetLight(i ? SapRight : SapLeft, e) >= 0) shownLight_[i] = e;   // no needless writes
        }
    }
    // An animated effect chosen in Windows: let the controller run its own version of it. One write each time the choice
    // changes, which starts the animation again. The speed is fixed: 1 to 10 look the same on a 3D One, 0 was not tried.
    void FollowEffect() {
        if (!lightsRunning_) return;
        WindowsLight w; uint8_t want = lightsNamed_ && usbipLights_.Attached() && lamps_.Controlled() && ReadWindowsLight(LightsKnownToWindows(), w) ? ControllerEffect(w.effect) : 0;
        std::lock_guard<std::mutex> g(lightsMutex_);
        bool same = want == effect_ && (!want || (w.brightness == windowsLight_.brightness && w.color == windowsLight_.color));
        if (same) return;
        if (!want && effect_ && lamps_.Controlled()) { windowsColor_ = true; lightColor_ = w.color; }   // back to a steady colour: this one, until Windows sends it
        effect_ = want; windowsLight_ = w; LOGI("lights: effect %d of Windows -> %d of the controller", w.effect, want);
        WriteLights();
    }

    // ---- firmware / device node management (main thread) ----
    void Backup() {
        if (backup_.valid) return;
        IniData d = ReadIni(backupPath_);
        if (!d.empty()) {
            backup_.valid = true;
            backup_.tpMode[0] = (uint8_t)IniGetI(d, "firmware", "tpmode_left", 1); backup_.tpMode[1] = (uint8_t)IniGetI(d, "firmware", "tpmode_right", 1);
            backup_.tpOn[0] = IniGetI(d, "firmware", "tpstatus_left", 2) == 2; backup_.tpOn[1] = IniGetI(d, "firmware", "tpstatus_right", 2) == 2;
            backup_.keymap[0][0] = (uint8_t)IniGetI(d, "firmware", "keymap_left_m1", 28); backup_.keymap[0][1] = (uint8_t)IniGetI(d, "firmware", "keymap_left_m2", 32);
            backup_.keymap[1][0] = (uint8_t)IniGetI(d, "firmware", "keymap_right_m1", 28); backup_.keymap[1][1] = (uint8_t)IniGetI(d, "firmware", "keymap_right_m2", 32);
            LOGI("firmware backup loaded from file");
            return;
        }
        if (!vendor_.Present()) return;
        FirmwareBackup b; bool ok = true;
        for (int i = 0; i < 2; i++) {
            uint8_t side = i ? SapRight : SapLeft, v = 0;
            if (vendor_.GetTouchpadMode(side, v) < 0) ok = false; else b.tpMode[i] = v;
            if (vendor_.GetTouchpadStatus(side, v) < 0) ok = false; else b.tpOn[i] = v == 2;
            if (vendor_.GetKeyMap(side, KeyM1, v) < 0) ok = false; else b.keymap[i][0] = v;
            if (vendor_.GetKeyMap(side, KeyM2, v) < 0) ok = false; else b.keymap[i][1] = v;
        }
        if (!ok) { LOGW("firmware backup: some reads failed, not saved"); return; }
        b.valid = true; backup_ = b;
        FILE* f = _wfopen(backupPath_.c_str(), L"wb");
        if (f) {
            fprintf(f, "; OnePad firmware backup (original controller settings before OnePad changed them)\n[firmware]\n"
                       "tpmode_left=%u\ntpmode_right=%u\ntpstatus_left=%u\ntpstatus_right=%u\nkeymap_left_m1=%u\nkeymap_left_m2=%u\nkeymap_right_m1=%u\nkeymap_right_m2=%u\n",
                    b.tpMode[0], b.tpMode[1], b.tpOn[0] ? 2 : 1, b.tpOn[1] ? 2 : 1, b.keymap[0][0], b.keymap[0][1], b.keymap[1][0], b.keymap[1][1]);
            fclose(f);
        }
        LOGI("firmware backup saved: tpmode L=%u R=%u status L=%d R=%d keymap L(%u,%u) R(%u,%u)", b.tpMode[0], b.tpMode[1], b.tpOn[0], b.tpOn[1], b.keymap[0][0], b.keymap[0][1], b.keymap[1][0], b.keymap[1][1]);
    }

    void Apply() {
        if (!cfg_.enabled || !vendor_.Present()) return;
        bool ptpNeeded[2] = {false, false}, mouseNeeded = false;
        for (int i = 0; i < 2; i++) {
            bool right = i == 1;
            const PadConfig& pc = right ? cfg_.right : cfg_.left;
            PadMode eff = engine_.EffectiveMode(right);
            uint8_t mode = lastApplied_.tpMode[i]; bool on = true;
            switch (eff) {
                case PadMode::Mouse: case PadMode::Scroll: case PadMode::DPad: mode = pc.haptics ? TpTouchpad : TpWheel; break;
                case PadMode::NativeTouchpad: mode = TpTouchpad; ptpNeeded[i] = true; break;
                case PadMode::NativeWheel: mode = TpWheel; mouseNeeded = true; break;
                case PadMode::NativeLeftStick: mode = TpLeftStick; break;
                case PadMode::NativeRightStick: mode = TpRightStick; break;
                case PadMode::Off: on = false; break;
            }
            uint8_t side = right ? SapRight : SapLeft;
            // Firmware writes occasionally fail (status -3); write, read back, retry, and leave the slot "unapplied" on failure
            // so the periodic timer retries it instead of silently keeping the old mode.
            if (!lastApplied_.valid || lastApplied_.tpMode[i] != mode) {
                bool ok = false;
                for (int t = 0; t < 3 && !ok; t++) { vendor_.SetTouchpadMode(side, mode); Sleep(15); uint8_t rb = 0xFF; ok = vendor_.GetTouchpadMode(side, rb) >= 0 && rb == mode; if (!ok) Sleep(40); }
                lastApplied_.tpMode[i] = ok ? mode : 0xFE; applyRetry_ = applyRetry_ || !ok;
                if (!ok) LOGW("touchpad mode side=%u -> %u not confirmed, will retry", side, mode);
            }
            if (!lastApplied_.valid || lastApplied_.tpOn[i] != on) {
                bool ok = false;
                for (int t = 0; t < 3 && !ok; t++) { vendor_.SetTouchpadStatus(side, on); Sleep(15); uint8_t rb = 0; ok = vendor_.GetTouchpadStatus(side, rb) >= 0 && ((rb == 2) == on); if (!ok) Sleep(40); }
                lastApplied_.tpOn[i] = ok ? on : !on; applyRetry_ = applyRetry_ || !ok;
                if (!ok) LOGW("touchpad status side=%u -> %d not confirmed, will retry", side, on ? 1 : 0);
            }
        }
        lastApplied_.valid = true;
        if (cfg_.unmapGrips && !keymapApplied_) {
            for (uint8_t side : {(uint8_t)SapLeft, (uint8_t)SapRight}) { vendor_.SetKeyMap(side, KeyM1, KeyM1); Sleep(6); vendor_.SetKeyMap(side, KeyM2, KeyM2); Sleep(6); }
            keymapApplied_ = true;
        }
        SetDevNodeEnabled(HidCollectionPrefix(cfg_.ptpRight), ptpNeeded[1]);
        SetDevNodeEnabled(HidCollectionPrefix(cfg_.ptpLeft), ptpNeeded[0]);
        SetDevNodeEnabled(HidCollectionPrefix(cfg_.mouseCol), mouseNeeded);
        LOGI("applied: R=%s L=%s shift=%d", PadModeName(engine_.EffectiveMode(true)), PadModeName(engine_.EffectiveMode(false)), engine_.ShiftHeld() ? 1 : 0);
    }

    void RestoreFirmware() {
        bool okR = SetDevNodeEnabled(HidCollectionPrefix(cfg_.ptpRight), true);
        bool okL = SetDevNodeEnabled(HidCollectionPrefix(cfg_.ptpLeft), true);
        bool okM = SetDevNodeEnabled(HidCollectionPrefix(cfg_.mouseCol), true);
        bool okX = SetDevNodeEnabled(XboxNodePrefix(), true); xboxHidden_ = false;
        // Nodes of an absent controller stay disabled in the registry; remember to enable them when it returns.
        SetPendingRestore(!(okR && okL && okM && okX) || !vendor_.Present());
        if (!vendor_.Present()) { LOGW("restore: device not present (will restore on next arrival / --restore)"); return; }
        FirmwareBackup b = backup_.valid ? backup_ : FirmwareBackup();
        for (int i = 0; i < 2; i++) {
            uint8_t side = i ? SapRight : SapLeft;
            vendor_.SetTouchpadStatus(side, b.tpOn[i]); Sleep(6);
            vendor_.SetTouchpadMode(side, b.tpMode[i]); Sleep(6);
            vendor_.SetKeyMap(side, KeyM1, b.keymap[i][0]); Sleep(6);
            vendor_.SetKeyMap(side, KeyM2, b.keymap[i][1]); Sleep(6);
        }
        lastApplied_ = FirmwareBackup(); keymapApplied_ = false;
        SetPendingRestore(false);
        LOGI("firmware restored (%s)", backup_.valid ? "from backup" : "defaults");
    }
    std::wstring PendingPath() { return dataDir_ + L"restore-pending.flag"; }
    void SetPendingRestore(bool on) {
        if (on) { FILE* f = _wfopen(PendingPath().c_str(), L"wb"); if (f) fclose(f); }
        else DeleteFileW(PendingPath().c_str());
    }
    bool PendingRestore() { return GetFileAttributesW(PendingPath().c_str()) != INVALID_FILE_ATTRIBUTES; }
    void RestoreOnly() {
        LoadConfig(cfgPath_, cfg_);
        vendor_.Create(nullptr, [this](bool arrived) { if (arrived) devicePresent_ = true; });
        for (int i = 0; i < 100 && !vendor_.Present(); i++) Sleep(100);   // wait up to 10 s for the controller
        Backup(); RestoreFirmware(); ResetLights(); vendor_.Release();
        if (cfg_.deck.autoAttach) RunUsbip(cfg_.deck.detachArgs, 8000);
        hidhide_.Locate(cfg_.hidhide.cli); hidhide_.Prepare(); hidhide_.Release();
    }
    void Shutdown() {
        if (shutdown_) return; shutdown_ = true;
        LOGI("shutting down");
        engine_.SetEnabled(false);
        eyeHint_.Stop();
        if (!sessionEnds_) makerButtons_.Resume();   // at shutdown there is no need: the service starts with Windows
        StopDeck();
        haptics_.Stop();
        StopLights();
        if (cfg_.hidhide.mode == "inverse" && hidhide_.Cloaked()) hidhide_.SwitchInverse(true);   // without OnePad only Steam is kept away from the pad
        if (cfg_.hidhide.mode == "always" || cfg_.hidhide.mode == "inverse") LOGI("hidhide: mode=%s, cloak stays ON after exit (use --restore or --uninstall to lift it)", cfg_.hidhide.mode.c_str());
        else if (keepCloak_ && hidhide_.Cloaked() && ProcessRunning(L"steam.exe")) LOGI("hidhide: cloak kept ON across restart"); else hidhide_.Release();
        if (cfg_.restoreOnExit) RestoreFirmware();
        vendor_.Release();
        RemoveTray();
    }

    std::wstring dataDir_, cfgPath_, backupPath_;
    Config cfg_;
    Output out_;
    Engine engine_{out_};
    Vendor vendor_;
    DeckDevice deck_; UsbipServer usbip_; Haptics haptics_; EyeHint eyeHint_; MakerButtons makerButtons_; HWND frontAtPress_ = nullptr; bool sessionEnds_ = false; bool deckRunning_ = false, deckClaimed_ = false; bool steamRunning_ = false, menuOpen_ = false; HWND lastFront_ = nullptr; uint64_t steamCheckTick_ = 0, steamOwnsUntil_ = 0, steamUpTick_ = 0; bool deckWaits_ = false;
    LampArray lamps_; UsbipServer usbipLights_; LightEffect ownLight_[2], shownLight_[2]; std::mutex lightsMutex_; WindowsLight windowsLight_; uint8_t effect_ = 0; bool windowsColor_ = false; Rgb lightColor_{0, 0, 0}; std::atomic<bool> lightsStale_{false}; bool lightsAsked_ = false; int lightsTries_ = 0; bool hasLight_[2] = {false, false}; bool lightsRunning_ = false, lightsNamed_ = false; int lightsPort_ = 0; uint64_t lightsLost_ = 0;
    std::atomic<uint32_t> battery_{0}; uint32_t batteryLogged_ = 0; uint64_t batteryLogTick_ = 0;   // left level, left status, right level, right status
    HidHide hidhide_; unsigned cloakTicks_ = 0; uint64_t steamSeenTick_ = 0; bool autostartOn_ = false, keepCloak_ = false, directApp_ = false, deckAttached_ = false, applyRetry_ = false, xboxHidden_ = false, xboxHideFailed_ = false, padsToSteam_ = true, buttonsToSteam_ = true; uint64_t detachDueTick_ = 0;
    FirmwareBackup backup_, lastApplied_;
    bool keymapApplied_ = false, devicePresent_ = false, trayAdded_ = false, shutdown_ = false, calibrationAsked_ = false;
    HWND hwnd_ = nullptr; UINT taskbarCreated_ = 0; HANDLE stopEvent_ = nullptr; unsigned timerTicks_ = 0;
};

} // namespace

int WINAPI WinMain(HINSTANCE hinst, HINSTANCE, LPSTR cmd, int) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    App app;
    return app.Run(hinst, cmd ? cmd : "");
}
