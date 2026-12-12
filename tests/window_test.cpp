#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <cstdint>
using namespace std;
void check(bool ok, const char* s) {
    if (!ok) {
        throw runtime_error(s);
    }
}
void pump(unsigned ms) {
    ULONGLONG t = GetTickCount64();
    do {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        Sleep(3);
    } while (GetTickCount64() - t < ms);
}
wstring path, desk;
struct Run {
    PROCESS_INFORMATION pi = {};
    ULONGLONG t = 0;
    HWND w = nullptr;
    Run(wstring flags) {
        STARTUPINFO si = {};
        si.cb = sizeof(si);
        si.lpDesktop = desk.data();
        wstring command = L"\"" + path + L"\" " + flags;
        t = GetTickCount64();
        check(CreateProcess(path.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                            nullptr, &si, &pi) != 0,
              "start failed");
        CloseHandle(pi.hThread);
    }
    bool live() {
        return WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT;
    }
    void waitWindow(HWND parent, const wchar_t* name) {
        do {
            pump(8);
            HWND h = nullptr;
            while ((h = FindWindowEx(parent, h, name, nullptr))) {
                DWORD p = 0;
                GetWindowThreadProcessId(h, &p);
                if (p == pi.dwProcessId && IsWindowVisible(h)) {
                    w = h;
                    return;
                }
            }
        } while (live() && GetTickCount64() - t < 2600);
        check(false, "missing visible window for requested mode");
    }
    void expectExit() {
        for (int i = 0; i < 100 && live(); i++) {
            pump(10);
        }
        DWORD code = 1;
        GetExitCodeProcess(pi.hProcess, &code);
        check(code == 0, "did not exit normally");
    }
    ~Run() {
        DWORD windowPid = 0;
        if (w) {
            GetWindowThreadProcessId(w, &windowPid);
        }
        if (live() && w && windowPid == pi.dwProcessId) {
            PostMessage(w, WM_CLOSE, 0, 0);
        }
        if (WaitForSingleObject(pi.hProcess, 350) == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 17);
        }
        CloseHandle(pi.hProcess);
    }
};
vector<DWORD> picture(HWND w, int width, int height) {
    RECT r = {};
    GetClientRect(w, &r);
    check(r.right == width && r.bottom == height, "wrong client size");
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO b = {};
    b.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    b.bmiHeader.biWidth = width;
    b.bmiHeader.biHeight = -height;
    b.bmiHeader.biPlanes = 1;
    b.bmiHeader.biBitCount = 32;
    DWORD* ptr = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &b, DIB_RGB_COLORS, (void**)&ptr, nullptr, 0);
    check(ptr != nullptr, "DIB creation");
    auto old = SelectObject(dc, bmp);
    const bool painted = PrintWindow(w, dc, PW_CLIENTONLY) != 0;
    GdiFlush();
    vector<DWORD> rgb(ptr, ptr + width * height);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    check(painted, "window print failed");
    return rgb;
}
void validate(const vector<DWORD>& img, int width, int height, bool claude = false) {
    int amber = 0, cold = 0, copper = 0;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            if (y < height / 3 || y >= height * 2 / 3 ||
                (x > width * 38 / 100 && x < width * 40 / 100)) {
                check((img[y * width + x] & 0xffffff) == 0, "background is not RGB zero");
            }
        }
    }
    puts("  Pure black background confirmed");
    if (width == 1920 && height == 1080) {
        int first = height;
        for (int y = 0; y < height && first == height; ++y) {
            for (int x = 0; x < 720; ++x) {
                if (((img[y * width + x] >> 16) & 255) > 90) {
                    first = y;
                    break;
                }
            }
        }
        printf("  Left hand anchor: y=%d\n", first);
        check(first == 468, "whole image moved vertically");
    }
    for (int y = height * 3 / 8; y < height * 5 / 8; y++) {
        for (int x = 0; x < width; x++) {
            DWORD p = img[y * width + x];
            int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
            if (x < width / 3 && r > 84 && r > b + 20) {
                amber++;
            }
            if (x > width * 42 / 100 && x < width * 58 / 100 && r > 90) {
                if (b + 22 >= r && g > 80) {
                    cold++;
                } else if (r > b + 28 && r > g + 10) {
                    copper++;
                }
            }
        }
    }
    printf("  lit amber/silver/copper pixels: %d / %d / %d\n", amber, cold, copper);
    check(amber > width * height / 400, "hand missing");
    const int limit = width * height / 600;
    check(claude ? copper > limit && cold < limit / 8 : cold > limit && copper < limit / 8,
          "wrong or missing emblem");
}
PROCESS_MEMORY_COUNTERS_EX memory(HANDLE p) {
    PROCESS_MEMORY_COUNTERS_EX m = {};
    m.cb = sizeof(m);
    check(GetProcessMemoryInfo(p, (PROCESS_MEMORY_COUNTERS*)&m, sizeof(m)) != 0, "memory read");
    return m;
}
void mainTest(bool longTest, bool solo) {
    auto w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    check(GetSystemMetrics(SM_CMONITORS) == 1 && w * 9 == h * 16,
          "Desktop validation requires one 16:9 display");
    {
        Run r(solo ? L"/claude" : L"/s");
        r.waitWindow(nullptr, L"GPTClaudeHand.Canvas");
        auto img = picture(r.w, w, h);
        auto dt = GetTickCount64() - r.t;
        validate(img, w, h, solo);
        printf("Full-screen: %d x %d. First paint %llu ms, PID %lu.\n", w, h, dt, r.pi.dwProcessId);
        check(dt < 1000, "too slow");
        auto a = memory(r.pi.hProcess);
        pump(1080);
        auto moved = picture(r.w, w, h);
        validate(moved, w, h, solo);
        check(img != moved, "frame not animated");
        if (longTest) {
            const auto start = r.t + dt;
            for (const unsigned ms : {10200u, 19750u, 20200u, 20900u, 30200u, 39750u, 40200u}) {
                while (GetTickCount64() < start + ms) {
                    pump(8);
                }
                const bool orange = solo || (ms >= 20000 && ms < 40000);
                auto current = picture(r.w, w, h);
                const auto t = GetTickCount64() - start;
                printf("  %llu ms, expected %s\n", t, orange ? "Claude" : "GPT");
                check(t < ms + 160, "sampling stalled");
                validate(current, w, h, orange);
                check(current != moved, "motion stopped");
                moved.swap(current);
            }
            puts(solo ? "Claude alone across cue and wrap: OK" : "20 s GPT -> 20 s Claude -> GPT: OK");
        }
        auto b = memory(r.pi.hProcess);
        printf("Private %zu -> %zu bytes; working set %zu bytes.\n", a.PrivateUsage, b.PrivateUsage,
               b.WorkingSetSize);
        check(b.PrivateUsage < 40 * 1024 * 1024 && b.WorkingSetSize < 48 * 1024 * 1024,
              "footprint");
        PostMessage(r.w, WM_KEYDOWN, VK_ESCAPE, 1);
        r.expectExit();
        puts("Keyboard dismiss: OK");
    }
    {
        Run r(L"/S");
        r.waitWindow(nullptr, L"GPTClaudeHand.Canvas");
        pump(370);
        PostMessage(r.w, WM_MOUSEMOVE, 0, MAKELPARAM(12, 53));
        PostMessage(r.w, WM_MOUSEMOVE, 0, MAKELPARAM(100, 96));
        r.expectExit();
        puts("Mouse dismiss: OK");
    }
    {
        HWND host =
            CreateWindow(L"Static", L"Private preview test", WS_POPUP | WS_VISIBLE, 100, 100, 320,
                         180, nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
        check(host != nullptr, "preview host");
        Run r(L"/p " + to_wstring(reinterpret_cast<UINT_PTR>(host)));
        r.waitWindow(host, L"GPTClaudeHand.Canvas");
        auto a = picture(r.w, 320, 180);
        validate(a, 320, 180);
        pump(490);
        auto b = picture(r.w, 320, 180);
        check(a != b, "preview not moving");
        DestroyWindow(host);
        r.expectExit();
        puts("Preview motion, shutdown: OK");
    }
    {
        Run r(L"/c");
        r.waitWindow(nullptr, L"#32770");
        HWND button = FindWindowEx(r.w, nullptr, L"Button", nullptr);
        check(button && !FindWindowEx(r.w, button, L"Button", nullptr),
              "expected a single dismissal button");
        check(PostMessage(button, BM_CLICK, 0, 0) != 0, "button press failed");
        r.expectExit();
        puts("Settings: OK");
    }
    {
        Run r(L"/p:0");
        r.expectExit();
        puts("No preview host: OK");
    }
}
int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (argc < 2) {
        return 2;
    }
    wchar_t file[MAX_PATH] = {};
    auto size = GetFullPathName(argv[1], MAX_PATH, file, nullptr);
    if (size == 0 || size >= MAX_PATH) {
        return 2;
    }
    path = file;
    desk = L"GPTClaudeHandProof_" + to_wstring(GetCurrentProcessId());
    auto prior = GetThreadDesktop(GetCurrentThreadId());
    auto local = CreateDesktop(desk.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!local || !SetThreadDesktop(local)) {
        printf("Test desktop failure: %lu\n", GetLastError());
        return 2;
    }
    int code = 0;
    try {
        WIN32_FILE_ATTRIBUTE_DATA fd = {};
        check(GetFileAttributesEx(path.c_str(), GetFileExInfoStandard, &fd) != 0,
              "No playable .scr for this loop");
        check(fd.nFileSizeHigh == 0 && fd.nFileSizeLow < 6 * 1024 * 1024, ".scr too large");
        printf("Private, unswitched desktop test, file size %lu bytes.\n", fd.nFileSizeLow);
        mainTest(argc >= 3 && wstring(argv[2]) != L"quick", argc >= 4 && wstring(argv[3]) == L"solo");
        puts("PASS");
    } catch (const exception& e) {
        printf("FAIL: %s (%lu)\n", e.what(), GetLastError());
        code = 1;
    }
    SetThreadDesktop(prior);
    CloseDesktop(local);
    return code;
}
