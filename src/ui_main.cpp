// =====================================================================
// ui_main.cpp
// The main window after login:
//   - header bar: app name, user + role, live clock, Logout button
//   - left sidebar: one button per module (active one highlighted)
//   - content area: each module is a child "panel"; switching modules
//     hides every panel and shows the chosen one.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

// Control IDs of the main window
#define IDC_MAIN_LOGOUT     101
#define IDC_MAIN_USER_LABEL 102
#define IDC_MAIN_CLOCK      103
#define IDC_SIDEBAR_FIRST   110   // 110 ... 119, one per module

#define CLOCK_TIMER_ID  1
#define HEADER_HEIGHT   60
#define SIDEBAR_WIDTH   200
#define SIDEBAR_BUTTON_HEIGHT 40

// Returns the sidebar text of a module. moduleIndex: MODULE_DASHBOARD ... MODULE_LOGS.
static std::string getModuleName(int moduleIndex) {
    switch (moduleIndex) {
    case MODULE_DASHBOARD: return "Dashboard";
    case MODULE_REQUESTS:  return "Requests";
    case MODULE_NOISE:     return "Noise Monitor";
    case MODULE_AREAS:     return "Areas";
    case MODULE_SENSORS:   return "Sensors";
    case MODULE_UNITS:     return "Units";
    case MODULE_STAFF:     return "Staff";
    case MODULE_USERS:     return "Users";
    case MODULE_LOGS:      return "Activity Log";
    case MODULE_REPORTS:   return "Reports & Export";
    }
    return "";
}

// Places the header controls, sidebar buttons and panels for the current window size.
// window: the main window.
static void layoutMainWindow(HWND window) {
    RECT client;
    GetClientRect(window, &client);
    int width = client.right;
    int height = client.bottom;

    MoveWindow(GetDlgItem(window, IDC_MAIN_LOGOUT), width - 110, 14, 90, 32, TRUE);
    MoveWindow(GetDlgItem(window, IDC_MAIN_CLOCK), width - 340, 20, 220, 22, TRUE);
    MoveWindow(GetDlgItem(window, IDC_MAIN_USER_LABEL), width - 640, 20, 290, 22, TRUE);

    // Sidebar buttons, one under the other (the Users button is skipped for non-admins).
    int y = HEADER_HEIGHT + 16;
    for (int i = 0; i < MODULE_COUNT; i++) {
        HWND button = GetDlgItem(window, IDC_SIDEBAR_FIRST + i);
        if (button != nullptr && IsWindowVisible(button)) {
            MoveWindow(button, 0, y, SIDEBAR_WIDTH, SIDEBAR_BUTTON_HEIGHT, TRUE);
            y += SIDEBAR_BUTTON_HEIGHT + 2;
        }
    }
    // Every panel fills the content area to the right of the sidebar.
    for (int i = 0; i < MODULE_COUNT; i++) {
        if (appState.panels[i] != nullptr) {
            MoveWindow(appState.panels[i], SIDEBAR_WIDTH + 1, HEADER_HEIGHT + 1,
                       width - SIDEBAR_WIDTH - 1, height - HEADER_HEIGHT - 1, TRUE);
        }
    }
}

// Creates the header controls, sidebar buttons and all module panels.
// window: the main window.
static void buildMainControls(HWND window) {
    std::string userText = appState.fullName + "  (" + appState.role + ")";
    HWND userLabel = makeLabel(window, userText, 0, 0, 10, 10);
    SetWindowLongPtrW(userLabel, GWLP_ID, IDC_MAIN_USER_LABEL);
    SendMessageW(userLabel, WM_SETFONT, (WPARAM)appState.fontSemibold, TRUE);
    SetWindowLongPtrW(userLabel, GWL_STYLE, GetWindowLongPtrW(userLabel, GWL_STYLE) | SS_RIGHT);
    HWND clock = makeLabel(window, currentClockText(), 0, 0, 10, 10);
    SetWindowLongPtrW(clock, GWLP_ID, IDC_MAIN_CLOCK);
    makeButton(window, IDC_MAIN_LOGOUT, "Logout", 0, 0, 10, 10);

    bool isAdmin = currentRoleIs(appState, {"Admin"});
    for (int i = 0; i < MODULE_COUNT; i++) {
        // BS_OWNERDRAW: we draw these buttons ourselves in WM_DRAWITEM.
        HWND button = CreateWindowExW(0, L"BUTTON", toWide(getModuleName(i)).c_str(),
                                      WS_CHILD | BS_OWNERDRAW, 0, 0, 10, 10, window,
                                      (HMENU)(INT_PTR)(IDC_SIDEBAR_FIRST + i), appState.hInstance, nullptr);
        // Only named modules are shown; Users is restricted to Admins.
        bool visible = !getModuleName(i).empty() && ((i != MODULE_USERS) || isAdmin);
        ShowWindow(button, visible ? SW_SHOW : SW_HIDE);
    }

    appState.panels[MODULE_DASHBOARD] = createDashboardPanel(window);
    appState.panels[MODULE_REQUESTS] = createRequestsPanel(window);
    appState.panels[MODULE_NOISE] = createNoisePanel(window);
    appState.panels[MODULE_AREAS] = createAreasPanel(window);
    appState.panels[MODULE_SENSORS] = createSensorsPanel(window);
    appState.panels[MODULE_UNITS] = createUnitsPanel(window);
    appState.panels[MODULE_STAFF] = createStaffPanel(window);
    appState.panels[MODULE_USERS] = isAdmin ? createUsersPanel(window) : nullptr;
    appState.panels[MODULE_LOGS] = createLogsPanel(window);
    appState.panels[MODULE_REPORTS] = createReportsPanel(window);
}

