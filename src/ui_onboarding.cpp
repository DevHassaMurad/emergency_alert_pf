// ui_onboarding.cpp
// One initial-setup window with Database, Administrator and Ready pages.
// Reuses the connection form and first-admin rules; Back keeps database input.
#include "modules.h"

#define IDC_ONBOARD_BACK     501
#define IDC_ONBOARD_NEXT     IDOK
#define IDC_ONBOARD_CANCEL   503
#define IDC_ONBOARD_PROGRESS 510
#define IDC_ONBOARD_SUMMARY  520

// Creates the final page. Details are refreshed whenever this page opens.
static HWND createReadyPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPSetupReadyPanel", handlePanelDefault);
    makeTitle(panel, "You're ready to sign in", 40, 28, 440);
    HWND summary = makeLabel(panel, "", 40, 86, 440, 170);
    SetWindowLongPtrW(summary, GWLP_ID, IDC_ONBOARD_SUMMARY);
    makeLabel(panel, "After signing in, use the sidebar to manage resources and requests.\n\n"
                     "Reports & Export lets you run reports and save CSV or printable HTML.",
              40, 278, 440, 110);
    return panel;
}

// Shows a permitted page and updates progress and focus. step is 1, 2 or 3.
// Later pages require a working database; Ready also requires an active admin.
void showOnboardingStep(int step) {
    if (step < 1 || step > 3 || appState.hOnboardingWindow == nullptr) return;
    if (step > 1 && !appState.onboardingDatabaseReady) return;
    if (step == 3 && getInitialAccountStatus(appState.db) != INITIAL_ACCOUNT_READY) return;
    appState.onboardingStep = step;
    for (int i = 0; i < 3; i++) {
        ShowWindow(appState.onboardingPanels[i], step == i + 1 ? SW_SHOW : SW_HIDE);
        HWND label = GetDlgItem(appState.hOnboardingWindow, IDC_ONBOARD_PROGRESS + i);
        SendMessageW(label, WM_SETFONT, (WPARAM)(step == i + 1 ? appState.fontSemibold : appState.fontBody), TRUE);
        InvalidateRect(label, nullptr, TRUE);
    }
    enableControl(appState.hOnboardingWindow, IDC_ONBOARD_BACK, step > 1);
    setFieldText(appState.hOnboardingWindow, IDC_ONBOARD_NEXT, step == 3 ? "Go to Login" : "Continue");
    if (step == 2) refreshInitialAccountPanel(appState.onboardingPanels[1]);
    if (step == 3) {
        std::string account = appState.onboardingUsername.empty() ? "Use your existing administrator account."
                              : "Sign in as " + appState.onboardingUsername + ".";
        setFieldText(appState.onboardingPanels[2], IDC_ONBOARD_SUMMARY,
            "Database: " + appState.config.dbName + "\nServer: " + appState.config.dbHost + ":" +
            std::to_string(appState.config.dbPort) + "\n\n" + account + "\n\nYour setup is complete.");
    }
    if (step == 1) SetFocus(GetDlgItem(appState.onboardingPanels[0], 402));
    else if (step == 2 && getInitialAccountStatus(appState.db) == INITIAL_ACCOUNT_EMPTY)
        SetFocus(GetDlgItem(appState.onboardingPanels[1], 301));
    else SetFocus(GetDlgItem(appState.hOnboardingWindow, IDC_ONBOARD_NEXT));
}

// Validates before advancing. Finish opens login before closing setup so
// Windows does not exit between the two windows.
static void continueOnboarding(HWND window) {
    if (appState.onboardingStep == 1) {
        if (!saveDatabaseSettings(appState.onboardingPanels[0])) return;
        appState.onboardingDatabaseReady = true;
        appState.onboardingUsername.clear();
        showOnboardingStep(2);
    } else if (appState.onboardingStep == 2) {
        if (finishInitialAccountStep(appState.onboardingPanels[1])) showOnboardingStep(3);
    } else {
        if (getInitialAccountStatus(appState.db) != INITIAL_ACCOUNT_READY) {
            showError(window, "The administrator is no longer available. Check the account step again.");
            showOnboardingStep(2);
            return;
        }
        showLoginWindow();
        DestroyWindow(window);
    }
}

