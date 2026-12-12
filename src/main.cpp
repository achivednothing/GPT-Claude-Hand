// GPTClaudeHand: fixed-rate, embedded ASCII film. No external files or decoders.
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>

namespace {
constexpr int W = 1920, H = 1080, C = 320, R = 120, FPS = 30;
constexpr int Turn = FPS * 10, N = Turn * 2;
// Two ten-second clips are stored once each; play both twice per 40-second cycle.
constexpr int frameIndex(ULONGLONG elapsedFrames, bool claudeOnly = false) {
    const bool orange = claudeOnly || ((elapsedFrames / (20 * FPS)) % 2 != 0);
    return (orange ? Turn : 0) + int(elapsedFrames % Turn);
}
static_assert(frameIndex(0, true) == 300 && frameIndex(599, true) == 599 &&
              frameIndex(600, true) == 300 && frameIndex(1200, true) == 300);
static_assert(frameIndex(0) == 0 && frameIndex(299) == 299 && frameIndex(300) == 0);
static_assert(frameIndex(599) == 299 && frameIndex(600) == 300 && frameIndex(899) == 599);
static_assert(frameIndex(900) == 300 && frameIndex(1199) == 599 && frameIndex(1200) == 0);
constexpr auto cls = L"GPTClaudeHand.Canvas";
constexpr auto title = L"GPT & Claude Hand";
struct Movie {
    const DWORD *ink = nullptr, *frames[N] = {};
    DWORD pixels[H][W] = {};
    int last = 0;
    bool claudeOnly = false;
    BITMAPINFO info = {};
    bool open(HINSTANCE app) {
        last = -1;
        auto res = FindResource(app, MAKEINTRESOURCE(101), RT_RCDATA);
        if (!res) {
            return false;
        }
        auto block = LoadResource(app, res);
        if (!block) {
            return false;
        }
        auto data = static_cast<const DWORD*>(LockResource(block));
        const DWORD bytes = SizeofResource(app, res);
        if (bytes % sizeof(DWORD)) {
            return false;
        }
        size_t words = bytes / sizeof(DWORD);
        if (!data || words < 3 || data[0] != 0x31594c47 || data[1] == 0 || data[1] > 65535 ||
            data[2] != N) {
            return false;
        }
        size_t p = 3 + data[1] * 54u;
        ink = data + 3;
        for (int i = 0; i < N; i++) {
            if (p >= words || data[p] > R * C || (i % Turn == 0 && data[p] != R * C) ||
                p + 1 + data[p] > words) {
                return false;
            }
            frames[i] = data + p;
            DWORD changes = data[p++];
            for (DWORD j = 0; j < changes; j++, p++) {
                if (LOWORD(data[p]) >= R * C || HIWORD(data[p]) >= data[1]) {
                    return false;
                }
                if (j && LOWORD(data[p]) <= LOWORD(data[p - 1])) {
                    return false;
                }
            }
        }
        auto& b = info.bmiHeader;
        b.biSize = sizeof(b);
        b.biWidth = W;
        b.biHeight = -H;
        b.biPlanes = 1;
        b.biBitCount = 32;
        b.biCompression = BI_RGB;
        return p == words;
    }
    // Deltas depend on all preceding frames. Replay from the keyframe on wrap.
    void seek(ULONGLONG f) {
        const int target = frameIndex(f, claudeOnly);
        const int key = target - target % Turn;
        if (last < key || target < last) {
            last = key - 1;
        }
        while (last != target) {
            auto ptr = frames[++last];
            DWORD count = *ptr++;
            for (DWORD k = 0; k < count; k++) {
                auto record = *ptr++;
                int tile = LOWORD(record), x = (tile % C) * 6, y = (tile / C) * 9;
                const DWORD* glyph = ink + HIWORD(record) * 54;
                for (int j = 0; j < 9; j++) {
                    std::memcpy(&pixels[y + j][x], glyph + 6 * j, 6 * sizeof(DWORD));
                }
            }
        }
    }
    void paint(HDC dc, const RECT& box) {
        auto w = box.right - box.left, h = box.bottom - box.top;
        if (w <= 0 || h <= 0) {
            return;
        }
        if (w == W && h == H) {
            SetDIBitsToDevice(dc, box.left, box.top, W, H, 0, 0, 0, H, pixels, &info,
                              DIB_RGB_COLORS);
        } else {
            const double scale = std::min(double(w) / W, double(h) / H);
            int tw = int(W * scale + .5), th = int(H * scale + .5);
            int x = box.left + (w - tw) / 2, y = box.top + (h - th) / 2;
            SetStretchBltMode(dc, HALFTONE);
            SetBrushOrgEx(dc, 0, 0, nullptr);
            StretchDIBits(dc, x, y, tw, th, 0, 0, W, H, pixels, &info, DIB_RGB_COLORS, SRCCOPY);
            RECT bars[] = {{box.left, box.top, x, box.bottom},
                           {x + tw, box.top, box.right, box.bottom},
                           {x, box.top, x + tw, y},
                           {x, y + th, x + tw, box.bottom}};
            for (auto& bar : bars) {
                if (!IsRectEmpty(&bar)) {
                    FillRect(dc, &bar, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
                }
            }
        }
    }
} film;

bool preview = false, tracking = false;
POINT origin = {};
HWND parentWindow = nullptr;
RECT regions[32] = {};
int screens = 0;
BOOL CALLBACK screen(HMONITOR, HDC, LPRECT rect, LPARAM) {
    if (screens >= 32) {
        return FALSE;
    }
    regions[screens] = *rect;
    OffsetRect(&regions[screens], -GetSystemMetrics(SM_XVIRTUALSCREEN),
               -GetSystemMetrics(SM_YVIRTUALSCREEN));
    ++screens;
    return TRUE;
}
void draw(HWND hw, HDC dc) {
    if (preview || screens == 0) {
        RECT rc = {};
        GetClientRect(hw, &rc);
        film.paint(dc, rc);
        return;
    }
    for (int i = 0; i < screens; i++) {
        int state = SaveDC(dc);
        if (!state) {
            continue;
        }
        IntersectClipRect(dc, regions[i].left, regions[i].top, regions[i].right, regions[i].bottom);
        film.paint(dc, regions[i]);
        RestoreDC(dc, state);
    }
}
LRESULT CALLBACK Wnd(HWND hw, UINT msg, WPARAM wp, LPARAM lp) {
    if (!preview) {
        switch (msg) {
        case WM_SETCURSOR:
            SetCursor(nullptr);
            return TRUE;
        case WM_MOUSEMOVE: {
            POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            if (!tracking) {
                origin = p;
                tracking = true;
            }
            if (std::abs(p.x - origin.x) > 3 || std::abs(p.y - origin.y) > 3) {
                DestroyWindow(hw);
            }
            return 0;
        }
        case WM_ACTIVATEAPP:
            if (!wp) {
                PostMessage(hw, WM_CLOSE, 0, 0);
            }
            break;
        case WM_SYSKEYDOWN:
        case WM_KEYDOWN:
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_XBUTTONDOWN:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        case WM_POINTERDOWN:
        case WM_DISPLAYCHANGE:
            DestroyWindow(hw);
            return 0;
        case WM_SYSCOMMAND:
            if ((wp & 0xfff0) == SC_SCREENSAVE) {
                return 0;
            }
            break;
        }
    }
    switch (msg) {
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PRINTCLIENT:
        draw(hw, reinterpret_cast<HDC>(wp));
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps = {};
        HDC dc = BeginPaint(hw, &ps);
        draw(hw, dc);
        EndPaint(hw, &ps);
        return 0;
    }
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hw, msg, wp, lp);
}
int play(HWND win) {
    LARGE_INTEGER freq = {}, start = {}, now = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start);
    HANDLE clock = CreateWaitableTimerEx(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                         TIMER_MODIFY_STATE | SYNCHRONIZE);
    if (!clock) {
        clock = CreateWaitableTimer(nullptr, FALSE, nullptr);
    }
    if (!clock) {
        return 1;
    }
    ULONGLONG shown = 0;
    while (IsWindow(win)) {
        MSG msg = {};
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                CloseHandle(clock);
                return 0;
            }
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        if (!IsWindow(win) || (preview && !IsWindow(parentWindow))) {
            break;
        }
        QueryPerformanceCounter(&now);
        const LONGLONG ticks = now.QuadPart - start.QuadPart;
        ULONGLONG n = ULONGLONG(ticks * FPS / freq.QuadPart);
        if (n != shown) {
            shown = n;
            film.seek(n);
            InvalidateRect(win, nullptr, FALSE);
            UpdateWindow(win);
        }
        auto next = LONGLONG((shown + 1) * freq.QuadPart / FPS);
        QueryPerformanceCounter(&now);
        LARGE_INTEGER due = {};
        due.QuadPart = -std::max<LONGLONG>(1, (next - (now.QuadPart - start.QuadPart)) * 10000000 /
                                                  freq.QuadPart);
        if (!SetWaitableTimer(clock, &due, 0, nullptr, nullptr, FALSE)) {
            CloseHandle(clock);
            return 1;
        }
        if (MsgWaitForMultipleObjectsEx(1, &clock, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) ==
            WAIT_FAILED) {
            CloseHandle(clock);
            return 1;
        }
    }
    CloseHandle(clock);
    return 0;
}
} // namespace

