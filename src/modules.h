// =====================================================================
// modules.h
// Declarations of the functions that each window and module file offers
// to the rest of the program.
//
// Every module follows the same pattern:
//   createXxxPanel(parent) - builds the panel and its controls (hidden)
//   showXxxPanel()         - called when the user opens the module;
//                            reloads drop-downs and the list from MySQL
// =====================================================================
#pragma once

#include <windows.h>
#include <string>
#include <vector>
#include "app_state.h"   // AppConfig, Database, ReportResult

// ----- windows (main.cpp, ui_settings.cpp, ui_setup.cpp, ui_login.cpp, ui_main.cpp) -----
bool showStartWindow();                          // "Create First Admin" or Login, depending on the users table
void showSettingsWindow(const std::string& reason);  // Database Connection window
void showSetupWindow();
void showLoginWindow();
void createMainWindow();
void switchModule(int moduleIndex);

// ----- Dashboard (module_dashboard.cpp, module_dashboard_draw.cpp) -----
HWND createDashboardPanel(HWND parent);
void showDashboardPanel();
void refreshDashboard();
void paintDashboard(HWND panel, HDC hdc);

// ----- Requests (module_requests.cpp, module_requests_dispatch.cpp) -----
struct RequestInput {
    std::string requestType;
    std::string severity;
    int         areaId = 0;
    std::string callerName;
    std::string callerPhone;
    std::string description;
    std::string source;
};

HWND createRequestsPanel(HWND parent);
void showRequestsPanel();
void loadRequestsList(HWND panel);
bool insertRequest(const RequestInput& input, std::string& newRequestNo);
void openDispatchWindow(int requestId);
void changeRequestStatus(int requestId, const std::string& newStatus);

// ----- Noise Monitor (module_noise.cpp, noise_logic.cpp) -----
HWND createNoisePanel(HWND parent);
void showNoisePanel();
bool saveNoiseReading(int sensorId, double levelDb, std::string& autoRequestNo);
bool runSimulationTick(std::string& autoRequestsText);

// ----- Areas, Sensors, Units, Staff, Users, Activity Log -----
bool loadAreasIntoCombo(HWND combo);
HWND createAreasPanel(HWND parent);
void showAreasPanel();
HWND createSensorsPanel(HWND parent);
void showSensorsPanel();
HWND createUnitsPanel(HWND parent);
void showUnitsPanel();
HWND createStaffPanel(HWND parent);
void showStaffPanel();
HWND createUsersPanel(HWND parent);
void showUsersPanel();
HWND createLogsPanel(HWND parent);
void showLogsPanel();

// ----- Database setup and migrations (database_setup.cpp) -----
// Result of checkDatabaseStatus()
#define DB_STATUS_NO_SERVER    0   // cannot connect to MySQL at all
#define DB_STATUS_NO_DATABASE  1   // MySQL works, but the database does not exist yet
#define DB_STATUS_NEEDS_UPDATE 2   // the database exists but misses some migrations
#define DB_STATUS_READY        3   // everything is there

bool isDatabaseNameValid(const std::string& name);
int  getLatestDatabaseVersion();
bool getDatabaseVersion(Database& db, int& version);
int  checkDatabaseStatus(const AppConfig& config, std::string& message);
bool createOrUpdateDatabase(const AppConfig& config, bool addSampleData, std::string& message);

// ----- Reports and export (reports_data.cpp, module_reports.cpp, report_export.cpp) -----
struct ReportDefinition {
    std::string name;                  // shown in the drop-down
    std::string description;           // one sentence under the drop-down
    bool        usesDates = false;     // true: the SQL has two "?" for the From / To dates
    std::string sql;
    std::vector<std::string> columns;  // column headings, one per SELECT column
};

std::vector<ReportDefinition> getReportDefinitions();
bool runReport(int reportIndex, const std::string& fromDate, const std::string& toDate, ReportResult& result);
HWND createReportsPanel(HWND parent);
void showReportsPanel();
bool exportReportToCsv(HWND owner, const ReportResult& report, std::string& savedPath);
bool exportReportToHtml(HWND owner, const ReportResult& report, std::string& savedPath);