// Handles navigation and progress colours. Cancel returns to an existing
// login window, or exits on a fresh installation without a login window.
static LRESULT CALLBACK onboardingWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_ONBOARD_NEXT) continueOnboarding(window);
        else if (LOWORD(wParam) == IDC_ONBOARD_BACK) showOnboardingStep(appState.onboardingStep - 1);
        else if (LOWORD(wParam) == IDC_ONBOARD_CANCEL) DestroyWindow(window);
        return 0;
    case WM_CTLCOLORSTATIC: {
        int id = GetDlgCtrlID((HWND)lParam);
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, id == IDC_ONBOARD_PROGRESS + appState.onboardingStep - 1 ? COLOR_BLUE : COLOR_TEXT);
        SetBkColor(hdc, COLOR_WHITE_BG);
        return (LRESULT)appState.brushBackground;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        appState.hOnboardingWindow = nullptr;
        for (int i = 0; i < 3; i++) appState.onboardingPanels[i] = nullptr;
        appState.onboardingUsername.clear();
        appState.onboardingDatabaseReady = false;
        if (appState.hLoginWindow != nullptr) showLoginWindow();
        else PostQuitMessage(0);
        return 0;
    }
    return handlePanelDefault(window, message, wParam, lParam);
}

// Opens initial setup at Database or at Administrator when startup already
// verified the database. reason describes a connection issue, if any.
void showOnboardingWindow(const std::string& reason, int firstStep) {
    if (appState.hOnboardingWindow != nullptr) {
        SetForegroundWindow(appState.hOnboardingWindow);
        return;
    }
    WNDCLASSEXW windowClass = {};
    if (!GetClassInfoExW(appState.hInstance, L"MEPOnboardingWindow", &windowClass)) {
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = onboardingWindowProc;
        windowClass.hInstance = appState.hInstance;
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        windowClass.hIcon = appState.iconLarge;
        windowClass.hIconSm = appState.iconSmall;
        windowClass.hbrBackground = appState.brushBackground;
        windowClass.lpszClassName = L"MEPOnboardingWindow";
        RegisterClassExW(&windowClass);
    }
    int width = 580, height = 700;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    appState.onboardingStep = 1;
    appState.onboardingDatabaseReady = firstStep == 2 && appState.db.isConnected();
    appState.onboardingUsername.clear();
    appState.hOnboardingWindow = CreateWindowExW(WS_EX_CONTROLPARENT, L"MEPOnboardingWindow", L"MonitorEveryPart - Initial Setup",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, x > 0 ? x : 0, y > 0 ? y : 0,
        width, height, nullptr, nullptr, appState.hInstance, nullptr);
    HWND window = appState.hOnboardingWindow;
    if (window == nullptr) { showError(nullptr, "Could not open Initial Setup."); return; }
    if (appState.hLoginWindow != nullptr) ShowWindow(appState.hLoginWindow, SW_HIDE);
    makeTitle(window, "Initial Setup", 40, 18, 460);
    const std::vector<std::string> steps = {"1. Database", "2. Administrator", "3. Ready"};
    for (int i = 0; i < 3; i++) {
        HWND label = makeLabel(window, steps[i], 40 + i * 168, 60, 160, 22);
        SetWindowLongPtrW(label, GWLP_ID, IDC_ONBOARD_PROGRESS + i);
    }
    appState.onboardingPanels[0] = createConnectionSetupPanel(window, reason);
    appState.onboardingPanels[1] = createInitialAccountPanel(window);
    appState.onboardingPanels[2] = createReadyPanel(window);
    for (int i = 0; i < 3; i++) MoveWindow(appState.onboardingPanels[i], 12, 90, 536, 480, TRUE);
    makeButton(window, IDC_ONBOARD_BACK, "Back", 40, 594, 100, 34);
    makeButton(window, IDC_ONBOARD_CANCEL, "Cancel", 154, 594, 100, 34);
    makeButton(window, IDC_ONBOARD_NEXT, "Continue", 270, 594, 250, 34);
    appState.settingsStatusColor = COLOR_MUTED;
    ShowWindow(window, SW_SHOW);
    showOnboardingStep(appState.onboardingDatabaseReady ? 2 : 1);
    UpdateWindow(window);
}
