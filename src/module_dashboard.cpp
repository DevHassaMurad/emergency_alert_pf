// =====================================================================
// module_dashboard.cpp
// Dashboard module: loads the KPI numbers, the latest noise level per
// area and the latest 10 requests. Refreshes every 10 seconds.
// The drawing (cards and bar chart) is in module_dashboard_draw.cpp.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Dashboard uses the 1000s)
#define IDC_DASH_REFRESH 1001
#define IDC_DASH_LIST    1002

#define DASHBOARD_TIMER_ID 1
#define DASHBOARD_LIST_Y   410   // the list starts under the cards and the chart

// Runs a COUNT-style query and returns its single value as text ("0" if empty).
// sql: a query without user input. Returns "?" when the query failed.
static std::string loadSingleValue(const std::string& sql) {
    std::string value;
    if (!appState.db.queryValue(sql, {}, value)) {
        return "?";
    }
    return value.empty() ? "0" : value;
}

// Loads the six KPI numbers into appState.dashboard. Returns false on a database error.
static bool loadKpiValues() {
    DashboardData& data = appState.dashboard;
    data.openRequests = loadSingleValue(
        "SELECT COUNT(*) FROM requests WHERE status IN ('New','Dispatched','On Scene')");
    data.criticalOpen = loadSingleValue(
        "SELECT COUNT(*) FROM requests WHERE status IN ('New','Dispatched','On Scene') AND severity = 'Critical'");
    data.criticalCount = std::atoi(data.criticalOpen.c_str());

    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT IFNULL(SUM(status = 'Available'), 0), COUNT(*) FROM units", {}, rows)) {
        return false;
    }
    data.unitsAvailable = rows.empty() ? "0 / 0" : rows[0][0] + " / " + rows[0][1];

    if (!appState.db.query("SELECT IFNULL(SUM(is_on_duty), 0), COUNT(*) FROM staff", {}, rows)) {
        return false;
    }
    data.staffOnDuty = rows.empty() ? "0 / 0" : rows[0][0] + " / " + rows[0][1];

    // Average minutes from "created" to "unit arrived on scene".
    std::string average = loadSingleValue(
        "SELECT ROUND(AVG(TIMESTAMPDIFF(SECOND, created_at, arrived_at)) / 60, 1) "
        "FROM requests WHERE arrived_at IS NOT NULL");
    data.avgResponse = (average == "0" || average == "?") ? "-" : average + " min";
    return data.openRequests != "?" && data.criticalOpen != "?";
}

// Loads the latest reading of every area for the bar chart and counts
// the areas over their current (day or night) limit. Returns false on error.
static bool loadNoiseBars() {
    std::vector<DbRow> rows;
    // For each area, a sub-query picks the newest reading of any of its sensors.
    bool ok = appState.db.query(
        "SELECT a.name, a.day_limit_db, a.night_limit_db, "
        "  (SELECT r.level_db FROM noise_readings r JOIN sensors s ON s.id = r.sensor_id "
        "   WHERE s.area_id = a.id ORDER BY r.id DESC LIMIT 1) AS latest "
        "FROM areas a ORDER BY a.name", {}, rows);
    if (!ok) {
        return false;
    }
    bool night = isNightTime();
    DashboardData& data = appState.dashboard;
    data.bars.clear();
    data.overLimitCount = 0;
    for (const DbRow& row : rows) {
        AreaNoiseBar bar;
        bar.areaName = row[0];
        bar.limitDb = std::atoi((night ? row[2] : row[1]).c_str());
        bar.hasReading = !row[3].empty();
        bar.latestDb = bar.hasReading ? std::atof(row[3].c_str()) : 0.0;
        if (bar.hasReading && bar.latestDb > bar.limitDb) {
            data.overLimitCount++;
        }
        data.bars.push_back(bar);
    }
    data.areasOverLimit = std::to_string(data.overLimitCount) + " / " + std::to_string(rows.size());
    return true;
}

// Fills the "latest 10 requests" list. panel: the dashboard panel. Returns false on error.
static bool loadLatestRequests(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_DASH_LIST);
    std::vector<DbRow> rows;
    bool ok = appState.db.query(
        "SELECT r.id, r.request_no, r.request_type, r.severity, a.name, r.status, "
        "DATE_FORMAT(r.created_at, '%Y-%m-%d %H:%i') "
        "FROM requests r JOIN areas a ON a.id = r.area_id ORDER BY r.id DESC LIMIT 10", {}, rows);
    if (!ok) {
        return false;
    }
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4], row[5], row[6]}, std::atoi(row[0].c_str()));
    }
    return true;
}

// Reloads every dashboard number, the chart and the list, then repaints.
void refreshDashboard() {
    HWND panel = appState.panels[MODULE_DASHBOARD];
    if (panel == nullptr) {
        return;
    }
    if (!loadKpiValues() || !loadNoiseBars() || !loadLatestRequests(panel)) {
        appState.db.reportError(panel, "Could not load the dashboard data.");
        return;
    }
    // Repaint only the area above the list (cards + chart).
    RECT area;
    GetClientRect(panel, &area);
    area.bottom = DASHBOARD_LIST_Y;
    InvalidateRect(panel, &area, FALSE);
}

// Called when the user opens the Dashboard.
void showDashboardPanel() {
    refreshDashboard();
}

// Window procedure of the dashboard panel.
static LRESULT CALLBACK dashboardPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_DASH_REFRESH && requireRole(appState, {"Admin", "Operator", "Viewer"})) {
            refreshDashboard();
        }
        return 0;
    case WM_TIMER:
        // Auto-refresh every 10 seconds, but only while the dashboard is visible.
        if (wParam == DASHBOARD_TIMER_ID && IsWindowVisible(panel) &&
            requireRole(appState, {"Admin", "Operator", "Viewer"})) {
            refreshDashboard();
        }
        return 0;
    case WM_SIZE: {
        int width = LOWORD(lParam);
        int height = HIWORD(lParam);
        MoveWindow(GetDlgItem(panel, IDC_DASH_REFRESH), width - LAYOUT_MARGIN - 100, LAYOUT_TITLE_Y, 100, 30, TRUE);
        MoveWindow(GetDlgItem(panel, IDC_DASH_LIST), LAYOUT_MARGIN, DASHBOARD_LIST_Y + 26,
                   width - 2 * LAYOUT_MARGIN, height - DASHBOARD_LIST_Y - 26 - 16, TRUE);
        InvalidateRect(panel, nullptr, FALSE);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;  // WM_PAINT paints the whole background itself (no flicker)
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC hdc = BeginPaint(panel, &paint);
        paintDashboard(panel, hdc);
        EndPaint(panel, &paint);
        return 0;
    }
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the dashboard panel with its Refresh button and request list.
// parent: the main window. Returns the panel handle.
HWND createDashboardPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPDashboardPanel", dashboardPanelProc);
    makeButton(panel, IDC_DASH_REFRESH, "Refresh", 700, LAYOUT_TITLE_Y, 100, 30);
    HWND list = makeListView(panel, IDC_DASH_LIST, LAYOUT_MARGIN, DASHBOARD_LIST_Y + 26, 800, 150);
    addListColumn(list, 0, "Request No", 100);
    addListColumn(list, 1, "Type", 150);
    addListColumn(list, 2, "Severity", 90);
    addListColumn(list, 3, "Area", 170);
    addListColumn(list, 4, "Status", 110);
    addListColumn(list, 5, "Created", 150);
    SetTimer(panel, DASHBOARD_TIMER_ID, 10000, nullptr);  // auto-refresh every 10 seconds
    return panel;
}
