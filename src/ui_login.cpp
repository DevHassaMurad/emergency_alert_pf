// =====================================================================
// ui_login.cpp
// The login window: username, masked password and a Login button.
//  - Wrong username OR password always shows "Invalid username or password".
//  - After 5 failed attempts the Login button is disabled for 30 seconds.
//  - On success the login window is hidden and the main window is created.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

// Control IDs of the login window
#define IDC_LOGIN_USERNAME 201
#define IDC_LOGIN_PASSWORD 202
#define IDC_LOGIN_STATUS   203
#define IDC_LOGIN_SUBTITLE 204
#define IDC_LOGIN_SETTINGS 205
#define IDC_LOGIN_SETUP    206
#define IDC_LOGIN_BUTTON   IDOK   // IDOK so that pressing Enter clicks Login

#define LOGIN_LOCK_TIMER_ID 1
#define MAX_FAILED_LOGINS   5

// Creates all controls of the login window. window: the login window.
static void buildLoginControls(HWND window) {
    // The 48 px logo: a STATIC control with SS_ICON shows an icon instead of text.
    HWND logo = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ICON,
                                40, 26, 48, 48, window, nullptr, appState.hInstance, nullptr);
    SendMessageW(logo, STM_SETICON, (WPARAM)appState.iconLogin, 0);

    makeTitle(window, "MonitorEveryPart", 102, 22, 300);
    HWND subtitle = makeLabel(window, "Smart Emergency Response & Noise Monitoring", 102, 58, 300, 20);
    SetWindowLongPtrW(subtitle, GWLP_ID, IDC_LOGIN_SUBTITLE);

    makeLabel(window, "Username / email", 40, 110, 340, 20);
    makeEdit(window, IDC_LOGIN_USERNAME, 40, 132, 340, 28, 0);
    makeLabel(window, "Password", 40, 172, 340, 20);
    makeEdit(window, IDC_LOGIN_PASSWORD, 40, 194, 340, 28, ES_PASSWORD);  // ES_PASSWORD shows dots

    makeButton(window, IDC_LOGIN_BUTTON, "Login", 40, 244, 340, 34);
    HWND status = makeLabel(window, "", 40, 286, 340, 24);
    SetWindowLongPtrW(status, GWLP_ID, IDC_LOGIN_STATUS);
    // Opens the Database Connection window (to connect to another MySQL / XAMPP)
    makeButton(window, IDC_LOGIN_SETTINGS, "Database Settings", 220, 314, 160, 30);
    makeButton(window, IDC_LOGIN_SETUP, "Initial Setup", 40, 314, 160, 30);
}

// Handles a click on Login (or Enter). window: the login window.
static void handleLoginClick(HWND window) {
    std::string username = getFieldText(window, IDC_LOGIN_USERNAME);
    std::string password = getText(GetDlgItem(window, IDC_LOGIN_PASSWORD));  // not trimmed on purpose
    if (username.empty()) {
        showFieldError(window, GetDlgItem(window, IDC_LOGIN_USERNAME), "Please enter your username.");
        return;
    }
    if (password.empty()) {
        showFieldError(window, GetDlgItem(window, IDC_LOGIN_PASSWORD), "Please enter your password.");
        return;
    }

    int result = loginUser(appState, username, password);
    setFieldText(window, IDC_LOGIN_PASSWORD, "");  // never keep the password on screen

    if (result == LOGIN_DB_ERROR) {
        appState.db.reportError(window, "Could not check your login because of a database problem.");
        return;
    }
    if (result == LOGIN_FAILED) {
        appState.failedLoginCount++;
        if (appState.failedLoginCount >= MAX_FAILED_LOGINS) {
            // Lock the button and start a 30 second timer that unlocks it.
            enableControl(window, IDC_LOGIN_BUTTON, false);
            SetTimer(window, LOGIN_LOCK_TIMER_ID, 30000, nullptr);
            setFieldText(window, IDC_LOGIN_STATUS, "Too many failed attempts. Please wait 30 seconds.");
        }
        showError(window, "Invalid username or password");
        SetFocus(GetDlgItem(window, IDC_LOGIN_PASSWORD));
        return;
    }

    // Success: hide this window and open the main window.
    appState.failedLoginCount = 0;
    setFieldText(window, IDC_LOGIN_STATUS, "");
    ShowWindow(window, SW_HIDE);
    createMainWindow();
    showToast(TOAST_INFO, "Welcome, " + appState.fullName, "You are logged in as " + appState.role + ".");
}

