#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include "agd_gui.hpp"

struct AgdGuiImpl {
    HWND hwnd = nullptr;
    HDC mem_dc = nullptr;
    HBITMAP mem_bmp = nullptr;
    HBITMAP old_bmp = nullptr;
    int width = 0;
    int height = 0;
    bool open = false;

    int mx = 0;
    int my = 0;
    bool m_down = false;
    bool m_clicked = false;
    bool keys[256] = {};
    int last_vk = 0;
};

static inline COLORREF clampRGB(int r, int g, int b) {
    r = std::clamp(r, 0, 255);
    g = std::clamp(g, 0, 255);
    b = std::clamp(b, 0, 255);
    return RGB(r, g, b);
}

static LRESULT CALLBACK AgdGuiWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    AgdGuiImpl* st = reinterpret_cast<AgdGuiImpl*>(GetWindowLongPtrA(hwnd, GWLP_USERDATA));

    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTA*>(lParam);
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return DefWindowProcA(hwnd, msg, wParam, lParam);
    }

    if (!st) return DefWindowProcA(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_ERASEBKGND:
            return 1; // Prevent flicker; backbuffer paints full client area

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            if (st->mem_dc) {
                BitBlt(hdc, 0, 0, st->width, st->height, st->mem_dc, 0, 0, SRCCOPY);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_MOUSEMOVE:
            st->mx = static_cast<int>(static_cast<short>(lParam & 0xFFFF));
            st->my = static_cast<int>(static_cast<short>((lParam >> 16) & 0xFFFF));
            return 0;

        case WM_LBUTTONDOWN:
            st->mx = static_cast<int>(static_cast<short>(lParam & 0xFFFF));
            st->my = static_cast<int>(static_cast<short>((lParam >> 16) & 0xFFFF));
            st->m_down = true;
            st->m_clicked = true;
            SetCapture(hwnd);
            return 0;

        case WM_LBUTTONUP:
            st->mx = static_cast<int>(static_cast<short>(lParam & 0xFFFF));
            st->my = static_cast<int>(static_cast<short>((lParam >> 16) & 0xFFFF));
            st->m_down = false;
            ReleaseCapture();
            return 0;

        case WM_KEYDOWN:
            if (wParam < 256) st->keys[wParam] = true;
            st->last_vk = static_cast<int>(wParam);
            return 0;

        case WM_KEYUP:
            if (wParam < 256) st->keys[wParam] = false;
            return 0;

        case WM_KILLFOCUS:
            st->m_down = false;
            for (int i = 0; i < 256; i++) st->keys[i] = false;
            return 0;

        case WM_CLOSE:
            st->open = false;
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            st->open = false;
            st->hwnd = nullptr;
            return 0;
    }

    return DefWindowProcA(hwnd, msg, wParam, lParam);
}

AgdGuiEngine::AgdGuiEngine() : impl(new AgdGuiImpl()) {}

AgdGuiEngine::~AgdGuiEngine() {
    close();
    delete impl;
    impl = nullptr;
}

bool AgdGuiEngine::openWindow(const std::string& title, int w, int h) {
    close();
    if (w < 64) w = 64;
    if (h < 64) h = 64;

    HINSTANCE hInst = GetModuleHandleA(nullptr);
    static bool class_registered = false;
    const char* cls_name = "AgadoGuiWindowClass";

    if (!class_registered) {
        WNDCLASSA wc{};
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = AgdGuiWndProc;
        wc.hInstance = hInst;
      wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpszClassName = cls_name;
        if (!RegisterClassA(&wc)) return false;
        class_registered = true;
    }

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{0, 0, w, h};
    AdjustWindowRect(&rc, style, FALSE);

    impl->width = w;
    impl->height = h;
    impl->open = true;

    impl->hwnd = CreateWindowExA(
        0, cls_name, title.c_str(), style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInst, impl
    );

    if (!impl->hwnd) {
        impl->open = false;
        return false;
    }

    HDC win_dc = GetDC(impl->hwnd);
    impl->mem_dc = CreateCompatibleDC(win_dc);
    impl->mem_bmp = CreateCompatibleBitmap(win_dc, w, h);
    impl->old_bmp = reinterpret_cast<HBITMAP>(SelectObject(impl->mem_dc, impl->mem_bmp));
    ReleaseDC(impl->hwnd, win_dc);

    clear(20, 22, 30);
    ShowWindow(impl->hwnd, SW_SHOW);
    UpdateWindow(impl->hwnd);
    return true;
}

bool AgdGuiEngine::isOpen() const {
    return impl && impl->open && impl->hwnd != nullptr;
}

void AgdGuiEngine::close() {
    if (!impl) return;
    if (impl->mem_dc) {
        if (impl->old_bmp) SelectObject(impl->mem_dc, impl->old_bmp);
        if (impl->mem_bmp) DeleteObject(impl->mem_bmp);
        DeleteDC(impl->mem_dc);
        impl->mem_dc = nullptr;
        impl->mem_bmp = nullptr;
        impl->old_bmp = nullptr;
    }
    if (impl->hwnd) {
        DestroyWindow(impl->hwnd);
        impl->hwnd = nullptr;
    }
    impl->open = false;
}

