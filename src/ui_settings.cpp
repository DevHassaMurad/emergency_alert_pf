// =====================================================================
// ui_settings.cpp
// The "Database Connection" window. It lets someone who only received
// MonitorEveryPart.exe connect it to their own MySQL / XAMPP:
//   - Test Connection           : can we reach MySQL, does the database exist?
//   - Create / Update Database  : create the database and run the migrations
//                                 (database_setup.cpp), optionally add sample data
//   - Save and Continue         : write config.ini next to the exe and go on
//                                 to the administrator step or login window
// It opens by itself when config.ini is missing or the database cannot be
// used, and from the "Database Settings" button on the login window.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

// Control IDs of this window
#define IDC_SETTINGS_REASON   401
#define IDC_SETTINGS_HOST     402
#define IDC_SETTINGS_PORT     403
#define IDC_SETTINGS_USER     404
#define IDC_SETTINGS_PASSWORD 405
#define IDC_SETTINGS_DBNAME   406
#define IDC_SETTINGS_SAMPLE   407
#define IDC_SETTINGS_STATUS   408
#define IDC_SETTINGS_TEST     409
#define IDC_SETTINGS_CREATE   410
#define IDC_SETTINGS_SAVE     411
#define IDC_SETTINGS_CANCEL   412
#define IDC_SETTINGS_HINT     413

// Shows a result line under the form. color: COLOR_GREEN, COLOR_AMBER or COLOR_RED.
static void setStatus(HWND window, const std::string& text, COLORREF color) {
    appState.settingsStatusColor = color;
    setFieldText(window, IDC_SETTINGS_STATUS, text);
    InvalidateRect(GetDlgItem(window, IDC_SETTINGS_STATUS), nullptr, TRUE);
    UpdateWindow(GetDlgItem(window, IDC_SETTINGS_STATUS));  // repaint now, before a slow connect
}

// Returns the status colour that belongs to a DB_STATUS_ value.
static COLORREF getStatusColor(int status) {
    if (status == DB_STATUS_READY) return COLOR_GREEN;
    if (status == DB_STATUS_NO_SERVER) return COLOR_RED;
    return COLOR_AMBER;
}

// Reads and checks the form. config: starts as the current settings (so the
// JWT secret is kept) and receives the typed values. Returns false (after
// showing which field is wrong) when something is missing or invalid.
static bool readSettingsForm(HWND window, AppConfig& config) {
    config = appState.config;
    config.dbHost = getFieldText(window, IDC_SETTINGS_HOST);
    config.dbUser = getFieldText(window, IDC_SETTINGS_USER);
    config.dbPassword = getText(GetDlgItem(window, IDC_SETTINGS_PASSWORD));  // not trimmed on purpose
    config.dbName = getFieldText(window, IDC_SETTINGS_DBNAME);
    int port = 0;
    if (config.dbHost.empty()) {
        showFieldError(window, GetDlgItem(window, IDC_SETTINGS_HOST), "Please enter the server, for example 127.0.0.1.");
        return false;
    }
    if (!parseWholeNumber(getFieldText(window, IDC_SETTINGS_PORT), port) || port < 1 || port > 65535) {
        showFieldError(window, GetDlgItem(window, IDC_SETTINGS_PORT), "Port must be a number from 1 to 65535 (XAMPP: 3306).");
        return false;
    }
    if (config.dbUser.empty()) {
        showFieldError(window, GetDlgItem(window, IDC_SETTINGS_USER), "Please enter the MySQL user (XAMPP: root).");
        return false;
    }
    if (!isDatabaseNameValid(config.dbName)) {
        showFieldError(window, GetDlgItem(window, IDC_SETTINGS_DBNAME),
                       "Database name must be 1 to 64 letters, digits or _ (for example monitor_every_part).");
        return false;
    }
    config.dbPort = port;
    return true;
}

// "Test Connection": only looks, changes nothing.
static void handleTestClick(HWND window) {
    AppConfig config;
    if (!readSettingsForm(window, config)) {
        return;
    }
    setStatus(window, "Connecting...", COLOR_MUTED);
    HCURSOR oldCursor = SetCursor(LoadCursor(nullptr, IDC_WAIT));  // hourglass while we wait
    std::string message;
    int status = checkDatabaseStatus(config, message);
    SetCursor(oldCursor);
    setStatus(window, message, getStatusColor(status));
}