// Window procedure of the login window: Windows calls it for every message.
static LRESULT CALLBACK loginWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        // LOWORD(wParam) is the id of the control that was clicked.
        if (LOWORD(wParam) == IDC_LOGIN_BUTTON) {
            handleLoginClick(window);
            return 0;
        }
        if (LOWORD(wParam) == IDC_LOGIN_SETTINGS) {
            // Hide the login window while the settings are open; it comes back afterwards.
            ShowWindow(window, SW_HIDE);
            showSettingsWindow("");
            return 0;
        }
        if (LOWORD(wParam) == IDC_LOGIN_SETUP) {
            showOnboardingWindow("");
            return 0;
        }
        break;
    case WM_TIMER:
        if (wParam == LOGIN_LOCK_TIMER_ID) {
            KillTimer(window, LOGIN_LOCK_TIMER_ID);
            appState.failedLoginCount = 0;
            enableControl(window, IDC_LOGIN_BUTTON, true);
            setFieldText(window, IDC_LOGIN_STATUS, "");
        }
        return 0;
    case WM_CTLCOLORSTATIC: {
        // Red text for the lock message, grey text for the subtitle, normal text otherwise.
        HDC hdc = (HDC)wParam;
        int id = GetDlgCtrlID((HWND)lParam);
        SetBkColor(hdc, COLOR_WHITE_BG);
        SetTextColor(hdc, id == IDC_LOGIN_STATUS ? COLOR_RED : (id == IDC_LOGIN_SUBTITLE ? COLOR_MUTED : COLOR_TEXT));
        return (LRESULT)appState.brushBackground;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        // Closing the login window ends the program.
        appState.hLoginWindow = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return handlePanelDefault(window, message, wParam, lParam);
}

// Shows the login window. Creates it the first time; afterwards (for
// example after logout) it only clears the password and shows it again.
void showLoginWindow() {
    if (appState.hLoginWindow != nullptr) {
        setFieldText(appState.hLoginWindow, IDC_LOGIN_PASSWORD, "");
        ShowWindow(appState.hLoginWindow, SW_SHOW);
        SetForegroundWindow(appState.hLoginWindow);
        SetFocus(GetDlgItem(appState.hLoginWindow, IDC_LOGIN_PASSWORD));
        return;
    }

    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = loginWindowProc;
    windowClass.hInstance = appState.hInstance;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.hIcon = appState.iconLarge;    // our logo in the title bar and Alt+Tab
    windowClass.hIconSm = appState.iconSmall;
    windowClass.hbrBackground = appState.brushBackground;
    windowClass.lpszClassName = L"MEPLoginWindow";
    RegisterClassExW(&windowClass);

    // Centre a 440 x 400 window on the screen.
    int width = 440;
    int height = 400;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    appState.hLoginWindow = CreateWindowExW(0, L"MEPLoginWindow", L"MonitorEveryPart - Login",
                                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                            x, y, width, height, nullptr, nullptr, appState.hInstance, nullptr);
    buildLoginControls(appState.hLoginWindow);
    ShowWindow(appState.hLoginWindow, SW_SHOW);
    UpdateWindow(appState.hLoginWindow);
    SetFocus(GetDlgItem(appState.hLoginWindow, IDC_LOGIN_USERNAME));
}
