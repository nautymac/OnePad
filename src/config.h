// OnePad - configuration (INI file) and key-name parsing
#pragma once
#include "common.h"
#include "lang.h"
#include <map>

namespace onepad {

enum class PadMode { Mouse, Scroll, DPad, NativeTouchpad, NativeWheel, NativeLeftStick, NativeRightStick, Off };
enum class TapAction { None, Left, Right, Middle };
enum class GripKind { None, ModeShift, GyroHold, GyroToggle, Key, MouseButton };
enum class GyroMode { Off, Mouse };
enum class GyroActivate { Always, Grip, RightTouch, LeftTouch, Toggle };
enum class Axis { X, Y, Z, World };

inline const char* PadModeName(PadMode m) {
    switch (m) {
        case PadMode::Mouse: return "mouse"; case PadMode::Scroll: return "scroll"; case PadMode::DPad: return "dpad";
        case PadMode::NativeTouchpad: return "native_touchpad"; case PadMode::NativeWheel: return "native_wheel";
        case PadMode::NativeLeftStick: return "native_leftstick"; case PadMode::NativeRightStick: return "native_rightstick";
        case PadMode::Off: return "off";
    }
    return "mouse";
}
inline bool ParsePadMode(const std::string& s0, PadMode& out) {
    std::string s = Lower(Trim(s0));
    static const std::pair<const char*, PadMode> t[] = {
        {"mouse", PadMode::Mouse}, {"scroll", PadMode::Scroll}, {"dpad", PadMode::DPad},
        {"native_touchpad", PadMode::NativeTouchpad}, {"native_wheel", PadMode::NativeWheel},
        {"native_leftstick", PadMode::NativeLeftStick}, {"native_rightstick", PadMode::NativeRightStick}, {"off", PadMode::Off}};
    for (auto& p : t) if (s == p.first) { out = p.second; return true; }
    return false;
}

// Key names -> virtual key codes
inline int KeyFromName(const std::string& n0) {
    std::string n = Lower(Trim(n0));
    if (n.size() == 1) { char c = (char)toupper((unsigned char)n[0]); if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return c; }
    static const std::map<std::string, int> t = {
        {"up", VK_UP}, {"down", VK_DOWN}, {"left", VK_LEFT}, {"right", VK_RIGHT}, {"space", VK_SPACE}, {"enter", VK_RETURN}, {"return", VK_RETURN},
        {"esc", VK_ESCAPE}, {"escape", VK_ESCAPE}, {"tab", VK_TAB}, {"shift", VK_SHIFT}, {"lshift", VK_LSHIFT}, {"rshift", VK_RSHIFT},
        {"ctrl", VK_CONTROL}, {"control", VK_CONTROL}, {"lctrl", VK_LCONTROL}, {"rctrl", VK_RCONTROL}, {"alt", VK_MENU}, {"lalt", VK_LMENU}, {"ralt", VK_RMENU},
        {"win", VK_LWIN}, {"lwin", VK_LWIN}, {"backspace", VK_BACK}, {"delete", VK_DELETE}, {"del", VK_DELETE}, {"insert", VK_INSERT}, {"home", VK_HOME}, {"end", VK_END},
        {"pageup", VK_PRIOR}, {"pgup", VK_PRIOR}, {"pagedown", VK_NEXT}, {"pgdn", VK_NEXT}, {"capslock", VK_CAPITAL}, {"printscreen", VK_SNAPSHOT},
        {"f1", VK_F1}, {"f2", VK_F2}, {"f3", VK_F3}, {"f4", VK_F4}, {"f5", VK_F5}, {"f6", VK_F6}, {"f7", VK_F7}, {"f8", VK_F8}, {"f9", VK_F9}, {"f10", VK_F10},
        {"f11", VK_F11}, {"f12", VK_F12}, {"f13", VK_F13}, {"f14", VK_F14}, {"f15", VK_F15}, {"f16", VK_F16},
        {"numpad0", VK_NUMPAD0}, {"numpad1", VK_NUMPAD1}, {"numpad2", VK_NUMPAD2}, {"numpad3", VK_NUMPAD3}, {"numpad4", VK_NUMPAD4},
        {"numpad5", VK_NUMPAD5}, {"numpad6", VK_NUMPAD6}, {"numpad7", VK_NUMPAD7}, {"numpad8", VK_NUMPAD8}, {"numpad9", VK_NUMPAD9},
        {"comma", VK_OEM_COMMA}, {"period", VK_OEM_PERIOD}, {"minus", VK_OEM_MINUS}, {"plus", VK_OEM_PLUS}, {"grave", VK_OEM_3}, {"tilde", VK_OEM_3},
        {"hangul", 0x15}, {"hanja", 0x19}, {"apps", VK_APPS}, {"menu", VK_APPS},
        {"volumeup", VK_VOLUME_UP}, {"volumedown", VK_VOLUME_DOWN}, {"mute", VK_VOLUME_MUTE}, {"mediaplay", VK_MEDIA_PLAY_PAUSE},
    };
    auto it = t.find(n); if (it != t.end()) return it->second;
    if (n.rfind("vk", 0) == 0 || n.rfind("0x", 0) == 0) { return (int)strtol(n.c_str() + 2, nullptr, 16); }
    return 0;
}
inline std::vector<int> KeysFromCombo(const std::string& s) {
    std::vector<int> v; for (auto& k : Split(s, '+')) { int vk = KeyFromName(k); if (vk) v.push_back(vk); } return v;
}

struct PadConfig {
    PadMode mode = PadMode::Mouse;
    PadMode shiftMode = PadMode::Off;      // mode while the mode-shift grip is held
    bool haptics = true;                   // firmware touchpad mode (vibration on move) instead of wheel mode
    double sensitivity = 0.8;              // mouse pixels per pad unit
    double accel = 0.0;                    // extra multiplier per unit of speed (0 = linear)
    double friction = 0.0;                 // 0 = plain trackpad; 0.85-0.95 = trackball roll after lift
    bool flipX = false, flipY = false;     // sensor orientation fix (the left half is mounted rotated 180 degrees)
    double flickMin = 6.0;                 // min speed (units/report) to keep rolling after lift
    TapAction tap = TapAction::Left;
    int tapMs = 180;
    int tapDist = 24;
    TapAction hold = TapAction::None;      // finger resting still for holdMs: this click (right pad: right click)
    int holdMs = 500;
    bool tapDrag = false;                  // tap, then touch again and hold -> left button held until lift (off: misfires without a real pad button)
    int scrollStep = 50;                   // pad units per wheel notch
    bool scrollInvert = false;
    bool scrollHorizontal = true;
    int dpadKeys[4] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT};
    double dpadDeadzone = 0.25;
    bool dpad8way = false;
};
struct GripConfig {
    GripKind kind = GripKind::None;
    std::vector<int> keys;                 // for Key
    int mouseButton = 0;                   // 1=left 2=right 3=middle 4=x1 5=x2
    uint8_t bit = 0;                       // raw bit in ButtonType3
};
struct GyroConfig {
    GyroMode mode = GyroMode::Off;
    GyroActivate activate = GyroActivate::Grip;
    bool sideRight = true;                 // which half's IMU
    double sensitivity = 10.0;             // pixels per degree
    bool invertX = false, invertY = false;
    double scaleDps = 16.4;                // raw LSB per deg/s
    Axis yaw = Axis::World;
    Axis pitch = Axis::Y;
    double deadzone = 0.4;                 // deg/s
    double bias[2][3] = {{0, 0, 0}, {0, 0, 0}}; // [left/right][x,y,z]
    bool biasValid[2] = {false, false};
};
struct DeckConfig {
    bool enabled = true;
    uint16_t port = 3240;
    std::string busid = "1-1";
    std::string usbipExe = "C:\\Program Files\\USBip\\usbip.exe";
    bool autoAttach = true;
    std::string attachArgs = "attach -r 127.0.0.1 -b 1-1 --receive-mode low-latency";
    std::string detachArgs = "detach --all";
    std::string stopAttemptsArgs = "attach -r 127.0.0.1 -b 1-1 --stop";   // cancel the vhci's automatic re-attach attempts
    int detachDelaySec = 90;               // keep the virtual Deck plugged in this long after the 3D One disappears (or Steam closes, with steamOnly)
    bool steamOnly = false;                // plug the virtual Deck in only while Steam runs
    std::string serial = "FX1A00000001";
    std::string axisX = "-y", axisY = "-x", axisZ = "-z";   // Deck IMU axis <- 3D One axis
    double accelScale = 4.0;
    double gyroScale = 1.0;
    bool homeIsGuide = true;
    double rumbleGain = 1.0;
    std::string steamHaptics = "pulse";     // Steam's trackpad ticks and clicks: off | rumble | pulse (see haptics.h)
    int viewByte = 3, viewMask = 0x02, menuByte = 3, menuMask = 0x01;   // vendor button byte (1-4) and mask for View / Menu
    int padPressure = 0;                   // pressure reported while a pad is touched (0 = touch only, never a click)
    int tapPressure = 32767;               // pressure sent during the tap click pulse (Steam judges trackpad clicks by pressure)
    std::string padsToSteam = "games_only"; // games_only: pads/grips/gyro go to Steam only while a Steam game is in front; always
    std::string buttonsToSteam = "games_only"; // games_only: buttons/sticks/triggers go to Steam only while a Steam game or the Steam client is in front; always
    bool tapClick = true, tapDrag = false;  // tap -> Deck trackpad click pulse; tap-then-hold drag off by default
    int tapMs = 180, tapDist = 24;
};