// "Create / Update Database": creates the database if needed and runs the missing migrations.
// Returns true on success (used by Save as well).
static bool handleCreateClick(HWND window) {
    AppConfig config;
    if (!readSettingsForm(window, config)) {
        return false;
    }
    if (!askYesNo(window, "Create or update the database '" + config.dbName + "' on " + config.dbHost +
                          "?\n\nExisting data is kept: only missing tables are added.")) {
        return false;
    }
    HCURSOR oldCursor = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    std::string message;
    bool ok = createOrUpdateDatabase(config, isChecked(window, IDC_SETTINGS_SAMPLE), message);
    SetCursor(oldCursor);
    setStatus(window, message, ok ? COLOR_GREEN : COLOR_RED);
    return ok;
}

// Makes sure the database is ready before saving; offers to create / update it.
// Returns true when the database can be used.
static bool makeSureDatabaseIsReady(HWND window, const AppConfig& config) {
    std::string message;
    int status = checkDatabaseStatus(config, message);
    setStatus(window, message, getStatusColor(status));
    if (status == DB_STATUS_READY) {
        return true;
    }
    if (status == DB_STATUS_NO_SERVER) {
        showError(window, message);
        return false;
    }
    return handleCreateClick(window);  // asks first, then creates / updates
}

// Checks and saves connection settings for either the standalone window or
// onboarding step one. Returns true only after the database can be used.
bool saveDatabaseSettings(HWND window) {
    AppConfig config;
    if (!readSettingsForm(window, config) || !makeSureDatabaseIsReady(window, config)) {
        return false;
    }
    // A new random secret for the login tokens when there is none yet:
    // two 16-byte salts = 32 random bytes = 64 hex characters.
    if (config.jwtSecret.size() < 32) {
        config.jwtSecret = generateSalt() + generateSalt();
    }
    if (config.jwtSecret.size() < 32) {
        showError(window, "Could not generate the login secret. Please try again.");
        return false;
    }
    if (!writeConfigFile(getExeFolder() + "\\config.ini", config)) {
        showError(window, "Could not save config.ini next to MonitorEveryPart.exe.\n\n"
                          "Move the MonitorEveryPart folder to a place you can write to, for example "
                          "Documents or the Desktop (not Program Files, and not inside the ZIP file).");
        return false;
    }
    appState.config = config;
    if (!appState.db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, config.dbName)) {
        setStatus(window, "Could not connect: " + appState.db.getLastErrorText(), COLOR_RED);
        return false;
    }
    return true;
}

// Saves settings in the standalone window, then opens setup or login.
static void handleSaveClick(HWND window) {
    if (!saveDatabaseSettings(window)) return;
    // Open the administrator step or login window, then close this one.
    if (showStartWindow()) {
        DestroyWindow(window);
    }
}

// Puts the current (or XAMPP default) settings into the form.
static void fillSettingsForm(HWND window) {
    const AppConfig& config = appState.config;
    bool hasSettings = !config.dbHost.empty();
    setFieldText(window, IDC_SETTINGS_HOST, hasSettings ? config.dbHost : "127.0.0.1");
    setFieldText(window, IDC_SETTINGS_PORT, std::to_string(hasSettings ? config.dbPort : 3306));
    setFieldText(window, IDC_SETTINGS_USER, hasSettings ? config.dbUser : "root");
    setFieldText(window, IDC_SETTINGS_PASSWORD, config.dbPassword);
    setFieldText(window, IDC_SETTINGS_DBNAME, config.dbName.empty() ? "monitor_every_part" : config.dbName);
    setChecked(window, IDC_SETTINGS_SAMPLE, true);
}

// Creates all controls. window: the settings window, reason: why it opened (may be empty).
static void buildSettingsControls(HWND window, const std::string& reason) {
    makeTitle(window, "Database Connection", 40, 22, 440);
    HWND hint = makeLabel(window, "Connect MonitorEveryPart to your MySQL or XAMPP database.\n"
                                  "XAMPP default: server 127.0.0.1, port 3306, user root, no password.", 40, 60, 440, 38);
    SetWindowLongPtrW(hint, GWLP_ID, IDC_SETTINGS_HINT);
    HWND reasonLabel = makeLabel(window, reason, 40, 104, 440, 36);
    SetWindowLongPtrW(reasonLabel, GWLP_ID, IDC_SETTINGS_REASON);

    makeLabel(window, "Server (host)", 40, 148, 300, 20);
    makeEdit(window, IDC_SETTINGS_HOST, 40, 170, 300, 28, 0);
    makeLabel(window, "Port", 352, 148, 128, 20);
    makeEdit(window, IDC_SETTINGS_PORT, 352, 170, 128, 28, ES_NUMBER);  // ES_NUMBER: digits only
    makeLabel(window, "MySQL user", 40, 210, 214, 20);
    makeEdit(window, IDC_SETTINGS_USER, 40, 232, 214, 28, 0);
    makeLabel(window, "MySQL password", 266, 210, 214, 20);
    makeEdit(window, IDC_SETTINGS_PASSWORD, 266, 232, 214, 28, ES_PASSWORD);
    makeLabel(window, "Database name", 40, 272, 440, 20);
    makeEdit(window, IDC_SETTINGS_DBNAME, 40, 294, 440, 28, 0);
    makeCheckbox(window, IDC_SETTINGS_SAMPLE, "Add sample areas, sensors, units and staff to a new database",
                 40, 332, 440);

    HWND status = makeLabel(window, "", 40, 366, 440, 52);
    SetWindowLongPtrW(status, GWLP_ID, IDC_SETTINGS_STATUS);

    makeButton(window, IDC_SETTINGS_TEST, "Test Connection", 40, 426, 214, 34);
    makeButton(window, IDC_SETTINGS_CREATE, "Create / Update Database", 266, 426, 214, 34);
    makeButton(window, IDC_SETTINGS_SAVE, "Save and Continue", 40, 470, 214, 34);
    makeButton(window, IDC_SETTINGS_CANCEL, appState.hLoginWindow != nullptr ? "Back to Login" : "Exit",
               266, 470, 214, 34);
    fillSettingsForm(window);
}

