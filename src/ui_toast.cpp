// =====================================================================
// ui_toast.cpp - small "toast" messages in the bottom-right corner of
// the main window, like modern apps show ("Unit saved.").
//
// How it works:
//  - showToast() creates a small borderless pop-up window owned by the
//    main window. Only one toast exists at a time: a new one replaces it.
//  - The window is "layered", which lets us change how see-through it is
//    (alpha 0 = invisible, 255 = solid). A fast timer raises the alpha to
//    fade it in, a 3.5 second timer starts the fade-out, and the fast timer
//    lowers the alpha again until the toast is destroyed.
//  - WS_EX_NOACTIVATE: showing the toast never steals the keyboard focus,
//    so the user can keep typing in the form.
// Errors and Yes/No questions still use message boxes, because the user
// must read and answer them.
// =====================================================================
#include "app_state.h"
#include "helpers.h"

#define TOAST_FADE_TIMER_ID  1     // runs every 15 ms while fading in or out
#define TOAST_CLOSE_TIMER_ID 2     // fires once: time to start fading out
#define TOAST_SHOW_MS        3500  // how long the toast stays fully visible
#define TOAST_ALPHA_STEP     32    // alpha change per fade step
#define TOAST_MAX_ALPHA      250   // nearly solid
#define TOAST_WIDTH          360
#define TOAST_HEIGHT         76
#define TOAST_MARGIN         24    // distance from the main window's corner

// Returns the colour of a toast kind (TOAST_SUCCESS ... TOAST_ERROR).
static COLORREF getToastColor(int kind) {
    if (kind == TOAST_SUCCESS) return COLOR_GREEN;
    if (kind == TOAST_WARNING) return COLOR_AMBER;
    if (kind == TOAST_ERROR) return COLOR_RED;
    return COLOR_BLUE;
}

