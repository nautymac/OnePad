// OnePad - the controller's lights as a Windows lighting device (HID LampArray): Settings > Personalization > Dynamic Lighting, and apps
// that use Windows.Devices.Lights, can then set them. A second virtual USB device next to the Steam Deck persona, which stays untouched.
// It has a single lamp: the controller shows one colour on both sticks, whichever half it was written to (checked on a real 3D One).
//
// The report descriptor and the report layout follow Microsoft's ArduinoHidForWindows (https://github.com/microsoft/ArduinoHidForWindows),
// MIT License, Copyright (c) Microsoft Corporation. Full notice: THIRD-PARTY-NOTICES.txt.
#pragma once
#include "common.h"
#include "deck.h"
#include "usbip.h"
#include "vendor.h"
#include <condition_variable>
#include <thread>

namespace onepad {

class LampArray {
public:
    // Colour to show; null = nobody controls the light any more: back to the controller's own. Called on a worker thread.
    std::function<void(const Rgb*)> onColor;
    ~LampArray() { Stop(); }

    UsbDeviceModel Model() {
        next_ = shown_ = last_ = Rgb{0, 0, 0}; own_ = lastOwn_ = true; written_ = false;
        UsbDeviceModel m;
        m.deviceDesc = HexBytes("1201000200000040c016d927000101020301");   // VID 16C0, PID 27D9: see Serial()
        auto rd = HexBytes(
            "05590901a10185010902a1020903150027ffff000095017510b1030904090509060907090827ffffff7f95057520b103c085020920a102092127ffff000095017510b102c085030922a102"
            "0921b1020923092409250927092627ffffff7f95057520b10209280929092a092b092c092d26ff0095067508b102c085040950a102090325089501b10209552501b102092127ffff000095"
            "087510b1020951095209530954095109520953095409510952095309540951095209530954095109520953095409510952095309540951095209530954095109520953095426ff00952075"
            "08b102c085050960a102095525019501b1020961096227ffff000095027510b102095109520953095426ff0095047508b102c085060970a102097125019501b102c0c0");
        m.configDesc = HexBytes("0902220001010080320904000001030000000921110100012200000705810308000a");
        m.configDesc[25] = (uint8_t)rd.size(); m.configDesc[26] = (uint8_t)(rd.size() >> 8);
        m.reportDescs = {rd};
        m.strings = {L"OnePad", Name(), Serial()};   // with a serial number Windows remembers the chosen colour on whichever hub port it lands
        m.numInterfaces = 1; m.ifaces = {{3, 0, 0}};
        m.interruptInEp = 0; m.frameIntervalMs = 1000;   // it never sends input reports: requests for them just stay pending
        m.onSetReport = [this](uint8_t, uint8_t type, uint8_t id, const uint8_t* d, int n) { return SetReport(type, id, d, n); };
        m.onGetReport = [this](uint8_t, uint8_t type, uint8_t id, std::vector<uint8_t>& out) { return GetReport(type, id, out); };
        return m;
    }
    static const wchar_t* Name() { return L"3D One Controllers"; }
    // 16C0:27D9 is one of Objective Development's free ids for shared use, for HID devices other than mice, keyboards and joysticks
    // (https://github.com/obdev/v-usb, usbdrv/USB-IDs-for-free.txt). Many different devices have it, so the serial number tells them apart:
    // it has to start with a domain or e-mail address owned by whoever distributes the program, and a colon, and OnePad has to look for that
    // whenever it looks for its own device.
    static const wchar_t* Serial() { return L"stereopticon.org:OnePad-3D-One-lights"; }
    static std::wstring HidId() { return L"HID\\VID_16C0&PID_27D9"; }                          // Windows' id of the lamp array ...
    static std::wstring UsbId() { return std::wstring(L"USB\\VID_16C0&PID_27D9\\") + Serial(); }   // ... and of the USB device it belongs to
    void Start() { if (worker_.joinable()) return; stop_ = false; worker_ = std::thread([this] { Worker(); }); }
    void Stop() { { std::lock_guard<std::mutex> g(m_); stop_ = true; } cv_.notify_all(); if (worker_.joinable()) worker_.join(); }
    bool Controlled() { std::lock_guard<std::mutex> g(m_); return !own_; }                         // Windows (or an app) is setting colours
    void Released() { std::lock_guard<std::mutex> g(m_); if (!own_) { own_ = true; Touch(); } }   // the device was unplugged
    void Hold(bool on) { std::lock_guard<std::mutex> g(m_); hold_ = on; cv_.notify_all(); }       // on: colours are remembered but not shown yet
    void Again() { std::lock_guard<std::mutex> g(m_); written_ = false; }                          // the controller came back

private:
    // It is not known whether the controller keeps every colour in its flash memory, which wears out. So only a colour that has stood still
    // this long is written: steady colours work, for animated ones the app uses the controller's own effects.
    static const int kSteadyMs = 1500;