// Window procedure of the settings window.
static LRESULT CALLBACK settingsWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_SETTINGS_TEST:   handleTestClick(window); return 0;
        case IDC_SETTINGS_CREATE: handleCreateClick(window); return 0;
        case IDC_SETTINGS_SAVE:   handleSaveClick(window); return 0;
        case IDC_SETTINGS_CANCEL: DestroyWindow(window); return 0;
        }
        break;
    case WM_CTLCOLORSTATIC: {
        // Status in its result colour, the reason in amber, the hint grey, other labels normal.
        HDC hdc = (HDC)wParam;
        int id = GetDlgCtrlID((HWND)lParam);
        COLORREF color = COLOR_TEXT;
        if (id == IDC_SETTINGS_STATUS) color = appState.settingsStatusColor;
        if (id == IDC_SETTINGS_REASON) color = COLOR_AMBER;
        if (id == IDC_SETTINGS_HINT) color = COLOR_MUTED;
        SetTextColor(hdc, color);
        SetBkColor(hdc, COLOR_WHITE_BG);
        return (LRESULT)appState.brushBackground;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        // The wizard reuses these controls in a child panel, not a top-level window.
        if (window != appState.hSettingsWindow) return 0;
        appState.hSettingsWindow = nullptr;
        if (appState.hOnboardingWindow != nullptr) return 0;
        if (appState.hLoginWindow != nullptr) {
            showLoginWindow();
        } else {
            PostQuitMessage(0);  // nothing else is open: the program ends
        }
        return 0;
    }
    return handlePanelDefault(window, message, wParam, lParam);
}

// Builds the existing connection form as onboarding's first child panel.
// Navigation belongs to the wizard; Test and Create / Update stay on this form.
HWND createConnectionSetupPanel(HWND parent, const std::string& reason) {
    HWND panel = createPanelWindow(parent, L"MEPConnectionSetupPanel", settingsWindowProc);
    buildSettingsControls(panel, reason);
    DestroyWindow(GetDlgItem(panel, IDC_SETTINGS_SAVE));
    DestroyWindow(GetDlgItem(panel, IDC_SETTINGS_CANCEL));
    return panel;
}

// Opens the Database Connection window in the centre of the screen.
// reason: one or two lines explaining why it opened ("" when the user opened it).
void showSettingsWindow(const std::string& reason) {
    if (appState.hSettingsWindow != nullptr) {
        SetForegroundWindow(appState.hSettingsWindow);
        return;
    }
    WNDCLASSEXW windowClass = {};
    if (!GetClassInfoExW(appState.hInstance, L"MEPSettingsWindow", &windowClass)) {
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = settingsWindowProc;
        windowClass.hInstance = appState.hInstance;
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        windowClass.hIcon = appState.iconLarge;
        windowClass.hIconSm = appState.iconSmall;
        windowClass.hbrBackground = appState.brushBackground;
        windowClass.lpszClassName = L"MEPSettingsWindow";
        RegisterClassExW(&windowClass);
    }
    appState.settingsStatusColor = COLOR_MUTED;
    int width = 536;
    int height = 566;
    int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    appState.hSettingsWindow = CreateWindowExW(0, L"MEPSettingsWindow", L"MonitorEveryPart - Database Connection",
                                               WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                               x, y, width, height, nullptr, nullptr, appState.hInstance, nullptr);
    buildSettingsControls(appState.hSettingsWindow, reason);
    ShowWindow(appState.hSettingsWindow, SW_SHOW);
    UpdateWindow(appState.hSettingsWindow);
    SetFocus(GetDlgItem(appState.hSettingsWindow, IDC_SETTINGS_HOST));
}