// Opens a module: checks permission, hides all panels, shows the chosen one
// and reloads its data. moduleIndex: MODULE_DASHBOARD ... MODULE_LOGS.
void switchModule(int moduleIndex) {
    if (moduleIndex < 0 || moduleIndex >= MODULE_COUNT || appState.panels[moduleIndex] == nullptr) {
        return;
    }
    // Users is Admin only; every other module can be opened by every role.
    if (moduleIndex == MODULE_USERS) {
        if (!requireRole(appState, {"Admin"})) return;
    } else {
        if (!requireRole(appState, {"Admin", "Operator", "Viewer"})) return;
    }
    for (int i = 0; i < MODULE_COUNT; i++) {
        if (appState.panels[i] != nullptr) {
            ShowWindow(appState.panels[i], i == moduleIndex ? SW_SHOW : SW_HIDE);
        }
    }
    appState.activeModule = moduleIndex;
    // Redraw the sidebar buttons so the highlight moves.
    for (int i = 0; i < MODULE_COUNT; i++) {
        InvalidateRect(GetDlgItem(appState.hMainWindow, IDC_SIDEBAR_FIRST + i), nullptr, TRUE);
    }
    switch (moduleIndex) {
    case MODULE_DASHBOARD: showDashboardPanel(); break;
    case MODULE_REQUESTS:  showRequestsPanel(); break;
    case MODULE_NOISE:     showNoisePanel(); break;
    case MODULE_AREAS:     showAreasPanel(); break;
    case MODULE_SENSORS:   showSensorsPanel(); break;
    case MODULE_UNITS:     showUnitsPanel(); break;
    case MODULE_STAFF:     showStaffPanel(); break;
    case MODULE_USERS:     showUsersPanel(); break;
    case MODULE_LOGS:      showLogsPanel(); break;
    case MODULE_REPORTS:   showReportsPanel(); break;
    }
}

// Draws one sidebar button (called from WM_DRAWITEM).
// item: what Windows tells us to draw (button id, rectangle, device context).
static void drawSidebarButton(const DRAWITEMSTRUCT* item) {
    bool active = (int)item->CtlID - IDC_SIDEBAR_FIRST == appState.activeModule;
    RECT box = item->rcItem;
    HBRUSH fill = CreateSolidBrush(active ? COLOR_LIGHT_BLUE : COLOR_SIDEBAR);
    FillRect(item->hDC, &box, fill);
    DeleteObject(fill);
    if (active) {
        // A blue bar on the left edge marks the active module.
        RECT bar = {box.left, box.top, box.left + 4, box.bottom};
        HBRUSH blue = CreateSolidBrush(COLOR_BLUE);
        FillRect(item->hDC, &bar, blue);
        DeleteObject(blue);
    }
    wchar_t text[64] = {};
    GetWindowTextW(item->hwndItem, text, 64);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, active ? COLOR_BLUE : COLOR_TEXT);
    HGDIOBJ oldFont = SelectObject(item->hDC, active ? appState.fontSemibold : appState.fontBody);
    RECT textBox = {box.left + 24, box.top, box.right, box.bottom};
    DrawTextW(item->hDC, text, -1, &textBox, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SelectObject(item->hDC, oldFont);
}

// Paints the header (app name + bottom line) and the grey sidebar. window: the main window.
static void paintMainWindow(HWND window) {
    PAINTSTRUCT paint;
    HDC hdc = BeginPaint(window, &paint);
    RECT client;
    GetClientRect(window, &client);

    RECT sidebar = {0, HEADER_HEIGHT, SIDEBAR_WIDTH, client.bottom};
    FillRect(hdc, &sidebar, appState.brushSidebar);

    HBRUSH border = CreateSolidBrush(COLOR_BORDER);
    RECT headerLine = {0, HEADER_HEIGHT, client.right, HEADER_HEIGHT + 1};
    RECT sidebarLine = {SIDEBAR_WIDTH, HEADER_HEIGHT, SIDEBAR_WIDTH + 1, client.bottom};
    FillRect(hdc, &headerLine, border);
    FillRect(hdc, &sidebarLine, border);
    DeleteObject(border);

    // The logo (32 x 32 icon from the exe) and the app name
    DrawIconEx(hdc, 22, 14, appState.iconLarge, 32, 32, 0, nullptr, DI_NORMAL);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, COLOR_TEXT);
    HGDIOBJ oldFont = SelectObject(hdc, appState.fontTitle);
    TextOutW(hdc, 64, 13, L"MonitorEveryPart", 16);
    SelectObject(hdc, oldFont);
    EndPaint(window, &paint);
}

