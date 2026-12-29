// sdl-launch: starts a program with SDL's Steam Deck driver and its Windows.Gaming.Input driver switched off, for that program only.
// Why: SDL2/SDL3 apps (Azahar, Dolphin, ...) can deadlock at startup when they open OnePad's virtual Steam Deck
// with their own hidapi Steam Deck driver (WGI + hidapi + SDL joystick lock race). Per-app env var avoids it
// without touching Steam, which must keep seeing the Deck persona.
//   sdl-launch.exe "D:\Dolphin\Dolphin.exe" [arguments]                       shortcut, or drop the program onto sdl-launch.exe
//   "C:\Program Files\OnePad\bin\sdl-launch.exe" %command%                    Steam > game > Properties > Launch Options
//   azahar-launch.exe [arguments]                                             a copy named <x>-launch.exe next to <x>.exe starts that one
// Build: clang++ -std=c++17 -O1 -static -mwindows -o sdl-launch.exe sdl-launch.cpp -lshell32
#include <windows.h>
#include <shellapi.h>
#include <string>

static bool IsFile(const std::wstring& p) { DWORD a = GetFileAttributesW(p.c_str()); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static std::wstring DirOf(const std::wstring& p) { size_t s = p.find_last_of(L"\\/"); return s == std::wstring::npos ? L"" : p.substr(0, s); }

// The command line behind our own name, as it was typed: passed on unchanged, so quotes in it stay intact.
static std::wstring Args() {
    const wchar_t* p = GetCommandLineW(); bool quoted = false;
    for (; *p && (quoted || (*p != L' ' && *p != L'\t')); p++) if (*p == L'"') quoted = !quoted;
    while (*p == L' ' || *p == L'\t') p++;
    return p;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    wchar_t self[MAX_PATH]; GetModuleFileNameW(nullptr, self, MAX_PATH);
    std::wstring args = Args(), dir = DirOf(self), name = std::wstring(self).substr(dir.size() + 1), exe, cmd, startDir;
    size_t cut = name.size() > 11 ? name.size() - 11 : 0;   // "-launch.exe"
    if (cut && _wcsicmp(name.c_str() + cut, L"-launch.exe") == 0 && _wcsicmp(name.c_str(), L"sdl-launch.exe") != 0) {
        exe = dir + L"\\" + name.substr(0, cut) + L".exe"; cmd = L"\"" + exe + L"\" " + args; startDir = dir;
    } else {
        int argc = 0; LPWSTR* argv = args.empty() ? nullptr : CommandLineToArgvW(args.c_str(), &argc);
        exe = argc ? argv[0] : L""; cmd = args; if (argv) LocalFree(argv);
        wchar_t cwd[MAX_PATH] = L""; GetCurrentDirectoryW(MAX_PATH, cwd);
        if (_wcsicmp(cwd, dir.c_str()) == 0 || !*cwd) startDir = DirOf(exe);   // nobody chose a folder: the program's own. Steam does choose one
        if (exe.empty()) {
            MessageBoxW(nullptr, (L"SDL을 쓰는 에뮬레이터나 게임이 OnePad와 함께 시작할 때 멈추면 이것으로 실행하세요.\n프로그램의 .exe를 이 파일 위에 끌어다 놓거나, Steam의 시작 옵션에 다음을 넣습니다:\n\n"
                                 L"Starts an emulator or game that hangs at start while OnePad is running.\nDrop its .exe onto this file, or put this into the game's Launch Options in Steam:\n\n"
                                 L"\"" + std::wstring(self) + L"\" %command%").c_str(), L"sdl-launch", MB_ICONINFORMATION);
            return 1;
        }
    }
    SetEnvironmentVariableW(L"SDL_JOYSTICK_HIDAPI_STEAMDECK", L"0");   // no SDL<->OnePad Deck persona fight
    SetEnvironmentVariableW(L"SDL_JOYSTICK_WGI", L"0");               // SDL WGI init deadlocks (inputhost CoreMessaging) under Steam overlay hooks; XInput/DirectInput remain
    STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (!IsFile(exe) || !CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, startDir.empty() ? nullptr : startDir.c_str(), &si, &pi)) {
        MessageBoxW(nullptr, (L"실행 실패 / could not be started:\n" + exe).c_str(), name.c_str(), MB_ICONERROR);
        return 1;
    }
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return 0;
}