    static void P16(std::vector<uint8_t>& v, uint32_t x) { v.push_back((uint8_t)x); v.push_back((uint8_t)(x >> 8)); }
    static void P32(std::vector<uint8_t>& v, uint32_t x) { P16(v, x); P16(v, x >> 16); }
    static int U16(const uint8_t* p) { return p[0] | (p[1] << 8); }
    void Touch() { changed_ = GetTickCount64(); cv_.notify_all(); }

    bool GetReport(uint8_t type, uint8_t id, std::vector<uint8_t>& out) {
        if (type != 3) return false;
        std::lock_guard<std::mutex> g(m_);
        out.assign(1, id);
        if (id == 1) {   // LampArrayAttributes: count, bounding box in micrometres, kind 3 = game controller, minimum update interval in microseconds
            P16(out, 1); P32(out, kWidth); P32(out, kHeight); P32(out, kDepth); P32(out, 3); P32(out, 100000); return true;
        }
        if (id == 3) {   // LampAttributesResponse of lamp 0, in the middle of the box
            P16(out, 0); P32(out, kWidth / 2); P32(out, kHeight / 2); P32(out, 0);
            P32(out, 100000); P32(out, 2);                                                                      // latency, purpose: accent
            for (uint8_t v : {0xFF, 0xFF, 0xFF, 0x01, 0x01, 0x00}) out.push_back(v);                             // levels R G B intensity, programmable, no key
            return true;
        }
        return false;
    }
    int SetReport(uint8_t type, uint8_t id, const uint8_t* d, int n) {
        if (type != 3) return 0;
        if (n < 1 || d[0] != id) return -32;
        std::lock_guard<std::mutex> g(m_);
        if (id == 2 && n >= 3) return 0;   // LampAttributesRequest: there is only lamp 0
        if (id == 4 && n >= 51) { for (int k = 0; k < std::min<int>(d[1], 8); k++) if (!U16(d + 3 + 2 * k)) Put(d + 19 + 4 * k); if (d[2] & 1) Commit(); return 0; }
        if (id == 5 && n >= 10) { if (!U16(d + 2)) Put(d + 6); if (d[1] & 1) Commit(); return 0; }
        if (id == 6 && n >= 2) { bool own = d[1] != 0; if (own != own_) { own_ = own; LOGI("lights: %s", own ? "released by Windows" : "controlled by Windows"); Touch(); } return 0; }
        return -32;
    }
    void Put(const uint8_t* c) { next_ = Rgb{c[0], c[1], c[2]}; }
    void Commit() { if (!(next_ == shown_)) { shown_ = next_; Touch(); } }

    void Worker() {
        std::unique_lock<std::mutex> g(m_);
        while (!stop_) {
            uint64_t now = GetTickCount64(); bool due = hold_ ? false : !written_ ? !own_ : own_ != lastOwn_ || (!own_ && !(shown_ == last_));
            if (!due) { cv_.wait_for(g, std::chrono::milliseconds(1000)); continue; }
            if (now < changed_ + kSteadyMs) { cv_.wait_for(g, std::chrono::milliseconds(changed_ + kSteadyMs - now)); continue; }
            Rgb c = last_ = shown_; bool own = lastOwn_ = own_; written_ = true;
            g.unlock(); if (onColor) onColor(own ? nullptr : &c); g.lock();
        }
    }

    static const int kWidth = 276000, kHeight = 132000, kDepth = 24000;
    std::mutex m_; std::condition_variable cv_; std::thread worker_; bool stop_ = false;
    Rgb next_{0, 0, 0}, shown_{0, 0, 0}, last_{0, 0, 0}; bool own_ = true, lastOwn_ = true, written_ = false, hold_ = false; uint64_t changed_ = 0;
};

} // namespace onepad