struct HidHideConfig { std::string mode = "inverse"; std::string cli; int graceSec = 45; std::vector<std::string> directApps; };   // mode: inverse (hidden from Steam only) | always | auto (while steam.exe runs) | never; directApps: exe paths that read the real pad directly
struct Screen3DConfig { std::string dot = "problems"; };                 // AstraDepth3D's green/orange dot: always | problems | never
struct ButtonsConfig { bool homeOpensZone = true, setupOpensSidebar = true; };   // what the maker's software does with them (makerbuttons.h)
struct LightsConfig { bool windows = true; uint16_t port = 3241; };     // windows: the controller lights as a Windows Dynamic Lighting device
struct XboxHideConfig { std::string mode = "never"; };                  // XUSB node is CR_NOT_DISABLEABLE on this controller; kept for experiments only

// These are the defaults written when there is no onepad.ini. The installer copies config/onepad.ini instead: keep the two the same.
struct Config {
    std::string language = "auto";         // tray menu / ini comments: auto (Windows display language) | en | ko
    DeckConfig deck;
    HidHideConfig hidhide;
    XboxHideConfig xbox;
    LightsConfig lights;
    ButtonsConfig buttons;
    Screen3DConfig screen3d;
    bool enabled = true;
    bool unmapGrips = true;                // set firmware M1/M2 mapping to "no function" while running
    bool restoreOnExit = true;
    bool autostart = true;                 // register the logon task on first run
    bool autostartReset = false;           // setup has switched it on once (installers up to 1.1.3 left many without it); from then on the user's choice counts
    PadConfig right, left;
    GripConfig gripLeft, gripRight;
    GyroConfig gyro;
    std::string ptpRight = "COL03", ptpLeft = "COL05", mouseCol = "COL02";
    bool debug = false;

    Config() {
        left.mode = PadMode::Scroll; left.flipX = true; left.flipY = true;
        right.mode = PadMode::Mouse; right.hold = TapAction::Right;
        gripLeft.kind = GripKind::MouseButton; gripLeft.mouseButton = 1; gripLeft.bit = 0x10;
        gripRight.kind = GripKind::MouseButton; gripRight.mouseButton = 2; gripRight.bit = 0x80;
    }
};

