// =====================================================================
// ui_setup.cpp
// First-run window "Create First Admin". It is shown only when the users
// table is empty. There are no default accounts, ever: the person who
// installs the app chooses the first admin's username and password.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

// Control IDs of the setup window
#define IDC_SETUP_FULLNAME 301
#define IDC_SETUP_USERNAME 302
#define IDC_SETUP_PASSWORD 303
#define IDC_SETUP_CONFIRM  304
#define IDC_SETUP_INFO     305
#define IDC_SETUP_CREATE   IDOK   // Enter key = Create

// Creates all controls of the setup window. window: the setup window.
static void buildSetupControls(HWND window) {
    makeTitle(window, "Create First Admin", 40, 24, 380);
    HWND info = makeLabel(window, "Welcome! No user accounts exist yet. Create the administrator "
                                  "account you will use to log in and manage other users.",
                          40, 62, 380, 40);
    SetWindowLongPtrW(info, GWLP_ID, IDC_SETUP_INFO);

    makeLabel(window, "Full name", 40, 112, 380, 20);
    makeEdit(window, IDC_SETUP_FULLNAME, 40, 134, 380, 28, 0);
    makeLabel(window, "Username (4-20 letters, digits or _)", 40, 172, 380, 20);
    makeEdit(window, IDC_SETUP_USERNAME, 40, 194, 380, 28, 0);
    makeLabel(window, "Password (8+ characters, a letter and a number)", 40, 232, 380, 20);
    makeEdit(window, IDC_SETUP_PASSWORD, 40, 254, 380, 28, ES_PASSWORD);
    makeLabel(window, "Confirm password", 40, 292, 380, 20);
    makeEdit(window, IDC_SETUP_CONFIRM, 40, 314, 380, 28, ES_PASSWORD);
    makeButton(window, IDC_SETUP_CREATE, "Create Admin", 40, 362, 380, 34);
}

// Validates the form and creates the first Admin account. window: the setup window.
static void handleCreateAdmin(HWND window) {
    std::string fullName = getFieldText(window, IDC_SETUP_FULLNAME);
    std::string username = getFieldText(window, IDC_SETUP_USERNAME);
    std::string password = getText(GetDlgItem(window, IDC_SETUP_PASSWORD));
    std::string confirm = getText(GetDlgItem(window, IDC_SETUP_CONFIRM));

    if (fullName.size() < 2 || fullName.size() > 100) {
        showFieldError(window, GetDlgItem(window, IDC_SETUP_FULLNAME), "Full name must be 2 to 100 characters.");
        return;
    }
    if (!isUsernameValid(username)) {
        showFieldError(window, GetDlgItem(window, IDC_SETUP_USERNAME),
                       "Username must be 4 to 20 characters: letters, digits or _ only.");
        return;
    }
    if (!isPasswordStrong(password)) {
        showFieldError(window, GetDlgItem(window, IDC_SETUP_PASSWORD),
                       "Password must be at least 8 characters and contain a letter and a number.");
        return;
    }
    if (password != confirm) {
        showFieldError(window, GetDlgItem(window, IDC_SETUP_CONFIRM), "The two passwords do not match.");
        return;
    }
    // Check again that nobody created a user in the meantime.
    if (countUsers(appState) != 0) {
        showError(window, "A user already exists. Please log in instead.");
    } else if (!createUserAccount(appState, fullName, username, password, "Admin", true)) {
        appState.db.reportError(window, "Could not create the admin account.");
        return;
    } else {
        logActivity(appState, "Create User", "First admin '" + username + "' created during setup");
        showInfo(window, "Admin account created. Please log in.");
    }
    // Open the login window first, then close this one.
    showLoginWindow();
    DestroyWindow(window);
}

// Window procedure of the setup window.
static LRESULT CALLBACK setupWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_SETUP_CREATE) {
            handleCreateAdmin(window);
            return 0;
        }
        break;
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, COLOR_WHITE_BG);
        SetTextColor(hdc, GetDlgCtrlID((HWND)lParam) == IDC_SETUP_INFO ? COLOR_MUTED : COLOR_TEXT);
        return (LRESULT)appState.brushBackground;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        appState.hSetupWindow = nullptr;
        // If the user closed setup without creating an admin, quit the program,
        // or show the (hidden) login window again if it exists.
        if (appState.hLoginWindow == nullptr) {
            PostQuitMessage(0);
        } else {
            ShowWindow(appState.hLoginWindow, SW_SHOW);
        }
        return 0;
    }
    return handlePanelDefault(window, message, wParam, lParam);
}

// Creates and shows the "Create First Admin" window in the centre of the screen.
void showSetupWindow() {
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = setupWindowProc;
    windowClass.hInstance = appState.hInstance;
    windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
    windowClass.hIcon = appState.iconLarge;    // our logo in the title bar and Alt+Tab
    windowClass.hIconSm = appState.iconSmall;
    windowClass.hbrBackground = appState.brushBackground;
    windowClass.lpszClassName = L"MEPSetupWindow";
    RegisterClassExW(&windowClass);

    int width = 480;
    int height = 470;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    appState.hSetupWindow = CreateWindowExW(0, L"MEPSetupWindow", L"MonitorEveryPart - First Run Setup",
                                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                            x, y, width, height, nullptr, nullptr, appState.hInstance, nullptr);
    buildSetupControls(appState.hSetupWindow);
    ShowWindow(appState.hSetupWindow, SW_SHOW);
    UpdateWindow(appState.hSetupWindow);
    SetFocus(GetDlgItem(appState.hSetupWindow, IDC_SETUP_FULLNAME));
}
