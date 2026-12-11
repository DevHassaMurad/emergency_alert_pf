// =====================================================================
// app_state.h
// The single AppState struct that holds ALL shared data of the program:
// settings, the database connection, the login token, the current user,
// window handles, fonts and a little bit of module state.
//
// Why one global? Win32 window procedures (WndProc) are called by Windows
// with fixed parameters, so we cannot pass our own data into them. Keeping
// everything in ONE struct makes it easy to see what is shared.
// =====================================================================
#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "helpers.h"
#include "database.h"

// Module numbers (index into AppState::panels and the sidebar)
#define MODULE_DASHBOARD 0
#define MODULE_REQUESTS  1
#define MODULE_NOISE     2
#define MODULE_AREAS     3
#define MODULE_SENSORS   4
#define MODULE_UNITS     5
#define MODULE_STAFF     6
#define MODULE_USERS     7
#define MODULE_LOGS      8
#define MODULE_REPORTS   9
#define MODULE_COUNT     10

// Our own message: "please log out now". Posted (not sent) to the main
// window so the logout happens after the current click has finished.
#define WM_APP_LOGOUT (WM_APP + 1)

// Kinds of toast message (colour and symbol of the toast)
#define TOAST_SUCCESS 0   // green tick
#define TOAST_INFO    1   // blue "i"
#define TOAST_WARNING 2   // amber "!"
#define TOAST_ERROR   3   // red "x"

// One bar of the dashboard noise chart
struct AreaNoiseBar {
    std::string areaName;
    bool        hasReading = false;
    double      latestDb = 0.0;
    int         limitDb = 0;
};

// Numbers shown on the dashboard (filled by refreshDashboard)
struct DashboardData {
    std::string openRequests;
    std::string criticalOpen;
    std::string unitsAvailable;
    std::string staffOnDuty;
    std::string areasOverLimit;
    std::string avgResponse;
    int         criticalCount = 0;
    int         overLimitCount = 0;
    std::vector<AreaNoiseBar> bars;
};

// The result of the last report run in the Reports module (used by the exports)
struct ReportResult {
    std::string title;                 // e.g. "Requests by type"
    std::string period;                // e.g. "2026-11-11 to 2026-12-11", or "All records"
    std::vector<std::string> columns;  // column headings
    std::vector<DbRow> rows;           // one row per line of the report
};

struct AppState {
    // ----- program -----
    HINSTANCE hInstance = nullptr;
    AppConfig config;
    Database  db;

    // ----- session (filled after a successful login) -----
    std::string token;          // the JWT, kept in memory only
    int         userId = 0;
    std::string fullName;
    std::string username;
    std::string role;           // "Admin", "Operator" or "Viewer"
    bool        sessionExpired = false;
    int         failedLoginCount = 0;

    // ----- windows -----
    HWND hSettingsWindow = nullptr;   // Database Connection window (ui_settings.cpp)
    HWND hOnboardingWindow = nullptr;
    HWND onboardingPanels[3] = {};
    int onboardingStep = 1;
    bool onboardingDatabaseReady = false;
    std::string onboardingUsername;
    HWND hLoginWindow = nullptr;
    HWND hMainWindow = nullptr;
    HWND hDispatchWindow = nullptr;
    HWND panels[MODULE_COUNT] = {};
    int  activeModule = MODULE_DASHBOARD;

    // ----- request being dispatched (used by the dispatch window) -----
    int         dispatchRequestId = 0;
    std::string dispatchRequestNo;
    std::string dispatchRequestType;

    // ----- fonts and brushes, created once in createFontsAndBrushes() -----
    HFONT  fontBody = nullptr;        // Segoe UI 10 pt
    HFONT  fontTitle = nullptr;       // Segoe UI Semibold 16 pt
    HFONT  fontBig = nullptr;         // Segoe UI Semibold 20 pt (dashboard numbers)
    HFONT  fontSemibold = nullptr;    // Segoe UI Semibold 10 pt
    HBRUSH brushBackground = nullptr; // white
    HBRUSH brushSidebar = nullptr;    // light grey sidebar

    // ----- logo icons, loaded once from the exe (resources\app.ico) -----
    HICON iconSmall = nullptr;        // 16 px: title bars
    HICON iconLarge = nullptr;        // 32 px: Alt+Tab and the header logo
    HICON iconLogin = nullptr;        // 48 px: login window logo

    // ----- the toast (small pop-up message, see ui_toast.cpp) -----
    HWND        hToast = nullptr;
    int         toastKind = 0;        // TOAST_SUCCESS, TOAST_INFO, TOAST_WARNING or TOAST_ERROR
    std::string toastTitle;
    std::string toastText;
    int         toastAlpha = 0;       // 0 = invisible ... 255 = solid (used to fade in and out)
    bool        toastClosing = false; // true while it fades out

    // ----- module state -----
    DashboardData dashboard;
    ReportResult  report;                 // last report shown in the Reports module
    COLORREF      settingsStatusColor = 0; // colour of the status text in the Database Connection window
    bool          simulationRunning = false;
};

// The one and only AppState object. It is defined in main.cpp.
extern AppState appState;
