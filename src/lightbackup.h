// OnePad - the stick lights' settings as they were before OnePad or probe.exe first changed them. Kept in %LOCALAPPDATA%\OnePad\lights-backup.ini,
// written once and never overwritten, so there is a way back even after a crash. Shared by onepad.exe and probe.exe.
#pragma once
#include <windows.h>
#include <shlobj.h>
#include <cstdint>
#include <cstring>
#include <string>

namespace onepad {

struct Rgb { uint8_t r, g, b; bool operator==(const Rgb& o) const { return r == o.r && g == o.g && b == o.b; } };
// SAPJOY_LIGHTEFFECTPARAM of the vendor SDK, field order as in the maker's own settings app
struct LightEffect {
    uint8_t effect = 0; Rgb color{0, 0, 0}; int8_t brightness = 0, speed = 0; uint8_t profile = 0;
    bool operator==(const LightEffect& o) const { return memcmp(this, &o, sizeof o) == 0; }
};
static_assert(sizeof(LightEffect) == 7, "SAPJOY_LIGHTEFFECTPARAM layout");

inline std::wstring LightBackupPath() {
    wchar_t p[MAX_PATH] = L""; if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, p))) return L"";
    std::wstring dir = std::wstring(p) + L"\\OnePad"; CreateDirectoryW(dir.c_str(), nullptr); return dir + L"\\lights-backup.ini";
}
inline bool LoadLightBackup(bool right, LightEffect& e) {
    wchar_t b[64] = L""; int v[7], n = 0; GetPrivateProfileStringW(L"lights", right ? L"right" : L"left", L"", b, 64, LightBackupPath().c_str());
    if (swscanf(b, L"%d,%d,%d,%d,%d,%d,%d%n", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, &n) != 7 || b[n]) return false;
    e.effect = (uint8_t)v[0]; e.color = Rgb{(uint8_t)v[1], (uint8_t)v[2], (uint8_t)v[3]}; e.brightness = (int8_t)v[4]; e.speed = (int8_t)v[5]; e.profile = (uint8_t)v[6]; return true;
}
// Keeps `now` unless there is a backup already. False = nothing is saved: then the light must not be changed.
inline bool KeepLightBackup(bool right, const LightEffect& now) {
    LightEffect old; if (LoadLightBackup(right, old)) return true;
    wchar_t b[64]; swprintf(b, 64, L"%d,%d,%d,%d,%d,%d,%d", now.effect, now.color.r, now.color.g, now.color.b, now.brightness, now.speed, now.profile);
    if (LightBackupPath().empty() || !WritePrivateProfileStringW(L"lights", right ? L"right" : L"left", b, LightBackupPath().c_str())) return false;
    return LoadLightBackup(right, old) && old == now;   // read back from disk
}

// Windows keeps the Dynamic Lighting settings of every device in the registry. This is what its Settings page writes (seen on Windows 11 26300), but it is
// not documented, so: only colour and effect of OnePad's own device, and nothing depends on it. `instance` = HID\VID_...\...
inline std::wstring WindowsLightKey(const std::wstring& instance) {
    std::wstring key = L"Software\\Microsoft\\Lighting\\Devices\\"; for (wchar_t ch : instance) key += ch == L'\\' ? L'#' : ch;
    return key + L"#{4d1e55b2-f16f-11cf-88cb-001111000030}";   // the device interface path: GUID_DEVINTERFACE_HID
}
inline bool SetWindowsLightColor(const std::wstring& instance, Rgb c) {
    HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, WindowsLightKey(instance).c_str(), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) != ERROR_SUCCESS) return false;
    struct { const wchar_t* name; DWORD v; } vals[] = {{L"Color", 0xFF000000u | c.b << 16 | c.g << 8 | c.r}, {L"UseSystemAccentColor", 0}, {L"EffectType", 0}, {L"EffectMode", 0}, {L"Brightness", 100}};
    bool ok = true; for (auto& x : vals) ok = RegSetValueExW(k, x.name, 0, REG_DWORD, (const BYTE*)&x.v, sizeof x.v) == ERROR_SUCCESS && ok;
    RegCloseKey(k); return ok;
}
// What is chosen there now. The animated effects of Windows cannot be followed colour by colour, but the controller has some of its own that come close.
struct WindowsLight { int effect = 0, brightness = 100; Rgb color{0, 0, 0}; };
inline bool ReadWindowsLight(const std::wstring& instance, WindowsLight& w) {
    std::wstring key = WindowsLightKey(instance); auto get = [&](const wchar_t* n, DWORD& v) { DWORD s = sizeof v; return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), n, RRF_RT_REG_DWORD, nullptr, &v, &s) == ERROR_SUCCESS; };
    DWORD v; if (!get(L"EffectType", v)) return false;
    w.effect = (int)v; if (get(L"Brightness", v)) w.brightness = (int)v;
    if (get(L"Color", v)) w.color = Rgb{(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16)};
    return true;
}
// Windows: 0 solid, 1 breathing, 2 rainbow, 4 wave, 5 wheel, 6 gradient. Controller (tried on a 3D One): 1 steady, 2 breathing, 3 all lights through the colours,
// 4 rainbow running around the sticks. 0 = nothing that fits, show the steady colour.
inline uint8_t ControllerEffect(int windows) { return windows == 1 ? 2 : windows == 2 ? 3 : windows == 4 || windows == 5 ? 4 : 0; }
// Which device Windows was given the default colour for: once per device, after that the choice made in Windows counts.
inline std::wstring LightsKnownToWindows() { wchar_t b[256] = L""; GetPrivateProfileStringW(L"windows", L"device", L"", b, 256, LightBackupPath().c_str()); return b; }
inline void SetLightsKnownToWindows(const std::wstring& instance) { WritePrivateProfileStringW(L"windows", L"device", instance.c_str(), LightBackupPath().c_str()); }

} // namespace onepad
