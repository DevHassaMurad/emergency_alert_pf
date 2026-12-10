// =====================================================================
// module_logs.cpp
// Activity Log module: shows the latest 200 rows of activity_log
// (logins, failed logins, logouts, creates, updates, deletes, dispatches
// and status changes), with a drop-down to filter by user. Read-only.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Activity Log uses the 9000s)
#define IDC_LOGS_USER    9001
#define IDC_LOGS_REFRESH 9002
#define IDC_LOGS_LIST    9003

// Fills the user filter with "All users" (data 0) and every user (data = user id).
static bool loadUserFilter(HWND combo) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT id, username FROM users ORDER BY username", {}, rows)) {
        return false;
    }
    int oldId = getComboData(combo);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    addComboItem(combo, "All users", 0);
    for (const DbRow& row : rows) {
        addComboItem(combo, row[1], std::atoi(row[0].c_str()));
    }
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
    if (oldId > 0) {
        selectComboByData(combo, oldId);
    }
    return true;
}

// Reloads the latest 200 log rows for the chosen user (or all users).
static void loadLogsList(HWND panel) {
    int userId = getComboData(GetDlgItem(panel, IDC_LOGS_USER));
    if (userId < 0) userId = 0;
    std::string user = std::to_string(userId);
    std::vector<DbRow> rows;
    // "? = 0" means no filter; the id is bound with a prepared statement (prevents SQL injection).
    bool ok = appState.db.query(
        "SELECT l.id, DATE_FORMAT(l.created_at, '%Y-%m-%d %H:%i:%s'), IFNULL(u.username, '-'), l.action, "
        "IFNULL(l.details, '') FROM activity_log l LEFT JOIN users u ON u.id = l.user_id "
        "WHERE (? = 0 OR l.user_id = ?) ORDER BY l.id DESC LIMIT 200", {user, user}, rows);
    if (!ok) {
        appState.db.reportError(panel, "Could not load the activity log.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_LOGS_LIST);
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4]}, std::atoi(row[0].c_str()));
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
}

// Window procedure of the activity log panel.
static LRESULT CALLBACK logsPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        bool filterChanged = (id == IDC_LOGS_USER && HIWORD(wParam) == CBN_SELCHANGE);
        if ((id == IDC_LOGS_REFRESH || filterChanged) && requireRole(appState, {"Admin", "Operator", "Viewer"})) {
            loadLogsList(panel);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_LOGS_LIST), LAYOUT_MARGIN, LAYOUT_TOP_Y + 40,
                   LOWORD(lParam) - 2 * LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 40 - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the activity log panel. parent: the main window. Returns the panel handle.
HWND createLogsPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPLogsPanel", logsPanelProc);
    makeTitle(panel, "Activity Log", LAYOUT_MARGIN, LAYOUT_TITLE_Y, 400);
    makeLabel(panel, "Filter by user:", LAYOUT_MARGIN, LAYOUT_TOP_Y + 4, 100, 22);
    makeCombo(panel, IDC_LOGS_USER, LAYOUT_MARGIN + 104, LAYOUT_TOP_Y, 220);
    makeButton(panel, IDC_LOGS_REFRESH, "Refresh", LAYOUT_MARGIN + 336, LAYOUT_TOP_Y - 1, 90, 28);
    HWND list = makeListView(panel, IDC_LOGS_LIST, LAYOUT_MARGIN, LAYOUT_TOP_Y + 40, 800, 400);
    addListColumn(list, 0, "Time", 150);
    addListColumn(list, 1, "User", 110);
    addListColumn(list, 2, "Action", 130);
    addListColumn(list, 3, "Details", 480);
    return panel;
}

// Called when the user opens the Activity Log.
void showLogsPanel() {
    HWND panel = appState.panels[MODULE_LOGS];
    if (!loadUserFilter(GetDlgItem(panel, IDC_LOGS_USER))) {
        appState.db.reportError(panel, "Could not load the user list.");
        return;
    }
    loadLogsList(panel);
}
