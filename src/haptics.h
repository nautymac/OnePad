// OnePad - vibration of the real controller: game rumble, and Steam's trackpad haptics (the ticks and clicks it sends to a Steam Deck).
// The 3D One has one actuator per side, near the trackpad, so both go to the same place. Two ways to make a tick, [deck] steam_haptics:
//   rumble = a very short XInput rumble on that side (strength adjustable)   pulse = the vendor SDK's vibration test (one fixed strength)
#pragma once
#include "common.h"
#include <condition_variable>
#include <functional>
#include <thread>

namespace onepad {

// Rumble on the real Xbox pad through XInput (dynamically loaded, so a missing DLL never breaks the build or start-up).
// XInput numbers its pads 0..3 in the order they appeared, so with another gamepad connected the 3D One is not always 0.
class XInputRumble {
public:
    XInputRumble() {
        dll_ = LoadLibraryW(L"xinput1_4.dll"); if (!dll_) dll_ = LoadLibraryW(L"xinput9_1_0.dll");
        if (dll_) { set_ = (PfnSet)GetProcAddress(dll_, "XInputSetState"); capsEx_ = (PfnCapsEx)GetProcAddress(dll_, (LPCSTR)(uintptr_t)108); }
    }
    void Set(uint16_t left, uint16_t right) {
        if (!set_) return;
        uint64_t now = GetTickCount64();
        if (now >= lookTick_) { lookTick_ = now + 5000; Look(); }   // only while something rumbles; a re-plug can change the number
        struct { WORD l, r; } v{left, right}; set_(slot_, &v);
    }
private:
    // XInputGetCapabilitiesEx: exported by number only (108), but it is the one XInput call that tells vendor and product id (SDL uses it too).
    struct CapsEx { BYTE type, subType; WORD flags; BYTE gamepad[12]; WORD vibration[2]; WORD vid, pid, version, unk1; DWORD unk2; };
    void Look() {
        for (DWORD i = 0; capsEx_ && i < 4; i++) {
            CapsEx c{}; if (capsEx_(1, i, 0, &c) != ERROR_SUCCESS || c.vid != 0x2993 || c.pid != 0x0012) continue;
            if (i != slot_) LOGI("rumble: the 3D One is XInput pad %lu", i);
            slot_ = i; return;
        }   // not found: keep the last number (0 at first)
    }
    typedef DWORD (WINAPI* PfnSet)(DWORD, void*); typedef DWORD (WINAPI* PfnCapsEx)(DWORD, DWORD, DWORD, CapsEx*);
    HMODULE dll_ = nullptr; PfnSet set_ = nullptr; PfnCapsEx capsEx_ = nullptr; DWORD slot_ = 0; uint64_t lookTick_ = 0;
};

// What Steam asked for, reduced to what the hardware can do: a side, a strength (0..1) and a length.
struct HapticTick { bool left = false, right = false; double strength = 0; int ms = 0; };

// Valve feature reports 8F (pulse train on a pad) and EA (named effect). Layouts: controller_structs.h in SDL. d = whole report, d[0] = command.
inline bool ParseSteamHaptic(const uint8_t* d, int n, HapticTick& t) {
    auto u16 = [&](int i) { return d[i] | (d[i + 1] << 8); };
    if (n >= 9 && d[0] == 0x8F) {   // pad 0 left, 1 right, 2 both; microseconds on, off; repetitions
        int on = u16(3), off = u16(5), count = u16(7); if (!on || !count) return false;   // Steam's "stop"
        t.left = d[2] != 1; t.right = d[2] != 0;
        t.ms = std::clamp((int)((on + off) * (int64_t)count / 1000), 12, 200);
        t.strength = std::clamp(0.35 + on / 3000.0, 0.35, 1.0); return true;
    }
    if (n >= 10 && d[0] == 0xEA) {   // side 0 left, 1 right, 2 and up both (seen: right pad = 1, although SDL's newer header says otherwise); 1 tick, 2 click, 3 tone, 4 rumble, 5 noise ...; intensity 0 (default)..4; dB; Hz; ms
        int cmd = d[3], ms = (int16_t)u16(8); if (!cmd) return false;
        t.left = d[2] != 1; t.right = d[2] != 0;
        static const double level[] = {0.75, 0.5, 0.75, 1.0, 1.0}; double gain = std::pow(10.0, (int8_t)d[5] / 40.0);   // half the dB: the motor has little range
        t.strength = std::clamp((cmd == 1 ? 0.6 : 1.0) * level[std::min<int>(d[4], 4)] * gain, 0.25, 1.0);
        t.ms = cmd == 1 ? 14 : cmd == 2 ? 22 : std::clamp(ms, 20, 200); return true;
    }
    return false;
}

// Owns the motors: game rumble as the base, ticks on top. A thread of its own, because ticks have to end on time and the SDK call takes a while.
class Haptics {
public:
    std::function<void(bool right)> onPulse;   // vendor SDK way
    ~Haptics() { Stop(); }
    void SetMode(const std::string& m) { std::lock_guard<std::mutex> g(m_); mode_ = m == "rumble" ? 1 : m == "pulse" ? 2 : 0; }
    void Rumble(uint16_t l, uint16_t r) { std::lock_guard<std::mutex> g(m_); base_[0] = l; base_[1] = r; dirty_ = true; Wake(); }
    void Tick(const HapticTick& t) {
        std::lock_guard<std::mutex> g(m_); if (!mode_) return;
        uint64_t now = GetTickCount64(); bool any = false;
        for (int i = 0; i < 2; i++) {
            if (!(i ? t.right : t.left) || now < next_[i]) continue;   // closer together than this they blur into one buzz
            next_[i] = now + t.ms + 12; until_[i] = now + t.ms; level_[i] = (uint16_t)(t.strength * 65535); fresh_[i] = any = true;
        }
        if (any) { news_ = true; Wake(); }
    }
    void Stop() { { std::lock_guard<std::mutex> g(m_); stop_ = true; } cv_.notify_all(); if (th_.joinable()) th_.join(); }
private:
    void Wake() { if (!th_.joinable() && !stop_) th_ = std::thread([this] { Run(); }); cv_.notify_all(); }
    void Run() {
        std::unique_lock<std::mutex> g(m_); uint16_t sent[2] = {0, 0};
        while (!stop_) {
            uint64_t now = GetTickCount64(), wake = now + 1000; uint16_t out[2]; bool pulse[2] = {false, false};
            for (int i = 0; i < 2; i++) {
                out[i] = base_[i];
                if (mode_ == 2) { pulse[i] = fresh_[i]; fresh_[i] = false; }
                else if (now < until_[i]) { out[i] = std::max(out[i], level_[i]); wake = std::min(wake, until_[i]); }
            }
            news_ = false; bool send = dirty_ || out[0] != sent[0] || out[1] != sent[1]; dirty_ = false;
            g.unlock();
            if (send && (out[0] || out[1] || sent[0] || sent[1])) x_.Set(out[0], out[1]);
            sent[0] = out[0]; sent[1] = out[1];
            for (int i = 0; i < 2; i++) if (pulse[i] && onPulse) onPulse(i == 1);
            g.lock();
            now = GetTickCount64(); if (!dirty_ && !news_ && !stop_ && wake > now) cv_.wait_for(g, std::chrono::milliseconds(wake - now));
        }
        g.unlock(); if (sent[0] || sent[1]) x_.Set(0, 0); g.lock();
    }
    XInputRumble x_; std::mutex m_; std::condition_variable cv_; std::thread th_; bool stop_ = false, dirty_ = false, news_ = false; int mode_ = 0;
    uint16_t base_[2] = {0, 0}, level_[2] = {0, 0}; uint64_t until_[2] = {0, 0}, next_[2] = {0, 0}; bool fresh_[2] = {false, false};
};

} // namespace onepad