int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR args, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    while (iswspace(*args)) {
        ++args;
    }
    if (*args == L'/' || *args == L'-') {
        ++args;
    }
    film.claudeOnly = _wcsicmp(args, L"claude") == 0;
    if (film.claudeOnly) {
        args += 6;
    }
    wint_t mode = film.claudeOnly ? L's' : (*args ? towlower(*args++) : L'c');
    while (*args == L':' || iswspace(*args)) {
        ++args;
    }
    wchar_t* end = nullptr;
    auto value = _wcstoui64(args, &end, 10);
    if (*end || value == UINT64_MAX) {
        return 0;
    }
    HWND handle = reinterpret_cast<HWND>(value);
    if (mode == L'c') {
        MessageBox(IsWindow(handle) ? handle : nullptr,
                   L"GPT & Claude Hand\n\nThe logo changes every 20 seconds.\n1920 x 1080  |  Silent  |  30 "
                   L"fps\n\nMove the mouse or press a key to return.\nChange the wait time in "
                   L"Windows Screen Saver Settings.",
                   title, MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    preview = (mode == L'p');
    if (!preview && mode != L's') {
        return 0;
    }
    int x = 0, y = 0, w = 0, h = 0;
    if (preview) {
        RECT box = {};
        if (!handle || !IsWindow(handle) || !GetClientRect(handle, &box)) {
            return 0;
        }
        parentWindow = handle;
        w = box.right;
        h = box.bottom;
    } else {
        x = GetSystemMetrics(SM_XVIRTUALSCREEN);
        y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        h = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        EnumDisplayMonitors(nullptr, nullptr, screen, 0);
        tracking = GetCursorPos(&origin) != FALSE;
        origin.x -= x;
        origin.y -= y;
    }
    if (!film.open(app)) {
        return 1;
    }
    film.seek(0);
    WNDCLASS wc = {};
    wc.hInstance = app;
    wc.lpfnWndProc = Wnd;
    wc.lpszClassName = cls;
    wc.hCursor = preview ? LoadCursor(nullptr, IDC_ARROW) : nullptr;
    if (!RegisterClass(&wc)) {
        return 2;
    }
    HWND win = CreateWindowEx(preview ? 0 : WS_EX_TOPMOST | WS_EX_TOOLWINDOW, cls,
                              film.claudeOnly ? L"GPT & Claude Hand - Claude" : title,
                              preview ? WS_CHILD : WS_POPUP, x, y, w, h, parentWindow, nullptr, app,
                              nullptr);
    if (!win) {
        return 3;
    }
    ShowWindow(win, preview ? SW_SHOWNOACTIVATE : SW_SHOW);
    if (!preview) {
        SetCursor(nullptr);
        SetForegroundWindow(win);
        SetFocus(win);
    }
    UpdateWindow(win);
    int code = play(win);
    if (IsWindow(win)) {
        DestroyWindow(win);
    }
    return code;
}