inline std::string TapName(TapAction t) { return t == TapAction::Left ? "left" : t == TapAction::Right ? "right" : t == TapAction::Middle ? "middle" : "none"; }
inline std::string AxisName(Axis a) { return a == Axis::X ? "x" : a == Axis::Y ? "y" : a == Axis::Z ? "z" : "world"; }
inline Axis AxisFrom(const std::string& s0, Axis def) { std::string s = Lower(Trim(s0)); return s == "x" ? Axis::X : s == "y" ? Axis::Y : s == "z" ? Axis::Z : s == "world" ? Axis::World : def; }
inline std::string KeyName(int vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::string(1, (char)vk);
    switch (vk) {
        case VK_UP: return "UP"; case VK_DOWN: return "DOWN"; case VK_LEFT: return "LEFT"; case VK_RIGHT: return "RIGHT"; case VK_SPACE: return "SPACE";
        case VK_RETURN: return "ENTER"; case VK_ESCAPE: return "ESC"; case VK_TAB: return "TAB"; case VK_SHIFT: return "SHIFT"; case VK_CONTROL: return "CTRL";
        case VK_MENU: return "ALT"; case VK_LWIN: return "WIN"; case VK_BACK: return "BACKSPACE"; case VK_DELETE: return "DELETE";
    }
    if (vk >= VK_F1 && vk <= VK_F16) return "F" + std::to_string(vk - VK_F1 + 1);
    char b[16]; snprintf(b, sizeof b, "0x%02X", vk); return b;
}
inline std::string GripString(const GripConfig& g) {
    switch (g.kind) {
        case GripKind::None: return "none"; case GripKind::ModeShift: return "modeshift"; case GripKind::GyroHold: return "gyro_hold"; case GripKind::GyroToggle: return "gyro_toggle";
        case GripKind::Key: { std::string s = "key:"; for (size_t i = 0; i < g.keys.size(); i++) { if (i) s += "+"; s += KeyName(g.keys[i]); } return s; }
        case GripKind::MouseButton: { static const char* n[] = {"", "left", "right", "middle", "x1", "x2"}; return std::string("mouse:") + n[g.mouseButton]; }
    }
    return "none";
}
inline void ParseGrip(const std::string& s0, GripConfig& g) {
    std::string s = Lower(Trim(s0));
    g.kind = GripKind::None; g.keys.clear(); g.mouseButton = 0;
    if (s == "modeshift") g.kind = GripKind::ModeShift;
    else if (s == "gyro_hold") g.kind = GripKind::GyroHold;
    else if (s == "gyro_toggle") g.kind = GripKind::GyroToggle;
    else if (s.rfind("key:", 0) == 0) { g.keys = KeysFromCombo(s0.substr(4)); if (!g.keys.empty()) g.kind = GripKind::Key; }
    else if (s.rfind("mouse:", 0) == 0) {
        std::string b = s.substr(6); g.mouseButton = b == "left" ? 1 : b == "right" ? 2 : b == "middle" ? 3 : b == "x1" ? 4 : b == "x2" ? 5 : 0;
        if (g.mouseButton) g.kind = GripKind::MouseButton;
    }
}

typedef std::map<std::string, std::map<std::string, std::string>> IniData;

inline IniData ReadIni(const std::wstring& path) {
    IniData d; FILE* f = _wfopen(path.c_str(), L"rb"); if (!f) return d;
    std::string content; char buf[4096]; size_t n; while ((n = fread(buf, 1, sizeof buf, f)) > 0) content.append(buf, n); fclose(f);
    if (content.size() >= 3 && (unsigned char)content[0] == 0xEF) content = content.substr(3);
    std::string section;
    for (auto& raw : Split(content, '\n')) {
        std::string line = Trim(raw); if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        size_t c = line.find(" ;"); if (c != std::string::npos) line = Trim(line.substr(0, c));
        if (line[0] == '[') { section = Lower(Trim(line.substr(1, line.find(']') - 1))); continue; }
        size_t eq = line.find('='); if (eq == std::string::npos) continue;
        d[section][Lower(Trim(line.substr(0, eq)))] = Trim(line.substr(eq + 1));
    }
    return d;
}
inline std::string IniGet(const IniData& d, const std::string& s, const std::string& k, const std::string& def) {
    auto a = d.find(s); if (a == d.end()) return def; auto b = a->second.find(k); return b == a->second.end() ? def : b->second;
}
inline double IniGetD(const IniData& d, const std::string& s, const std::string& k, double def) { std::string v = IniGet(d, s, k, ""); return v.empty() ? def : atof(v.c_str()); }
inline int IniGetI(const IniData& d, const std::string& s, const std::string& k, int def) { std::string v = IniGet(d, s, k, ""); return v.empty() ? def : atoi(v.c_str()); }
inline bool IniGetB(const IniData& d, const std::string& s, const std::string& k, bool def) { std::string v = Lower(IniGet(d, s, k, "")); return v.empty() ? def : (v == "1" || v == "true" || v == "on" || v == "yes"); }

inline void LoadPad(const IniData& d, const std::string& sec, PadConfig& p) {
    PadMode m; if (ParsePadMode(IniGet(d, sec, "mode", ""), m)) p.mode = m;
    if (ParsePadMode(IniGet(d, sec, "shift_mode", ""), m)) p.shiftMode = m;
    p.haptics = IniGetB(d, sec, "haptics", p.haptics);
    p.sensitivity = IniGetD(d, sec, "sensitivity", p.sensitivity);
    p.accel = IniGetD(d, sec, "accel", p.accel);
    p.friction = IniGetD(d, sec, "friction", p.friction);
    p.flipX = IniGetB(d, sec, "flip_x", p.flipX);
    p.flipY = IniGetB(d, sec, "flip_y", p.flipY);
    p.flickMin = IniGetD(d, sec, "flick_min", p.flickMin);
    auto action = [&](const char* key, TapAction def) {
        std::string t = Lower(IniGet(d, sec, key, TapName(def)));
        return t == "left" ? TapAction::Left : t == "right" ? TapAction::Right : t == "middle" ? TapAction::Middle : TapAction::None;
    };
    p.tap = action("tap", p.tap); p.hold = action("hold", p.hold); p.holdMs = std::max(200, IniGetI(d, sec, "hold_ms", p.holdMs));
    p.tapMs = IniGetI(d, sec, "tap_ms", p.tapMs);
    p.tapDist = IniGetI(d, sec, "tap_dist", p.tapDist);
    p.tapDrag = IniGetB(d, sec, "tap_drag", p.tapDrag);
    p.scrollStep = std::max(4, IniGetI(d, sec, "scroll_step", p.scrollStep));
    p.scrollInvert = IniGetB(d, sec, "scroll_invert", p.scrollInvert);
    p.scrollHorizontal = IniGetB(d, sec, "scroll_horizontal", p.scrollHorizontal);
    auto keys = Split(IniGet(d, sec, "dpad_keys", ""), ',');
    if (keys.size() == 4) for (int i = 0; i < 4; i++) { int vk = KeyFromName(keys[i]); if (vk) p.dpadKeys[i] = vk; }
    p.dpadDeadzone = IniGetD(d, sec, "dpad_deadzone", p.dpadDeadzone);
    p.dpad8way = IniGetB(d, sec, "dpad_8way", p.dpad8way);
}

