// skin_hair_mouse.inc - the mouse for SkinHairColor's menu. VISE hands plugins keys, not the mouse: while the menu is
// open a window that cannot be seen (alpha 1 of 255) lies over the game and takes the mouse. It never takes the focus,
// so the keyboard stays with the game. Its own thread; it only touches g_shm (through sh_mouse) under the lock.
constexpr const wchar_t* SH_MOUSE_CLASS = L"SkinHairColorMouse";
std::thread g_sh_mouse_thread;
std::atomic<bool> g_sh_mouse_quit{false};

struct ShFind {
    HWND best = nullptr;
    long area = 0;
};
BOOL CALLBACK sh_find_game(HWND w, LPARAM lp)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    wchar_t name[64] = {};
    GetClassNameW(w, name, 64);
    RECT r{};
    if (pid != GetCurrentProcessId() || !IsWindowVisible(w) || wcscmp(name, SH_MOUSE_CLASS) == 0 || !GetClientRect(w, &r))
        return TRUE;
    auto* f = reinterpret_cast<ShFind*>(lp);
    if (r.right * r.bottom > f->area)
        f->area = r.right * r.bottom, f->best = w;
    return TRUE;
}

LRESULT CALLBACK sh_mouse_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    RECT r{};
    GetClientRect(h, &r);
    auto send = [&](ShMouse what, int wheel = 0) {
        if (r.right <= 0 || r.bottom <= 0)
            return;
        POINT p{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
        if (what == ShMouse::Wheel)
            ScreenToClient(h, &p);  // the wheel comes in screen coordinates
        sh_mouse(what, static_cast<float>(p.x) / r.right, static_cast<float>(p.y) / r.bottom, wheel, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
    };
    switch (m) {
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)));
        return TRUE;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        SetCapture(h);
        send(ShMouse::Down);
        return 0;
    case WM_MOUSEMOVE:
        send(ShMouse::Move);
        return 0;
    case WM_LBUTTONUP:
        send(ShMouse::Up);
        ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        sh_mouse(ShMouse::Up, 0, 0, 0, false);
        return 0;
    case WM_MOUSEWHEEL:
        send(ShMouse::Wheel, GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

void sh_mouse_run()
{
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&sh_mouse_proc), &self);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = sh_mouse_proc;
    wc.hInstance = self;
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = SH_MOUSE_CLASS;
    if (!RegisterClassExW(&wc)) {
        logf("menu: no mouse (window class, error %lu)", GetLastError());
        return;
    }
    const HWND wnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED, SH_MOUSE_CLASS, L"", WS_POPUP,
                                     0, 0, 0, 0, nullptr, nullptr, self, nullptr);
    if (!wnd || !SetLayeredWindowAttributes(wnd, 0, 1, LWA_ALPHA))
        logf("menu: no mouse (window, error %lu)", GetLastError());
    else {
        bool shown = false;
        HWND game = nullptr;
        while (!g_sh_mouse_quit.load()) {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
                DispatchMessageW(&msg);
            bool open = false;
            {
                std::lock_guard<std::mutex> hold(g_shm.lock);
                open = g_shm.open;
            }
            if (open && (!game || !IsWindow(game))) {
                ShFind f;
                EnumWindows(sh_find_game, reinterpret_cast<LPARAM>(&f));
                game = f.best;
            }
            RECT c{};
            POINT at{};
            const HWND front = GetForegroundWindow();
            const bool want = open && game && (front == game || front == wnd) && GetClientRect(game, &c) && ClientToScreen(game, &at);
            if (want) {
                SetWindowPos(wnd, HWND_TOPMOST, at.x, at.y, c.right, c.bottom, SWP_NOACTIVATE | SWP_SHOWWINDOW);
                ClipCursor(nullptr);  // the game keeps the pointer in the middle or inside its window
                shown = true;
            } else if (shown) {
                ShowWindow(wnd, SW_HIDE);
                sh_mouse(ShMouse::Up, 0, 0, 0, false);
                shown = false;
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE, shown ? 8 : 40, QS_ALLINPUT);
        }
    }
    if (wnd)
        DestroyWindow(wnd);
    UnregisterClassW(SH_MOUSE_CLASS, self);
}

void sh_mouse_start()
{
    g_sh_mouse_quit = false;
    g_sh_mouse_thread = std::thread(sh_mouse_run);
}
void sh_mouse_stop()  // before the DLL goes: no thread of ours may still be in its code
{
    g_sh_mouse_quit = true;
    if (g_sh_mouse_thread.joinable())
        g_sh_mouse_thread.join();
}
