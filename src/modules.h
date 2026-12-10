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

// ----- windows (ui_setup.cpp, ui_login.cpp, ui_main.cpp) -----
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
