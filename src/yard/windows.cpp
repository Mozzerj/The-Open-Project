// The yard test launcher uses this file to run the early yard movement test.
// It uses Win32 for the event loop and the yard view for drawing.
// Temporary desktop test host. No window API is used by the simulation.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "view.hpp"
#include <iostream>
#include <thread>

namespace {
using namespace top::yard;
using Clock = std::chrono::steady_clock;
unsigned held = 0;
bool active = false, restart_time = true, reset_requested = false;
bool paint_failed = false;
const Surface* picture = nullptr;

unsigned binding(WPARAM key) {
    switch (key) {
        case 'W': return up;
        case 'S': return down;
        case 'A': return left;
        case 'D': return right;
        default: return 0;
    }
}

LRESULT CALLBACK events(HWND window, UINT message, WPARAM key, LPARAM data) {
    switch (message) {
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            active = message == WM_SETFOCUS;
            held = 0;
            reset_requested = false;
            restart_time = true;
            return 0;
        case WM_KEYDOWN:
            if (key == VK_ESCAPE) DestroyWindow(window);
            else if (key == 'R' && !(data & (1L << 30))) reset_requested = true;
            else held |= binding(key);
            return 0;
        case WM_KEYUP:
            held &= ~binding(key);
            return 0;
        case WM_PAINT: {
            PAINTSTRUCT paint{};
            HDC dc = BeginPaint(window, &paint);
            RECT client{};
            GetClientRect(window, &client);
            if (picture && client.right && client.bottom) {
                BITMAPINFO info{};
                auto& h = info.bmiHeader;
                h.biSize = sizeof(h);
                h.biWidth = width;
                h.biHeight = -height;
                h.biPlanes = 1;
                h.biBitCount = 32;
                h.biCompression = BI_RGB;
                int lines = StretchDIBits(dc, 0, 0, client.right, client.bottom,
                                          0, 0, width, height, picture->pixels.data(),
                                          &info, DIB_RGB_COLORS, SRCCOPY);
                if (lines == 0 || lines == -1) paint_failed = true;
            }
            EndPaint(window, &paint);
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, key, data);
}

int window_error(const char* operation) {
    auto code = GetLastError();
    std::cerr << "FAIL " << operation << " Win32 error " << code << '\n';
    return 1;
}
} // namespace

int main() {
    Session session;
    View view;
    picture = &view.draw(session.state(), 0);
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = L"OpenProjectYard";
    wc.lpfnWndProc = events;
    if (!RegisterClassW(&wc)) return window_error("RegisterClass");
    constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT box{0, 0, width, height};
    if (!AdjustWindowRect(&box, style, FALSE)) return window_error("AdjustWindowRect");
    auto window = CreateWindowExW(0, wc.lpszClassName, L"The Open Project  /  Yard 01", style,
                                  CW_USEDEFAULT, CW_USEDEFAULT, box.right-box.left, box.bottom-box.top,
                                  nullptr, nullptr, wc.hInstance, nullptr);
    if (!window) return window_error("CreateWindow");
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
    auto last = Clock::now();
    auto next_frame = last;
    unsigned best = 0, resets = 0;
    std::uint64_t frames = 0;
    bool running = true;
    while (running) {
        MSG event{};
        while (PeekMessageW(&event, nullptr, 0, 0, PM_REMOVE)) {
            if (event.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&event);
            DispatchMessageW(&event);
        }
        if (!running) break;
        if (paint_failed) {
            std::cerr << "FAIL window presentation\n";
            return 1;
        }
        if (!active || IsIconic(window)) {
            restart_time = true;
            WaitMessage();
            continue;
        }
        const auto now = Clock::now();
        if (restart_time) {
            last = next_frame = now;
            restart_time = false;
        }
        const auto before = session.ticks();
        if (!session.pump(std::chrono::duration_cast<std::chrono::nanoseconds>(now-last),
                          reset_requested ? reset : held)) {
            std::cerr << "FAIL simulation tick\n";
            return 1;
        }
        if (reset_requested && before != session.ticks()) {
            reset_requested = false;
            ++resets;
        }
        last = now;
        best = std::max(best, session.state().reached);
        if (now >= next_frame) {
            picture = &view.draw(session.state(), session.ticks());
            InvalidateRect(window, nullptr, FALSE);
            UpdateWindow(window);
            ++frames;
            next_frame = now + std::chrono::milliseconds(16);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const bool verified = session.finish();
    std::cout << "Yard ticks=" << session.ticks() << " frames=" << frames
              << " best_checkpoints=" << best << "/3 resets=" << resets << '\n'
              << (verified ? "PASS" : "FAIL") << " headless input replay\n";
    return verified && !paint_failed ? 0 : 1;
}