inline void LoadConfig(const std::wstring& path, Config& c) {
    IniData d = ReadIni(path);
    if (d.empty()) return;
    c.language = Lower(IniGet(d, "general", "language", c.language));
    c.enabled = IniGetB(d, "general", "enabled", c.enabled);
    c.unmapGrips = IniGetB(d, "general", "unmap_grips", c.unmapGrips);
    c.restoreOnExit = IniGetB(d, "general", "restore_on_exit", c.restoreOnExit);
    c.autostart = IniGetB(d, "general", "autostart", c.autostart); c.autostartReset = IniGetB(d, "general", "autostart_reset", c.autostartReset);
    c.debug = IniGetB(d, "general", "debug", c.debug);
    LoadPad(d, "pad.right", c.right); LoadPad(d, "pad.left", c.left);
    ParseGrip(IniGet(d, "grip.left", "action", GripString(c.gripLeft)), c.gripLeft);
    ParseGrip(IniGet(d, "grip.right", "action", GripString(c.gripRight)), c.gripRight);
    c.gripLeft.bit = (uint8_t)strtol(IniGet(d, "grip.left", "bit", "0x10").c_str(), nullptr, 0);
    c.gripRight.bit = (uint8_t)strtol(IniGet(d, "grip.right", "bit", "0x80").c_str(), nullptr, 0);
    std::string gm = Lower(IniGet(d, "gyro", "mode", "off")); c.gyro.mode = gm == "off" ? GyroMode::Off : GyroMode::Mouse;
    std::string ga = Lower(IniGet(d, "gyro", "activate", "grip"));
    c.gyro.activate = ga == "always" ? GyroActivate::Always : ga == "right_touch" ? GyroActivate::RightTouch : ga == "left_touch" ? GyroActivate::LeftTouch : ga == "toggle" ? GyroActivate::Toggle : GyroActivate::Grip;
    c.gyro.sideRight = Lower(IniGet(d, "gyro", "side", "right")) != "left";
    c.gyro.sensitivity = IniGetD(d, "gyro", "sensitivity", c.gyro.sensitivity);
    c.gyro.invertX = IniGetB(d, "gyro", "invert_x", false); c.gyro.invertY = IniGetB(d, "gyro", "invert_y", false);
    c.gyro.scaleDps = IniGetD(d, "gyro", "scale_dps", c.gyro.scaleDps);
    c.gyro.yaw = AxisFrom(IniGet(d, "gyro", "yaw", "world"), Axis::World);
    c.gyro.pitch = AxisFrom(IniGet(d, "gyro", "pitch", "y"), Axis::Y);
    c.gyro.deadzone = IniGetD(d, "gyro", "deadzone", c.gyro.deadzone);
    for (int s = 0; s < 2; s++) {
        std::string pre = s == 0 ? "bias_left_" : "bias_right_";
        if (!IniGet(d, "gyro", pre + "x", "").empty()) { c.gyro.biasValid[s] = true; const char* ax[] = {"x", "y", "z"}; for (int i = 0; i < 3; i++) c.gyro.bias[s][i] = IniGetD(d, "gyro", pre + ax[i], 0); }
    }
    // Installers up to 1.1.3 shipped the developer's own calibration. It fits no other unit (the pointer drifts), so drop it: OnePad then calibrates by itself.
    if (IniGet(d, "gyro", "bias_right_x", "") == "19.900" && IniGet(d, "gyro", "bias_right_y", "") == "-44.320" && IniGet(d, "gyro", "bias_left_y", "") == "-53.052") c.gyro.biasValid[0] = c.gyro.biasValid[1] = false;
    c.ptpRight = IniGet(d, "devices", "ptp_right", c.ptpRight); c.ptpLeft = IniGet(d, "devices", "ptp_left", c.ptpLeft); c.mouseCol = IniGet(d, "devices", "mouse", c.mouseCol);
    DeckConfig& k = c.deck;
    k.enabled = IniGetB(d, "deck", "enabled", k.enabled);
    k.port = (uint16_t)IniGetI(d, "deck", "port", k.port);
    k.busid = IniGet(d, "deck", "busid", k.busid);
    k.usbipExe = IniGet(d, "deck", "usbip_exe", k.usbipExe);
    k.autoAttach = IniGetB(d, "deck", "auto_attach", k.autoAttach);
    k.attachArgs = IniGet(d, "deck", "attach_args", k.attachArgs);
    k.detachArgs = IniGet(d, "deck", "detach_args", k.detachArgs);
    k.stopAttemptsArgs = IniGet(d, "deck", "stop_attempts_args", k.stopAttemptsArgs);
    k.detachDelaySec = IniGetI(d, "deck", "detach_delay_s", k.detachDelaySec);
    k.steamOnly = IniGetB(d, "deck", "steam_only", k.steamOnly);
    k.serial = IniGet(d, "deck", "serial", k.serial);
    k.axisX = IniGet(d, "deck", "axis_x", k.axisX); k.axisY = IniGet(d, "deck", "axis_y", k.axisY); k.axisZ = IniGet(d, "deck", "axis_z", k.axisZ);
    k.accelScale = IniGetD(d, "deck", "accel_scale", k.accelScale);
    k.gyroScale = IniGetD(d, "deck", "gyro_scale", k.gyroScale);
    k.homeIsGuide = IniGetB(d, "deck", "home_is_guide", k.homeIsGuide);
    k.rumbleGain = IniGetD(d, "deck", "rumble_gain", k.rumbleGain);
    k.steamHaptics = Lower(IniGet(d, "deck", "steam_haptics", k.steamHaptics));
    c.hidhide.mode = Lower(IniGet(d, "hidhide", "mode", c.hidhide.mode));
    c.hidhide.graceSec = IniGetI(d, "hidhide", "grace_s", c.hidhide.graceSec);
    c.hidhide.directApps.clear();
    for (auto& a : Split(IniGet(d, "hidhide", "direct_apps", ""), ';')) { std::string t = Trim(a); if (!t.empty()) c.hidhide.directApps.push_back(t); }
    c.screen3d.dot = Lower(IniGet(d, "screen3d", "dot", c.screen3d.dot));
    c.buttons.homeOpensZone = IniGetB(d, "buttons", "abxylute_opens_3dzone", c.buttons.homeOpensZone); c.buttons.setupOpensSidebar = IniGetB(d, "buttons", "settings_opens_sidebar", c.buttons.setupOpensSidebar);
    c.lights.windows = IniGetB(d, "lights", "windows", c.lights.windows); c.lights.port = (uint16_t)IniGetI(d, "lights", "port", c.lights.port);
    c.xbox.mode = Lower(IniGet(d, "xbox", "hide", c.xbox.mode));
    c.deck.viewByte = IniGetI(d, "deck.buttons", "view_byte", c.deck.viewByte); c.deck.viewMask = (int)strtol(IniGet(d, "deck.buttons", "view_mask", "0x02").c_str(), nullptr, 0);
    c.deck.menuByte = IniGetI(d, "deck.buttons", "menu_byte", c.deck.menuByte); c.deck.menuMask = (int)strtol(IniGet(d, "deck.buttons", "menu_mask", "0x01").c_str(), nullptr, 0);
    c.deck.padPressure = IniGetI(d, "deck", "pad_pressure", c.deck.padPressure);
    c.deck.tapPressure = IniGetI(d, "deck", "tap_pressure", c.deck.tapPressure);
    c.deck.padsToSteam = Lower(IniGet(d, "deck", "pads_to_steam", c.deck.padsToSteam));
    c.deck.buttonsToSteam = Lower(IniGet(d, "deck", "buttons_to_steam", c.deck.buttonsToSteam));
    c.deck.tapClick = IniGetB(d, "deck", "tap_click", c.deck.tapClick);
    c.deck.tapDrag = IniGetB(d, "deck", "tap_drag", c.deck.tapDrag);
    c.deck.tapMs = IniGetI(d, "deck", "tap_ms", c.deck.tapMs);
    c.deck.tapDist = IniGetI(d, "deck", "tap_dist", c.deck.tapDist);
    c.hidhide.cli = IniGet(d, "hidhide", "cli", c.hidhide.cli);
}