// Draws the round symbol on the left: a tick, "i", "!" or "x".
// hdc: where to draw, box: the circle's square, kind: toast kind.
static void drawToastSymbol(HDC hdc, RECT box, int kind) {
    HBRUSH fill = CreateSolidBrush(getToastColor(kind));
    HGDIOBJ oldBrush = SelectObject(hdc, fill);
    HGDIOBJ oldPen = SelectObject(hdc, GetStockObject(NULL_PEN));
    Ellipse(hdc, box.left, box.top, box.right, box.bottom);
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(fill);

    if (kind == TOAST_SUCCESS) {
        // A tick made of two white lines
        HPEN white = CreatePen(PS_SOLID, 3, COLOR_WHITE_BG);
        oldPen = SelectObject(hdc, white);
        POINT tick[3] = {{box.left + 8, box.top + 15}, {box.left + 13, box.top + 20}, {box.left + 22, box.top + 9}};
        Polyline(hdc, tick, 3);
        SelectObject(hdc, oldPen);
        DeleteObject(white);
        return;
    }
    const wchar_t* symbol = (kind == TOAST_INFO) ? L"i" : (kind == TOAST_WARNING ? L"!" : L"×");
    SetTextColor(hdc, COLOR_WHITE_BG);
    HGDIOBJ oldFont = SelectObject(hdc, appState.fontTitle);
    DrawTextW(hdc, symbol, -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
}

// Paints the whole toast: white card, coloured strip, symbol, title and text.
static void paintToast(HWND window) {
    PAINTSTRUCT paint;
    HDC hdc = BeginPaint(window, &paint);
    RECT client;
    GetClientRect(window, &client);
    FillRect(hdc, &client, appState.brushBackground);

    // Coloured strip on the left edge
    RECT strip = {0, 0, 5, client.bottom};
    HBRUSH color = CreateSolidBrush(getToastColor(appState.toastKind));
    FillRect(hdc, &strip, color);
    DeleteObject(color);

    // Grey 1-pixel rounded border around the card (NULL_BRUSH = do not fill)
    HPEN border = CreatePen(PS_SOLID, 1, COLOR_BORDER);
    HGDIOBJ oldPen = SelectObject(hdc, border);
    HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    RoundRect(hdc, 0, 0, client.right, client.bottom, 12, 12);
    SelectObject(hdc, oldBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(border);

    SetBkMode(hdc, TRANSPARENT);
    RECT symbolBox = {20, (client.bottom - 30) / 2, 50, (client.bottom - 30) / 2 + 30};
    drawToastSymbol(hdc, symbolBox, appState.toastKind);

    SetTextColor(hdc, COLOR_TEXT);
    HGDIOBJ oldFont = SelectObject(hdc, appState.fontSemibold);
    RECT titleBox = {64, 12, client.right - 14, 32};
    DrawTextW(hdc, toWide(appState.toastTitle).c_str(), -1, &titleBox, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetTextColor(hdc, COLOR_MUTED);
    SelectObject(hdc, appState.fontBody);
    RECT textBox = {64, 33, client.right - 14, client.bottom - 8};
    DrawTextW(hdc, toWide(appState.toastText).c_str(), -1, &textBox, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    SelectObject(hdc, oldFont);
    EndPaint(window, &paint);
}

// One fade step: raise or lower the alpha; destroy the toast when it is invisible.
static void fadeToast(HWND window) {
    if (appState.toastClosing) {
        appState.toastAlpha -= TOAST_ALPHA_STEP;
        if (appState.toastAlpha <= 0) {
            DestroyWindow(window);
            return;
        }
    } else {
        appState.toastAlpha += TOAST_ALPHA_STEP;
        if (appState.toastAlpha >= TOAST_MAX_ALPHA) {
            appState.toastAlpha = TOAST_MAX_ALPHA;
            KillTimer(window, TOAST_FADE_TIMER_ID);  // fully visible: stop fading
        }
    }
    // LWA_ALPHA: make the whole window this see-through
    SetLayeredWindowAttributes(window, 0, (BYTE)appState.toastAlpha, LWA_ALPHA);
}

// Starts fading the toast out (after 3.5 s, or when the user clicks it).
static void startClosingToast(HWND window) {
    KillTimer(window, TOAST_CLOSE_TIMER_ID);
    appState.toastClosing = true;
    SetTimer(window, TOAST_FADE_TIMER_ID, 15, nullptr);
}

// Window procedure of the toast window.
static LRESULT CALLBACK toastWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT:
        paintToast(window);
        return 0;
    case WM_TIMER:
        if (wParam == TOAST_FADE_TIMER_ID) {
            fadeToast(window);
        } else if (wParam == TOAST_CLOSE_TIMER_ID) {
            startClosingToast(window);
        }
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;  // clicking the toast must not take the focus away
    case WM_LBUTTONUP:
        startClosingToast(window);  // click = "got it, close"
        return 0;
    case WM_DESTROY:
        if (appState.hToast == window) {
            appState.hToast = nullptr;
        }
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// Registers the toast window class (only the first time).
static void registerToastClass() {
    WNDCLASSEXW windowClass = {};
    if (GetClassInfoExW(appState.hInstance, L"MEPToastWindow", &windowClass)) {
        return;
    }
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = toastWindowProc;
    windowClass.hInstance = appState.hInstance;
    windowClass.hCursor = LoadCursor(nullptr, IDC_HAND);
    windowClass.hbrBackground = appState.brushBackground;
    windowClass.lpszClassName = L"MEPToastWindow";
    RegisterClassExW(&windowClass);
}

// Shows a toast in the bottom-right corner of the main window.
// kind: TOAST_SUCCESS, TOAST_INFO, TOAST_WARNING or TOAST_ERROR.
// title: short bold first line, text: the message below it.
// When the main window is not open (setup, login) a message box is used instead.
void showToast(int kind, const std::string& title, const std::string& text) {
    HWND owner = appState.hMainWindow;
    if (owner == nullptr || !IsWindowVisible(owner)) {
        MessageBoxW(nullptr, toWide(text).c_str(), L"MonitorEveryPart", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (appState.hToast != nullptr) {
        DestroyWindow(appState.hToast);  // only one toast at a time
    }
    registerToastClass();
    appState.toastKind = kind;
    appState.toastTitle = title;
    appState.toastText = text;
    appState.toastAlpha = 0;
    appState.toastClosing = false;

    // Bottom-right corner of the main window, in screen coordinates
    RECT area;
    GetClientRect(owner, &area);
    POINT corner = {area.right, area.bottom};
    ClientToScreen(owner, &corner);
    int x = corner.x - TOAST_WIDTH - TOAST_MARGIN;
    int y = corner.y - TOAST_HEIGHT - TOAST_MARGIN;

    // WS_POPUP + owner: floats above the main window and closes with it.
    // WS_EX_LAYERED: can be see-through. WS_EX_TOOLWINDOW: no taskbar button.
    appState.hToast = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                      L"MEPToastWindow", L"", WS_POPUP, x, y, TOAST_WIDTH, TOAST_HEIGHT,
                                      owner, nullptr, appState.hInstance, nullptr);
    if (appState.hToast == nullptr) {
        return;  // not important enough to show an error
    }
    // Rounded corners (radius 12 px) for a modern card look
    SetWindowRgn(appState.hToast, CreateRoundRectRgn(0, 0, TOAST_WIDTH + 1, TOAST_HEIGHT + 1, 12, 12), TRUE);
    SetLayeredWindowAttributes(appState.hToast, 0, 0, LWA_ALPHA);  // start invisible
    ShowWindow(appState.hToast, SW_SHOWNOACTIVATE);
    SetTimer(appState.hToast, TOAST_FADE_TIMER_ID, 15, nullptr);
    SetTimer(appState.hToast, TOAST_CLOSE_TIMER_ID, TOAST_SHOW_MS, nullptr);
}