void AgdGuiEngine::poll() {
    if (!impl) return;
    impl->m_clicked = false;
    impl->last_vk = 0;

    MSG msg;
    while (PeekMessageA(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            impl->open = false;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }
}

void AgdGuiEngine::clear(int r, int g, int b) {
    if (!impl->mem_dc) return;
    RECT rc{0, 0, impl->width, impl->height};
    HBRUSH br = CreateSolidBrush(clampRGB(r, g, b));
    FillRect(impl->mem_dc, &rc, br);
    DeleteObject(br);
}

void AgdGuiEngine::rect(int x, int y, int w, int h, int r, int g, int b) {
    if (!impl->mem_dc || w <= 0 || h <= 0) return;
    RECT rc{x, y, x + w, y + h};
    HBRUSH br = CreateSolidBrush(clampRGB(r, g, b));
    FillRect(impl->mem_dc, &rc, br);
    DeleteObject(br);
}

void AgdGuiEngine::rectOutline(int x, int y, int w, int h, int thickness, int r, int g, int b) {
    if (!impl->mem_dc || w <= 0 || h <= 0) return;
    if (thickness < 1) thickness = 1;
    HPEN pen = CreatePen(PS_SOLID, thickness, clampRGB(r, g, b));
    HGDIOBJ old_pen = SelectObject(impl->mem_dc, pen);
    HGDIOBJ old_br = SelectObject(impl->mem_dc, GetStockObject(NULL_BRUSH));
    Rectangle(impl->mem_dc, x, y, x + w, y + h);
    SelectObject(impl->mem_dc, old_br);
    SelectObject(impl->mem_dc, old_pen);
    DeleteObject(pen);
}

void AgdGuiEngine::roundRect(int x, int y, int w, int h, int radius, int r, int g, int b) {
    if (!impl->mem_dc || w <= 0 || h <= 0) return;
    HBRUSH br = CreateSolidBrush(clampRGB(r, g, b));
    HGDIOBJ old_br = SelectObject(impl->mem_dc, br);
    HGDIOBJ old_pen = SelectObject(impl->mem_dc, GetStockObject(NULL_PEN));
    RoundRect(impl->mem_dc, x, y, x + w + 1, y + h + 1, radius * 2, radius * 2);
    SelectObject(impl->mem_dc, old_pen);
    SelectObject(impl->mem_dc, old_br);
    DeleteObject(br);
}

void AgdGuiEngine::line(int x1, int y1, int x2, int y2, int thickness, int r, int g, int b) {
    if (!impl->mem_dc) return;
    if (thickness < 1) thickness = 1;
    HPEN pen = CreatePen(PS_SOLID, thickness, clampRGB(r, g, b));
    HGDIOBJ old_pen = SelectObject(impl->mem_dc, pen);
    MoveToEx(impl->mem_dc, x1, y1, nullptr);
    LineTo(impl->mem_dc, x2, y2);
    SelectObject(impl->mem_dc, old_pen);
    DeleteObject(pen);
}

void AgdGuiEngine::circle(int cx, int cy, int radius, int r, int g, int b) {
    if (!impl->mem_dc || radius <= 0) return;
    HBRUSH br = CreateSolidBrush(clampRGB(r, g, b));
    HGDIOBJ old_br = SelectObject(impl->mem_dc, br);
    HGDIOBJ old_pen = SelectObject(impl->mem_dc, GetStockObject(NULL_PEN));
    Ellipse(impl->mem_dc, cx - radius, cy - radius, cx + radius + 1, cy + radius + 1);
    SelectObject(impl->mem_dc, old_pen);
    SelectObject(impl->mem_dc, old_br);
    DeleteObject(br);
}

void AgdGuiEngine::text(int x, int y, const std::string& msg, int size, int r, int g, int b) {
    if (!impl->mem_dc || msg.empty()) return;
    if (size < 8) size = 8;
    HFONT font = CreateFontA(
        -size, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI"
    );
    HGDIOBJ old_font = SelectObject(impl->mem_dc, font);
    SetBkMode(impl->mem_dc, TRANSPARENT);
    SetTextColor(impl->mem_dc, clampRGB(r, g, b));
    TextOutA(impl->mem_dc, x, y, msg.c_str(), static_cast<int>(msg.size()));
    SelectObject(impl->mem_dc, old_font);
    DeleteObject(font);
}

void AgdGuiEngine::present() {
    if (!isOpen() || !impl->mem_dc) return;
    HDC hdc = GetDC(impl->hwnd);
    BitBlt(hdc, 0, 0, impl->width, impl->height, impl->mem_dc, 0, 0, SRCCOPY);
    ReleaseDC(impl->hwnd, hdc);
}

int AgdGuiEngine::mouseX() const { return impl ? impl->mx : 0; }
int AgdGuiEngine::mouseY() const { return impl ? impl->my : 0; }
bool AgdGuiEngine::mouseDown() const { return impl && impl->m_down; }
bool AgdGuiEngine::mouseClicked() const { return impl && impl->m_clicked; }
bool AgdGuiEngine::keyDown(int vk) const { return impl && vk >= 0 && vk < 256 && impl->keys[vk]; }
int AgdGuiEngine::lastKey() const { return impl ? impl->last_vk : 0; }
void AgdGuiEngine::sleepMs(int ms) { if (ms > 0) Sleep(static_cast<DWORD>(ms)); }