// Builds the INI text line by line; comments come out in the UI language.
class IniWriter {
public:
    std::string text;
    void Gap() { text += "\n"; }
    void Section(const std::string& name) { text += "[" + name + "]\n"; }
    void Note(const char* ko, const char* en) { text += std::string("; ") + Tr(ko, en) + "\n"; }
    void Set(const std::string& key, const std::string& v) { text += key + "=" + v + "\n"; }
    void Set(const std::string& key, const char* v) { Set(key, std::string(v)); }
    void Set(const std::string& key, int v) { Set(key, std::to_string(v)); }
    void Set(const std::string& key, bool v) { Set(key, v ? "1" : "0"); }
    void Set(const std::string& key, double v, int decimals) { char b[64]; snprintf(b, sizeof b, "%.*f", decimals, v); Set(key, b); }
    void SetHex(const std::string& key, int v) { char b[16]; snprintf(b, sizeof b, "0x%02X", v); Set(key, b); }
};

inline void WritePad(IniWriter& w, const char* name, const PadConfig& p) {
    w.Section(name);
    w.text += "; mode: mouse | scroll | dpad | native_touchpad | native_wheel | native_leftstick | native_rightstick | off\n";
    w.Set("mode", PadModeName(p.mode));
    w.Note("시프트 모드: action=modeshift 로 둔 백버튼(L4 또는 R4)을 누르고 있는 동안만 쓰는 패드 모드 (예: 평소 mouse, 누르는 동안 scroll)",
           "shift mode: pad mode used only while a back button (L4 or R4) set to action=modeshift is held (e.g. mouse normally, scroll while held)");
    w.Set("shift_mode", PadModeName(p.shiftMode));
    w.Note("1 = 펌웨어 터치패드 모드(손가락 움직일 때 진동), 0 = 휠 모드(진동 없음)", "1 = firmware touchpad mode (vibrates while the finger moves), 0 = wheel mode (no vibration)");
    w.Set("haptics", p.haptics);
    w.Note("mouse 모드", "mouse mode");
    w.Set("sensitivity", p.sensitivity, 2);
    w.Set("accel", p.accel, 2);
    w.Set("friction", p.friction, 2);
    w.Set("flick_min", p.flickMin, 1);
    w.Set("tap", TapName(p.tap));
    w.Set("tap_ms", p.tapMs);
    w.Set("tap_dist", p.tapDist);
    w.Note("길게 누르기: 손가락을 움직이지 않고 hold_ms 동안 대고 있으면 이 클릭 (left | right | middle | none)", "long press: finger resting still for hold_ms = this click (left | right | middle | none)");
    w.Set("hold", TapName(p.hold));
    w.Set("hold_ms", p.holdMs);
    w.Note("탭 직후 다시 대고 끌면 왼쪽 버튼 유지(드래그)", "tap, then touch again and move = left button held (drag)");
    w.Set("tap_drag", p.tapDrag);
    w.Note("scroll 모드", "scroll mode (scroll_step: pad units per wheel notch, bigger = slower)");
    w.Set("scroll_step", p.scrollStep);
    w.Set("scroll_invert", p.scrollInvert);
    w.Set("scroll_horizontal", p.scrollHorizontal);
    w.Note("dpad 모드 (위,아래,왼쪽,오른쪽 키)", "dpad mode (keys for up,down,left,right)");
    w.Set("dpad_keys", KeyName(p.dpadKeys[0]) + "," + KeyName(p.dpadKeys[1]) + "," + KeyName(p.dpadKeys[2]) + "," + KeyName(p.dpadKeys[3]));
    w.Set("dpad_deadzone", p.dpadDeadzone, 2);
    w.Set("dpad_8way", p.dpad8way);
    w.Note("센서 좌표 뒤집기 (왼쪽 패드는 180도 돌아가 있어 기본 1,1)", "flip the sensor coordinates (the left pad is mounted rotated by 180 degrees, hence 1,1 by default)");
    w.Set("flip_x", p.flipX);
    w.Set("flip_y", p.flipY);
    w.Gap();
}

