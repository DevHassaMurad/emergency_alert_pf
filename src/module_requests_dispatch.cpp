// =====================================================================
// module_requests_dispatch.cpp
// The "Dispatch Unit" window and request status changes.
//
// The dispatch window lists ONLY Available units. The recommended unit
// type for the request is listed first and pre-selected:
//   Gunshot / Glass Break / Scream / Noise Violation -> Police
//   Fire Alarm / Explosion                           -> Fire
//   Vehicle Collision / Medical                      -> Ambulance
//
// Every change touches TWO tables (requests + units), so it runs inside
// a MySQL transaction: either both updates are saved, or neither is.
// Without it, a crash between the two updates could leave a request
// "Dispatched" while its unit still shows "Available".
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs of the dispatch window (Requests uses the 2000s)
#define IDC_DISPATCH_INFO   2101
#define IDC_DISPATCH_LIST   2102
#define IDC_DISPATCH_OK     IDOK      // Enter = Dispatch
#define IDC_DISPATCH_CANCEL IDCANCEL  // Esc = Cancel

// Returns the unit type that best fits a request type.
static std::string recommendedUnitType(const std::string& requestType) {
    if (requestType == "Fire Alarm" || requestType == "Explosion") return "Fire";
    if (requestType == "Vehicle Collision" || requestType == "Medical") return "Ambulance";
    return "Police";  // Gunshot, Glass Break, Scream / Distress, Noise Violation, Other
}

// Fills the dispatch list with Available units, recommended type first.
// window: the dispatch window. Returns how many units were added (-1 on error).
static int loadAvailableUnits(HWND window) {
    std::string recommended = recommendedUnitType(appState.dispatchRequestType);
    std::vector<DbRow> rows;
    // "(u.unit_type = ?) DESC" puts rows of the recommended type at the top.
    bool ok = appState.db.query(
        "SELECT u.id, u.unit_code, u.unit_type, a.name, u.vehicle_no FROM units u "
        "JOIN areas a ON a.id = u.base_area_id WHERE u.status = 'Available' "
        "ORDER BY (u.unit_type = ?) DESC, u.unit_code", {recommended}, rows);
    if (!ok) {
        return -1;
    }
    HWND list = GetDlgItem(window, IDC_DISPATCH_LIST);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4]}, std::atoi(row[0].c_str()));
    }
    // Pre-select the first unit if it has the recommended type.
    if (!rows.empty() && rows[0][2] == recommended) {
        ListView_SetItemState(list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    return (int)rows.size();
}

// Dispatches unitId to the request inside a transaction.
// Returns true on success. Shows its own message on failure.
static bool dispatchUnitToRequest(HWND window, int unitId) {
    std::string requestId = std::to_string(appState.dispatchRequestId);
    std::string unit = std::to_string(unitId);
    if (!appState.db.beginTransaction()) {
        appState.db.reportError(window, "Could not start the dispatch.");
        return false;
    }
    // Both UPDATEs check the old status, so two operators cannot grab the same unit.
    bool ok = appState.db.execute(
        "UPDATE requests SET status = 'Dispatched', assigned_unit_id = ?, dispatched_at = NOW() "
        "WHERE id = ? AND status = 'New'", {unit, requestId});
    bool requestChanged = ok && appState.db.getAffectedRows() == 1;
    ok = ok && appState.db.execute(
        "UPDATE units SET status = 'Dispatched' WHERE id = ? AND status = 'Available'", {unit});
    bool unitChanged = ok && appState.db.getAffectedRows() == 1;

    if (ok && requestChanged && unitChanged && appState.db.commit()) {
        return true;
    }
    appState.db.rollback();  // undo whatever part already ran
    if (!ok) {
        appState.db.reportError(window, "Could not dispatch the unit.");
    } else {
        showError(window, "The request or the unit was changed by someone else. Please try again.");
    }
    return false;
}

// Closes the dispatch window and enables the main window again.
static void closeDispatchWindow(HWND window) {
    // Enable the main window BEFORE destroying this one, so Windows gives
    // the focus back to the main window instead of another program.
    EnableWindow(appState.hMainWindow, TRUE);
    DestroyWindow(window);
}

// Handles the Dispatch button in the dispatch window.
static void handleDispatchClick(HWND window) {
    HWND list = GetDlgItem(window, IDC_DISPATCH_LIST);
    int unitId = getSelectedId(list);
    if (unitId == 0) {
        showFieldError(window, list, "Please select a unit to dispatch.");
        return;
    }
    if (!requireRole(appState, {"Admin", "Operator"})) {
        closeDispatchWindow(window);
        return;
    }
    std::string unitCode = getListCell(list, getSelectedRow(list), 0);
    if (!dispatchUnitToRequest(window, unitId)) {
        return;
    }
    logActivity(appState, "Dispatch", unitCode + " dispatched to " + appState.dispatchRequestNo);
    showInfo(window, unitCode + " was dispatched to " + appState.dispatchRequestNo + ".");
    closeDispatchWindow(window);
    loadRequestsList(appState.panels[MODULE_REQUESTS]);
}

// Window procedure of the dispatch window.
static LRESULT CALLBACK dispatchWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_DISPATCH_OK) handleDispatchClick(window);
        else if (LOWORD(wParam) == IDC_DISPATCH_CANCEL) closeDispatchWindow(window);
        return 0;
    case WM_CLOSE:
        closeDispatchWindow(window);
        return 0;
    case WM_DESTROY:
        appState.hDispatchWindow = nullptr;
        return 0;
    }
    return handlePanelDefault(window, message, wParam, lParam);
}

