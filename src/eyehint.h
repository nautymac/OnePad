// OnePad - the small green/orange dot AstraDepth3D shows at the top of the screen in 3D mode (are the eyes in the right place?).
// It is a window of its own, so it can be hidden from outside; AstraDepth3D itself is not touched. In position (green) the window has no
// text, out of position (orange) it says what is wrong: that is how "only when something is wrong" is told apart. One case is orange without
// text: no eyes in the camera picture. For that one the eye tracker is asked for the position it has (it is shared; nothing is started or stopped).
#pragma once
#include "common.h"
#include <atomic>
#include <oleauto.h>
#include <thread>
#include <uiautomation.h>

namespace onepad {

// AstraDepth3D's eye tracker (eyetracking\FaceTrackingManagerService.dll), as far as it is needed here. Position in metres, z <= 0: no eyes found.
struct ISimpleFaceTracking : public IDispatch {
    virtual HRESULT STDMETHODCALLTYPE Open() = 0;
    virtual HRESULT STDMETHODCALLTYPE Unused1() = 0; virtual HRESULT STDMETHODCALLTYPE Unused2() = 0; virtual HRESULT STDMETHODCALLTYPE Unused3() = 0;
    virtual HRESULT STDMETHODCALLTYPE Close() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPosition(float* x, float* y, float* z, float* left, float* right) = 0;
};

class EyeHint {
public:
    enum Mode { Always = 0, Problems = 1, Never = 2 };
    ~EyeHint() { Stop(); }
    static Mode FromString(const std::string& s) { return s == "problems" ? Problems : s == "never" ? Never : Always; }
    void SetMode(Mode m) { mode_ = m; if (m != Always && !th_.joinable()) { stop_ = false; th_ = std::thread([this] { Run(); }); } }
    void Stop() { stop_ = true; if (th_.joinable()) th_.join(); }
private:
    static HWND Find() { return FindWindowW(nullptr, L"yl_3d_FaceTrackingNotification"); }
    // Text of the window: 1 = has text, 0 = none, -1 = could not be read.
    static int Text(IUIAutomation* ui, HWND w, std::wstring& out) {
        out.clear(); if (!ui) return -1;
        IUIAutomationElement *root = nullptr, *el = nullptr; IUIAutomationCondition* c = nullptr; int r = -1;
        VARIANT v; VariantInit(&v); v.vt = VT_I4; v.lVal = UIA_TextControlTypeId;
        if (SUCCEEDED(ui->ElementFromHandle(w, &root)) && root && SUCCEEDED(ui->CreatePropertyCondition(UIA_ControlTypePropertyId, v, &c)) && c
            && SUCCEEDED(root->FindFirst(TreeScope_Descendants, c, &el))) {
            r = 0; BSTR s = nullptr; if (el && SUCCEEDED(el->get_CurrentName(&s)) && s) { out = s; SysFreeString(s); }
            for (wchar_t ch : out) if (ch != L' ') r = 1;
        }
        if (el) el->Release(); if (c) c->Release(); if (root) root->Release(); return r;
    }
    static ISimpleFaceTracking* Tracker() {
        static const GUID clsid = {0xd98a272f, 0xde1c, 0x4e73, {0xa1, 0xd0, 0xa9, 0x3a, 0x8f, 0x06, 0x8b, 0x4b}}, iid = {0xe26ee08a, 0xbcf1, 0x49f8, {0xb0, 0x1f, 0x00, 0x44, 0xd2, 0x89, 0x7f, 0x28}};
        ISimpleFaceTracking* t = nullptr; HRESULT hr = CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid, (void**)&t);
        LOGI("3D dot: eye tracker %s (0x%08lx)", SUCCEEDED(hr) ? "answers" : "not available", (unsigned long)hr); return SUCCEEDED(hr) ? t : nullptr;
    }
    static bool NoEyes(ISimpleFaceTracking* t) { float x = 0, y = 0, z = 1, l = 0, r = 0; return t && SUCCEEDED(t->GetPosition(&x, &y, &z, &l, &r)) && z <= 0; }
    void Run() {   // a thread of its own: these calls wait for AstraDepth3D's window thread
        CoInitializeEx(nullptr, COINIT_MULTITHREADED); IUIAutomation* ui = nullptr;
        static const GUID clsid = {0xff48dba4, 0x60ef, 0x4201, {0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e}}, iid = {0x30cbe57d, 0xd9d0, 0x452a, {0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee}};
        HRESULT hr = CoCreateInstance(clsid, nullptr, CLSCTX_INPROC_SERVER, iid, (void**)&ui); if (FAILED(hr)) LOGW("3D dot: UI Automation not available (0x%08lx)", (unsigned long)hr);
        ISimpleFaceTracking* tracker = nullptr; bool asked = false; HWND hidden = nullptr; int last = -2; std::wstring text; int okFor = 0;
        while (!stop_) {
            HWND w = Find(); Mode m = (Mode)mode_.load(); bool hide = false;
            if (w && m == Never) hide = true;
            else if (w && m == Problems) {
                int t = Text(ui, w, text);
                if (t == 0) { if (!asked) { asked = true; tracker = Tracker(); } if (NoEyes(tracker)) { t = 1; text = L"no eyes in the camera picture"; } }
                if (t != last && changes_++ < 40) LOGI("3D dot: %s", t < 0 ? "text could not be read, shown" : t ? ("out of position: " + Narrow(text)).c_str() : "in position"); last = t;
                okFor = t == 0 ? okFor + 1 : 0; hide = okFor >= 2;   // a moment of green first, so it does not flicker at the edge
            }
            if (w && hide && IsWindowVisible(w)) { ShowWindow(w, SW_HIDE); if (hidden != w) LOGI("3D dot: hidden (%s)", m == Never ? "never show" : "in position"); hidden = w; }
            else if (w && !hide && hidden == w) { ShowWindow(w, SW_SHOWNOACTIVATE); if (m == Always) hidden = nullptr; }
            if (!w) { hidden = nullptr; last = -2; okFor = 0; }
            if (!w || m != Problems) { if (tracker) { tracker->Release(); tracker = nullptr; } asked = false; }   // 3D is off or it is not needed
            for (int i = 0; i < (w && m == Problems ? 2 : 5) && !stop_; i++) Sleep(100);
        }
        if (hidden && IsWindow(hidden)) ShowWindow(hidden, SW_SHOWNOACTIVATE);   // as AstraDepth3D left it
        if (tracker) tracker->Release(); if (ui) ui->Release(); CoUninitialize();
    }
    std::thread th_; std::atomic<bool> stop_{false}; std::atomic<int> mode_{0}; int changes_ = 0;
};

} // namespace onepad