// Logs out: writes the log row, forgets the token, closes the main window
// and shows the login window again. reason: text for the activity log.
static void logoutUser(const std::string& reason) {
    logActivity(appState, "Logout", appState.fullName + ": " + reason);
    clearSession(appState);
    HWND mainWindow = appState.hMainWindow;
    DestroyWindow(mainWindow);  // also destroys all panels and stops their timers
    showLoginWindow();
}

// Window procedure of the main window.
static LRESULT CALLBACK mainWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id >= IDC_SIDEBAR_FIRST && id < IDC_SIDEBAR_FIRST + MODULE_COUNT) {
            switchModule(id - IDC_SIDEBAR_FIRST);
        } else if (id == IDC_MAIN_LOGOUT) {
            logoutUser("logged out");
        }
        return 0;
    }
    case WM_APP_LOGOUT:  // posted by requireRole() when the token has expired
        logoutUser("session expired");
        return 0;
    case WM_TIMER:
        if (wParam == CLOCK_TIMER_ID) {
            setFieldText(window, IDC_MAIN_CLOCK, currentClockText());
        }
        return 0;
    case WM_DRAWITEM: {
        // Sidebar buttons have their own look; other buttons (Logout) use the modern button.
        const DRAWITEMSTRUCT* item = (const DRAWITEMSTRUCT*)lParam;
        int id = (int)item->CtlID;
        if (id >= IDC_SIDEBAR_FIRST && id < IDC_SIDEBAR_FIRST + MODULE_COUNT) {
            drawSidebarButton(item);
        } else {
            drawModernButton(item);
        }
        return TRUE;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkColor(hdc, COLOR_WHITE_BG);
        SetTextColor(hdc, GetDlgCtrlID((HWND)lParam) == IDC_MAIN_CLOCK ? COLOR_MUTED : COLOR_TEXT);
        return (LRESULT)appState.brushBackground;
    }
    case WM_PAINT:
        paintMainWindow(window);
        return 0;
    case WM_SIZE:
        layoutMainWindow(window);
        return 0;
    case WM_GETMINMAXINFO: {
        // Do not let the user make the window smaller than 1100 x 680.
        MINMAXINFO* limits = (MINMAXINFO*)lParam;
        limits->ptMinTrackSize.x = 1100;
        limits->ptMinTrackSize.y = 680;
        return 0;
    }
    case WM_CLOSE:
        if (askYesNo(window, "Do you want to exit MonitorEveryPart?")) {
            logActivity(appState, "Logout", appState.fullName + ": closed the application");
            clearSession(appState);
            DestroyWindow(window);
            DestroyWindow(appState.hLoginWindow);  // the login window ends the program
        }
        return 0;
    case WM_DESTROY:
        appState.hMainWindow = nullptr;
        appState.hDispatchWindow = nullptr;
        for (int i = 0; i < MODULE_COUNT; i++) {
            appState.panels[i] = nullptr;
        }
        return 0;
    }
    return handlePanelDefault(window, message, wParam, lParam);
}

// Creates the main window for the logged-in user, centred on the screen.
void createMainWindow() {
    WNDCLASSEXW windowClass = {};
    if (!GetClassInfoExW(appState.hInstance, L"MEPMainWindow", &windowClass)) {
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = mainWindowProc;
        windowClass.hInstance = appState.hInstance;
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        windowClass.hIcon = appState.iconLarge;    // our logo in the title bar and Alt+Tab
        windowClass.hIconSm = appState.iconSmall;
        windowClass.hbrBackground = appState.brushBackground;
        windowClass.lpszClassName = L"MEPMainWindow";
        RegisterClassExW(&windowClass);
    }
    int width = 1280;
    int height = 760;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    // WS_CLIPCHILDREN: painting the main window does not draw over its child controls.
    appState.hMainWindow = CreateWindowExW(0, L"MEPMainWindow", L"MonitorEveryPart",
                                           WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                           x, y, width, height, nullptr, nullptr, appState.hInstance, nullptr);
    buildMainControls(appState.hMainWindow);
    layoutMainWindow(appState.hMainWindow);
    SetTimer(appState.hMainWindow, CLOCK_TIMER_ID, 1000, nullptr);  // tick every second for the clock
    ShowWindow(appState.hMainWindow, SW_SHOW);
    UpdateWindow(appState.hMainWindow);
    switchModule(MODULE_DASHBOARD);
}