// Creates the controls of the dispatch window.
static void buildDispatchControls(HWND window) {
    std::string info = "Request " + appState.dispatchRequestNo + " (" + appState.dispatchRequestType +
                       ").  Recommended unit type: " + recommendedUnitType(appState.dispatchRequestType);
    makeTitle(window, "Dispatch Unit", 20, 12, 460);
    HWND label = makeLabel(window, info, 20, 50, 520, 20);
    SetWindowLongPtrW(label, GWLP_ID, IDC_DISPATCH_INFO);
    makeLabel(window, "Available units", 20, 80, 520, 20);
    HWND list = makeListView(window, IDC_DISPATCH_LIST, 20, 102, 520, 200);
    addListColumn(list, 0, "Unit", 90);
    addListColumn(list, 1, "Type", 100);
    addListColumn(list, 2, "Base Area", 190);
    addListColumn(list, 3, "Vehicle", 110);
    makeButton(window, IDC_DISPATCH_OK, "Dispatch", 300, 316, 115, 32);
    makeButton(window, IDC_DISPATCH_CANCEL, "Cancel", 425, 316, 115, 32);
}

// Opens the dispatch window for a request that has status "New".
// requestId: the request to dispatch.
void openDispatchWindow(int requestId) {
    std::vector<DbRow> rows;
    // Prepared statement prevents SQL injection.
    if (!appState.db.query("SELECT request_no, request_type, status FROM requests WHERE id = ?",
                           {std::to_string(requestId)}, rows) || rows.empty()) {
        appState.db.reportError(appState.hMainWindow, "Could not read the request.");
        return;
    }
    if (rows[0][2] != "New") {
        showError(appState.hMainWindow, "Only requests with status New can be dispatched.");
        return;
    }
    appState.dispatchRequestId = requestId;
    appState.dispatchRequestNo = rows[0][0];
    appState.dispatchRequestType = rows[0][1];

    WNDCLASSEXW windowClass = {};
    if (!GetClassInfoExW(appState.hInstance, L"MEPDispatchWindow", &windowClass)) {
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = dispatchWindowProc;
        windowClass.hInstance = appState.hInstance;
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        windowClass.hbrBackground = appState.brushBackground;
        windowClass.lpszClassName = L"MEPDispatchWindow";
        RegisterClassExW(&windowClass);
    }
    RECT mainBox;
    GetWindowRect(appState.hMainWindow, &mainBox);
    int x = (mainBox.left + mainBox.right - 576) / 2;
    int y = (mainBox.top + mainBox.bottom - 400) / 2;
    // The main window is the owner, so this window always stays on top of it.
    HWND window = CreateWindowExW(WS_EX_DLGMODALFRAME, L"MEPDispatchWindow", L"Dispatch Unit",
                                  WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, 576, 400,
                                  appState.hMainWindow, nullptr, appState.hInstance, nullptr);
    appState.hDispatchWindow = window;
    buildDispatchControls(window);
    int count = loadAvailableUnits(window);
    if (count <= 0) {
        if (count < 0) appState.db.reportError(appState.hMainWindow, "Could not load the units.");
        else showError(appState.hMainWindow, "No units are available right now.");
        DestroyWindow(window);
        return;
    }
    // Disable the main window so the user must finish or cancel this window first (modal).
    EnableWindow(appState.hMainWindow, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(GetDlgItem(window, IDC_DISPATCH_LIST));
}

// Changes the status of a request and updates its unit in one transaction.
// requestId: the request, newStatus: "On Scene", "Resolved" or "False Alarm".
void changeRequestStatus(int requestId, const std::string& newStatus) {
    HWND owner = appState.hMainWindow;
    std::vector<DbRow> rows;
    // Prepared statement prevents SQL injection.
    if (!appState.db.query("SELECT request_no, status, IFNULL(assigned_unit_id, 0) FROM requests WHERE id = ?",
                           {std::to_string(requestId)}, rows) || rows.empty()) {
        appState.db.reportError(owner, "Could not read the request.");
        return;
    }
    std::string requestNo = rows[0][0];
    std::string oldStatus = rows[0][1];
    std::string unitId = rows[0][2];
    bool isOpen = oldStatus == "New" || oldStatus == "Dispatched" || oldStatus == "On Scene";
    if (newStatus == "On Scene" && oldStatus != "Dispatched") {
        showError(owner, "Only a Dispatched request can be marked On Scene.");
        return;
    }
    if (!isOpen) {
        showError(owner, "This request is already closed (" + oldStatus + ").");
        return;
    }
    if (newStatus != "On Scene" && !askYesNo(owner, "Mark " + requestNo + " as " + newStatus + "?")) {
        return;
    }

    // Pick the fixed SQL for this status (no user text is joined into it).
    std::string requestSql = (newStatus == "On Scene")
        ? "UPDATE requests SET status = ?, arrived_at = NOW() WHERE id = ?"
        : "UPDATE requests SET status = ?, resolved_at = NOW() WHERE id = ?";
    std::string unitStatus = (newStatus == "On Scene") ? "On Scene" : "Available";

    // Transaction: request and unit change together or not at all.
    bool ok = appState.db.beginTransaction();
    ok = ok && appState.db.execute(requestSql, {newStatus, std::to_string(requestId)});
    if (ok && unitId != "0") {
        ok = appState.db.execute("UPDATE units SET status = ? WHERE id = ?", {unitStatus, unitId});
    }
    if (!ok || !appState.db.commit()) {
        appState.db.rollback();
        appState.db.reportError(owner, "Could not change the request status.");
        return;
    }
    logActivity(appState, "Status Change", requestNo + ": " + oldStatus + " -> " + newStatus);
    showInfo(owner, requestNo + " is now " + newStatus + ".");
    loadRequestsList(appState.panels[MODULE_REQUESTS]);
}