inline std::string JoinApps(const std::vector<std::string>& v) { std::string s; for (size_t i = 0; i < v.size(); i++) { if (i) s += ";"; s += v[i]; } return s; }

inline bool SaveConfig(const std::wstring& path, const Config& c) {
    IniWriter w;
    w.Note("OnePad 설정 - abxylute 3D One 터치패드/백버튼/자이로 변환 서비스", "OnePad settings - abxylute 3D One trackpad / back button / gyro translation service");
    w.Note("저장 후 트레이 메뉴 > 설정 > '설정 다시 읽기' 또는 서비스 재시작", "after saving: tray menu > Settings > 'Reload settings', or restart OnePad");
    w.Gap();

    w.Section("general");
    w.Note("메뉴와 이 파일 주석의 언어: auto (Windows 표시 언어) | en | ko", "language of the tray menu and of the comments in this file: auto (Windows display language) | en | ko");
    w.Set("language", c.language);
    w.Set("enabled", c.enabled);
    w.Note("실행 중 백버튼(L4, R4; 펌웨어 이름 M1/M2)의 펌웨어 매핑을 해제해 L3/R3 입력이 섞이지 않게 함", "while running, clear the firmware mapping of the back buttons (L4, R4; M1/M2 in the firmware) so they do not also press L3/R3");
    w.Set("unmap_grips", c.unmapGrips);
    w.Note("종료 시 펌웨어 설정을 원래대로 복원", "restore the original firmware settings on exit");
    w.Set("restore_on_exit", c.restoreOnExit);
    w.Note("로그온 시 자동 시작 작업(OnePad)을 첫 실행 때 스스로 등록", "register the logon task (OnePad) by itself on the first run");
    w.Set("autostart", c.autostart);
    w.Note("1 = 설치 프로그램이 자동 시작을 이미 한 번 켰음 (예전 설치 프로그램의 오류 때문). 이후 업데이트는 위 설정을 그대로 둠", "1 = setup has already switched autostart on once (because of a bug in older installers); later updates leave the setting above alone");
    w.Set("autostart_reset", c.autostartReset);
    w.Note("1 = 버튼 입력과 Steam의 반복 메시지까지 로그에 기록 (문제 추적용)", "1 = also log button presses and Steam's repeated messages (for tracking down a problem)");
    w.Set("debug", c.debug);
    w.Gap();

    WritePad(w, "pad.right", c.right);
    WritePad(w, "pad.left", c.left);

    w.Section("grip.left");
    w.Note("왼쪽 백버튼(L4) 동작. 데스크톱/비Steam 앱에서만 적용되고, Steam 게임/Steam 창에서는 Steam의 L4 설정을 따름",
           "left back button (L4). Applies on the desktop and in non-Steam apps only; in Steam games and Steam windows Steam's own L4 binding is used");
    w.Note("none | modeshift(누르는 동안 패드를 시프트 모드로) | gyro_hold(누르는 동안 자이로 마우스) | gyro_toggle | key:CTRL+C | mouse:left|right|middle|x1|x2",
           "none | modeshift (pads use shift_mode while held) | gyro_hold (gyro mouse while held) | gyro_toggle | key:CTRL+C | mouse:left|right|middle|x1|x2");
    w.Note("예: mouse:left = 왼쪽 클릭, key:ALT+TAB = 창 전환, modeshift = 누른 채 패드를 쓰면 시프트 모드", "e.g. mouse:left = left click, key:ALT+TAB = switch windows, modeshift = hold it and use a pad for the shift mode");
    w.Set("action", GripString(c.gripLeft));
    w.SetHex("bit", c.gripLeft.bit);
    w.Gap();
    w.Section("grip.right");
    w.Note("오른쪽 백버튼(R4) 동작 (예: mouse:right = 오른쪽 클릭)", "right back button (R4) (e.g. mouse:right = right click)");
    w.Set("action", GripString(c.gripRight));
    w.SetHex("bit", c.gripRight.bit);
    w.Gap();

    const GyroConfig& g = c.gyro;
    w.Section("gyro");
    w.Note("자이로 마우스: 자이로로 마우스 포인터를 움직임. Steam 자이로와는 별개이며, Steam 자이로는 Steam에서 설정", "gyro mouse: the gyro moves the mouse pointer. This is not Steam's gyro, which is set up in Steam");
    w.text += "; mode: off | mouse\n";
    w.Set("mode", g.mode == GyroMode::Off ? "off" : "mouse");
    w.Note("activate: always | grip (gyro_hold 그립) | right_touch (오른쪽 패드 터치 중) | left_touch | toggle (gyro_toggle 그립)",
           "activate: always | grip (back button set to gyro_hold) | right_touch (while the right pad is touched) | left_touch | toggle (back button set to gyro_toggle)");
    w.Set("activate", g.activate == GyroActivate::Always ? "always" : g.activate == GyroActivate::RightTouch ? "right_touch" : g.activate == GyroActivate::LeftTouch ? "left_touch" : g.activate == GyroActivate::Toggle ? "toggle" : "grip");
    w.Note("사용할 IMU: right | left", "which half's IMU to use: right | left");
    w.Set("side", g.sideRight ? "right" : "left");
    w.Note("1도 회전당 마우스 픽셀", "mouse pixels per degree of rotation");
    w.Set("sensitivity", g.sensitivity, 2);
    w.Set("invert_x", g.invertX);
    w.Set("invert_y", g.invertY);
    w.Note("자이로 원시값 -> deg/s 변환 계수", "raw gyro units per deg/s");
    w.Set("scale_dps", g.scaleDps, 2);
    w.Note("yaw: world (중력 기준 수평 회전) | x | y | z,  pitch: x | y | z", "yaw: world (horizontal turn relative to gravity) | x | y | z,  pitch: x | y | z");
    w.Set("yaw", AxisName(g.yaw));
    w.Set("pitch", AxisName(g.pitch));
    w.Set("deadzone", g.deadzone, 2);
    for (int i = 0; i < 2; i++) if (g.biasValid[i]) {
        std::string pre = i ? "bias_right_" : "bias_left_";
        w.Set(pre + "x", g.bias[i][0], 3); w.Set(pre + "y", g.bias[i][1], 3); w.Set(pre + "z", g.bias[i][2], 3);
    }
    w.Gap();

    w.Section("devices");
    w.Note("서비스 실행 중 비활성화할 HID 컬렉션 (정밀 터치패드 2개, 마우스 컬렉션)", "HID collections disabled while OnePad runs (two precision touchpads and the mouse collection)");
    w.Set("ptp_right", c.ptpRight);
    w.Set("ptp_left", c.ptpLeft);
    w.Set("mouse", c.mouseCol);
    w.Gap();

    const DeckConfig& k = c.deck;
    w.Section("deck");
    w.Note("Steam Deck 컨트롤러(28DE:1205) 에뮬레이션. usbip-win2 드라이버 필요. Steam이 점유하면 위 변환은 자동 정지.",
           "Steam Deck controller (28DE:1205) emulation. Needs the usbip-win2 driver. The translation above pauses by itself while Steam uses the controller.");
    w.Set("enabled", k.enabled);
    w.Set("port", (int)k.port);
    w.Set("busid", k.busid);
    w.Set("usbip_exe", k.usbipExe);
    w.Set("auto_attach", k.autoAttach);
    w.Set("attach_args", k.attachArgs);
    w.Set("detach_args", k.detachArgs);
    w.Set("stop_attempts_args", k.stopAttemptsArgs);
    w.Note("3D One이 사라진 뒤 가상 장치를 뽑기까지 기다리는 초 (절전/재접속 때 뽑았다 꽂지 않도록)", "seconds to wait before unplugging the virtual controller after the 3D One disappears (so sleep/reconnect does not cycle it)");
    w.Set("detach_delay_s", k.detachDelaySec);
    w.Note("1 = Steam이 실행 중일 때만 가상 Steam Deck 컨트롤러를 연결 (Steam 밖의 게임이 컨트롤러를 두 개로 보지 않음). Steam이 닫히면 detach_delay_s 뒤에 분리",
           "1 = connect the virtual Steam Deck controller only while Steam runs (games outside Steam then see one controller, not two). Unplugged detach_delay_s after Steam closes");
    w.Set("steam_only", k.steamOnly);
    w.Set("serial", k.serial);
    w.Note("Deck IMU 축 <- 3D One 축 (+x/-x/+y/-y/+z/-z)", "Deck IMU axis <- 3D One axis (+x/-x/+y/-y/+z/-z)");
    w.Set("axis_x", k.axisX);
    w.Set("axis_y", k.axisY);
    w.Set("axis_z", k.axisZ);
    w.Set("accel_scale", k.accelScale, 2);
    w.Set("gyro_scale", k.gyroScale, 3);
    w.Note("1 = Home 버튼을 Steam 버튼, Setup 버튼을 QAM(...)으로; 0 = 반대", "1 = Home is the Steam button and Setup is QAM (...); 0 = the other way round");
    w.Set("home_is_guide", k.homeIsGuide);
    w.Set("rumble_gain", k.rumbleGain, 2);
    w.Note("Steam 트랙패드 햅틱(틱, 클릭): off | rumble (짧은 진동, 세기 조절됨) | pulse (컨트롤러의 짧은 펄스, 세기 고정)",
           "Steam's trackpad haptics (ticks and clicks): off | rumble (very short rumble, strength varies) | pulse (the controller's own short pulse, one strength)");
    w.Set("steam_haptics", k.steamHaptics);
    w.Note("패드 터치 중 보고하는 압력 (0 = 터치만, 클릭으로 보지 않음)", "pressure reported while a pad is touched (0 = touch only, never taken for a click)");
    w.Set("pad_pressure", k.padPressure);
    w.Note("탭 클릭 펄스 동안 보내는 압력 (Steam은 트랙패드 클릭을 압력으로 판단)", "pressure sent during the tap click pulse (Steam judges trackpad clicks by pressure)");
    w.Set("tap_pressure", k.tapPressure);
    w.Note("패드 라우팅: games_only = Steam 게임이 앞에 있을 때만 패드/그립/자이로를 Steam으로, always = 점유 중 항상, never = 게임에서도 OnePad가 처리(Steam 트랙볼/자이로 기능 미사용)",
           "pad routing: games_only = pads/gyro go to Steam only while a Steam game or Steam window is in front, always = whenever Steam uses the controller, never = OnePad handles them even in games (no Steam trackball/gyro features)");
    w.Set("pads_to_steam", k.padsToSteam);
    w.Note("버튼·스틱·트리거 라우팅: games_only = Steam 게임 또는 Steam 창이 앞에 있을 때만 (데스크톱에서 Steam 데스크톱 레이아웃이 B=Space, X=PageUp 같은 키 입력을 만드는 것을 막음), always = 점유 중 항상. Steam/QAM 버튼은 항상 전달",
           "button/stick/trigger routing: games_only = only while a Steam game or Steam window is in front (keeps Steam's desktop layout from typing B=Space, X=PageUp on the desktop), always = whenever Steam uses the controller. The Steam/QAM buttons always pass");
    w.Note("둘 다 always = Steam 데스크톱 레이아웃이 데스크톱 전체에서 동작 (트레이 메뉴 '데스크톱에서도 Steam 데스크톱 레이아웃 사용'). 그동안 실제 패드는 direct_apps를 뺀 모든 앱에서 숨김(inverse 모드)",
           "both always = Steam's desktop layout works on the whole desktop (tray: 'Use Steam's desktop layout on the whole desktop'). Meanwhile the real pad is hidden from every app except direct_apps (inverse mode)");
    w.Set("buttons_to_steam", k.buttonsToSteam);
    w.Note("게임에서 탭 = Deck 트랙패드 클릭, 탭 후 다시 대고 끌기 = 클릭 유지", "in games: tap = Deck trackpad click, tap then touch again and move = click held");
    w.Set("tap_click", k.tapClick);
    w.Set("tap_drag", k.tapDrag);
    w.Set("tap_ms", k.tapMs);
    w.Set("tap_dist", k.tapDist);
    w.Gap();

    w.Section("hidhide");
    w.Note("HidHide로 실제 Xbox 패드 숨김. inverse(권장) = Steam(steam.exe, steamwebhelper.exe)만 못 보고 나머지 모든 앱은 실제 패드를 직접 읽음(지연 최소, 앱별 설정 불필요)",
           "hide the real Xbox pad with HidHide. inverse (recommended) = only Steam (steam.exe, steamwebhelper.exe) cannot see it, every other app reads the real pad directly (lowest latency, nothing to configure per app)");
    w.Note("  always = 모든 앱에서 숨김(Steam 게임에서는 Steam Input의 가상 패드만 보임), auto = Steam 실행 중만 숨김, never = 사용 안 함",
           "  always = hidden from every app (Steam games see only Steam Input's virtual pad), auto = hidden only while Steam runs, never = not used");
    w.Set("mode", c.hidhide.mode);
    w.Set("cli", c.hidhide.cli);
    w.Note("auto일 때 Steam이 사라진 뒤에도 숨김을 유지하는 초 (OnePad 시작 직후에도 적용). Steam은 시작 1초 안에 실제 패드를 잡고 놓지 않으므로 Steam 재시작/로그온 경쟁을 덮는다",
           "auto: seconds to keep hiding after Steam is gone (also right after OnePad starts). Steam grabs the real pad within a second of starting and never lets go, so this covers Steam restarts and the logon race");
    w.Set("grace_s", c.hidhide.graceSec);
    w.Note("직접 읽기 앱: 세미콜론으로 구분한 exe 경로. HidHide 화이트리스트에 넣어 그 앱이 실제 Xbox 패드를 직접 읽게 함(Steam/OnePad를 거치지 않아 지연 최소).",
           "direct apps: full exe paths separated by semicolons. They are whitelisted in HidHide and read the real Xbox pad themselves (no hop through Steam/OnePad, lowest latency).");
    w.Note("그 앱이 앞에 있으면 Steam에 아무것도 보내지 않고 OnePad 패드 엔진(마우스/클릭)만 동작. Steam에서 띄우는 앱이면 Steam의 해당 게임 설정에서 Steam 입력을 끌 것.",
           "While one is in front nothing is sent to Steam and only OnePad's own pad engine (mouse/click) runs. If the app is launched from Steam, turn Steam Input off for it in Steam.");
    w.Note("예: direct_apps=D:\\Ryujinx\\Ryujinx.exe;D:\\Dolphin Emulator\\Dolphin.exe", "e.g. direct_apps=D:\\Ryujinx\\Ryujinx.exe;D:\\Dolphin Emulator\\Dolphin.exe");
    w.Set("direct_apps", JoinApps(c.hidhide.directApps));
    w.Gap();

    w.Section("buttons");
    w.Note("0 = abxylute 버튼이 3D Zone(게임 실행기)을 열지 않음 / 설정 버튼이 사이드바를 열지 않음. OnePad가 실행되는 동안만 제조사 서비스(GearService)를 멈추며, 종료하면 되돌림",
           "0 = the abxylute button does not open 3D Zone (game launcher) / the settings button does not open the sidebar. Works by pausing the maker's service (GearService) while OnePad runs");
    w.Set("abxylute_opens_3dzone", c.buttons.homeOpensZone);
    w.Set("settings_opens_sidebar", c.buttons.setupOpensSidebar);
    w.Gap();

    w.Section("lights");
    w.Note("1 = 스틱 조명을 Windows 동적 조명 장치로 연결 (설정 > 개인 설정 > 동적 조명). 처음 색은 컨트롤러 기본 색. 움직이는 효과는 컨트롤러에 내장된 비슷한 효과로 표시",
           "1 = make the stick lights a Windows Dynamic Lighting device (Settings > Personalization > Dynamic Lighting); it starts with the controller's own colour. Animated effects are shown with the controller's own version of them");
    w.Set("windows", c.lights.windows);
    w.Set("port", (int)c.lights.port);
    w.Gap();

    w.Section("screen3d");
    w.Note("AstraDepth3D가 3D 모드에서 화면 위쪽에 보이는 녹색/주황색 점: always (항상 표시) | problems (눈 위치가 맞지 않을 때만) | never (숨김)",
           "the green/orange dot AstraDepth3D shows at the top of the screen in 3D mode: always | problems (only while your eyes are out of position) | never");
    w.Set("dot", c.screen3d.dot);
    w.Gap();

    w.Section("xbox");
    w.Note("실제 Xbox(XUSB) 장치 노드 비활성화: auto = Steam 실행 중에만(권장), always, never. Steam이 Deck 에뮬만 1번 컨트롤러로 보게 함",
           "disable the real Xbox (XUSB) device node: auto = only while Steam runs, always, never (experimental: Windows refuses to disable it on this controller, HidHide does the job)");
    w.Set("hide", c.xbox.mode);
    w.Gap();

    w.Note("[deck] View/Menu 버튼의 벤더 바이트(1-4)와 비트 마스크 (probe learn 으로 확인)", "[deck] vendor byte (1-4) and bit mask of the View/Menu buttons (find them with probe learn)");
    w.Section("deck.buttons");
    w.Set("view_byte", k.viewByte);
    w.SetHex("view_mask", k.viewMask);
    w.Set("menu_byte", k.menuByte);
    w.SetHex("menu_mask", k.menuMask);

    FILE* f = _wfopen(path.c_str(), L"wb"); if (!f) return false;
    fputs("\xEF\xBB\xBF", f); fputs(w.text.c_str(), f); fclose(f); return true;
}

} // namespace onepad
