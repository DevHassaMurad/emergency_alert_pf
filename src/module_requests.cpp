// =====================================================================
// module_requests.cpp
// Requests module: the "create request" form, the list with a status
// filter and a search box, and the action buttons (Dispatch Unit, Mark On
// Scene, Resolve, False Alarm). Dispatching and status changes are in
// module_requests_dispatch.cpp.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdio>
#include <cstdlib>

// Control IDs (Requests uses the 2000s)
#define IDC_REQ_TYPE          2001
#define IDC_REQ_SEVERITY      2002
#define IDC_REQ_AREA          2003
#define IDC_REQ_CALLER_NAME   2004
#define IDC_REQ_CALLER_PHONE  2005
#define IDC_REQ_SOURCE        2006
#define IDC_REQ_DESCRIPTION   2007
#define IDC_REQ_CREATE        2008
#define IDC_REQ_CLEAR         2009
#define IDC_REQ_FILTER_STATUS 2010
#define IDC_REQ_SEARCH        2011
#define IDC_REQ_SEARCH_BUTTON 2012
#define IDC_REQ_LIST          2013
#define IDC_REQ_DISPATCH      2014
#define IDC_REQ_ON_SCENE      2015
#define IDC_REQ_RESOLVE       2016
#define IDC_REQ_FALSE_ALARM   2017
#define IDC_REQ_DETAILS       2018

// Declared here because loadRequestsList() (above its definition) uses it.
static void updateActionButtons(HWND panel);

// Inserts a new request and gives it the next number (REQ-0001, REQ-0002, ...).
// input: the request values, newRequestNo: receives the new number.
// Returns true on success. Also used by the noise monitor for automatic requests.
bool insertRequest(const RequestInput& input, std::string& newRequestNo) {
    // Transaction: the INSERT and the UPDATE that sets the number must both
    // succeed, otherwise we would keep a request without a number.
    if (!appState.db.beginTransaction()) {
        return false;
    }
    std::string createdBy = appState.userId > 0 ? std::to_string(appState.userId) : "";
    // Prepared statement: typed text is sent separately from the SQL (prevents SQL injection).
    bool ok = appState.db.execute(
        "INSERT INTO requests (request_type, severity, area_id, caller_name, caller_phone, description, "
        "source, status, created_by, created_at) "
        "VALUES (?, ?, ?, NULLIF(?, ''), NULLIF(?, ''), ?, ?, 'New', NULLIF(?, ''), NOW())",
        {input.requestType, input.severity, std::to_string(input.areaId), input.callerName,
         input.callerPhone, input.description, input.source, createdBy});
    if (ok) {
        // The number is built from the new AUTO_INCREMENT id, e.g. id 7 -> "REQ-0007".
        char number[16];
        snprintf(number, sizeof(number), "REQ-%04lld", appState.db.getLastInsertId());
        newRequestNo = number;
        ok = appState.db.execute("UPDATE requests SET request_no = ? WHERE id = ?",
                                 {newRequestNo, std::to_string(appState.db.getLastInsertId())});
    }
    if (ok && appState.db.commit()) {
        return true;
    }
    appState.db.rollback();
    return false;
}

// Reloads the request list using the status filter and the search text.
// panel: the requests panel.
void loadRequestsList(HWND panel) {
    std::string status = getComboText(GetDlgItem(panel, IDC_REQ_FILTER_STATUS));
    if (status == "All statuses") status = "All";
    std::string search = "%" + getFieldText(panel, IDC_REQ_SEARCH) + "%";
    std::vector<DbRow> rows;
    // Prepared statement: the filter and search text are bound, never joined into the SQL.
    bool ok = appState.db.query(
        "SELECT r.id, r.request_no, r.request_type, r.severity, a.name, r.status, "
        "IFNULL(u.unit_code, '-'), DATE_FORMAT(r.created_at, '%Y-%m-%d %H:%i') "
        "FROM requests r JOIN areas a ON a.id = r.area_id "
        "LEFT JOIN units u ON u.id = r.assigned_unit_id "
        "WHERE (? = 'All' OR r.status = ?) AND (r.request_no LIKE ? OR a.name LIKE ?) "
        "ORDER BY r.id DESC LIMIT 500",
        {status, status, search, search}, rows);
    if (!ok) {
        appState.db.reportError(panel, "Could not load the requests.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_REQ_LIST);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4], row[5], row[6], row[7]}, std::atoi(row[0].c_str()));
    }
    setFieldText(panel, IDC_REQ_DETAILS, "Select a request to see its details.");
    updateActionButtons(panel);  // nothing is selected now, so grey out the action buttons
}

// Enables only the action buttons that make sense for the selected request's status.
// panel: the requests panel.
static void updateActionButtons(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_REQ_LIST);
    int row = getSelectedRow(list);
    std::string status = row >= 0 ? getListCell(list, row, 4) : "";
    bool canAct = currentRoleIs(appState, {"Admin", "Operator"});
    bool isOpen = status == "New" || status == "Dispatched" || status == "On Scene";
    enableControl(panel, IDC_REQ_DISPATCH, canAct && status == "New");
    enableControl(panel, IDC_REQ_ON_SCENE, canAct && status == "Dispatched");
    enableControl(panel, IDC_REQ_RESOLVE, canAct && isOpen);
    enableControl(panel, IDC_REQ_FALSE_ALARM, canAct && isOpen);
}

// Shows caller, description and timestamps of the selected request under the list.
// panel: the requests panel.
static void showSelectedRequestDetails(HWND panel) {
    int requestId = getSelectedId(GetDlgItem(panel, IDC_REQ_LIST));
    if (requestId == 0) {
        setFieldText(panel, IDC_REQ_DETAILS, "Select a request to see its details.");
        return;
    }
    std::vector<DbRow> rows;
    // Prepared statement prevents SQL injection.
    bool ok = appState.db.query(
        "SELECT IFNULL(caller_name, '-'), IFNULL(caller_phone, '-'), source, IFNULL(description, ''), "
        "IFNULL(DATE_FORMAT(dispatched_at, '%H:%i'), '-'), IFNULL(DATE_FORMAT(arrived_at, '%H:%i'), '-'), "
        "IFNULL(DATE_FORMAT(resolved_at, '%H:%i'), '-') FROM requests WHERE id = ?",
        {std::to_string(requestId)}, rows);
    if (!ok || rows.empty()) {
        return;
    }
    DbRow& r = rows[0];
    std::string text = "Caller: " + r[0] + " (" + r[1] + ")   Source: " + r[2] + "   Dispatched: " + r[4] +
                       "   On scene: " + r[5] + "   Closed: " + r[6] + "\r\n" + r[3];
    setFieldText(panel, IDC_REQ_DETAILS, text);
}

// Empties the create form and selects the first item of each drop-down.
static void clearRequestForm(HWND panel) {
    SendMessageW(GetDlgItem(panel, IDC_REQ_TYPE), CB_SETCURSEL, 0, 0);
    SendMessageW(GetDlgItem(panel, IDC_REQ_SEVERITY), CB_SETCURSEL, 0, 0);
    SendMessageW(GetDlgItem(panel, IDC_REQ_AREA), CB_SETCURSEL, 0, 0);
    SendMessageW(GetDlgItem(panel, IDC_REQ_SOURCE), CB_SETCURSEL, 0, 0);
    setFieldText(panel, IDC_REQ_CALLER_NAME, "");
    setFieldText(panel, IDC_REQ_CALLER_PHONE, "");
    setFieldText(panel, IDC_REQ_DESCRIPTION, "");
}

// Reads and checks the form. input: receives the values.
// Returns false (after showing a message and focusing the field) when something is wrong.
static bool readRequestForm(HWND panel, RequestInput& input) {
    input.requestType = getComboText(GetDlgItem(panel, IDC_REQ_TYPE));
    input.severity = getComboText(GetDlgItem(panel, IDC_REQ_SEVERITY));
    input.areaId = getComboData(GetDlgItem(panel, IDC_REQ_AREA));
    input.callerName = getFieldText(panel, IDC_REQ_CALLER_NAME);
    input.callerPhone = getFieldText(panel, IDC_REQ_CALLER_PHONE);
    input.source = getComboText(GetDlgItem(panel, IDC_REQ_SOURCE));
    input.description = getFieldText(panel, IDC_REQ_DESCRIPTION);

    if (input.areaId <= 0) {
        showFieldError(panel, GetDlgItem(panel, IDC_REQ_AREA), "Please choose an area.");
        return false;
    }
    if (input.callerName.size() < 2 || input.callerName.size() > 100) {
        showFieldError(panel, GetDlgItem(panel, IDC_REQ_CALLER_NAME), "Caller name must be 2 to 100 characters.");
        return false;
    }
    if (!isDigitsOnly(input.callerPhone) || input.callerPhone.size() < 7 || input.callerPhone.size() > 15) {
        showFieldError(panel, GetDlgItem(panel, IDC_REQ_CALLER_PHONE), "Caller phone must be 7 to 15 digits only.");
        return false;
    }
    if (input.description.size() > 1000) {
        showFieldError(panel, GetDlgItem(panel, IDC_REQ_DESCRIPTION), "Description can be at most 1000 characters.");
        return false;
    }
    return true;
}

// Handles the "Create Request" button. panel: the requests panel.
static void createRequestFromForm(HWND panel) {
    if (!requireRole(appState, {"Admin", "Operator"})) {
        return;
    }
    RequestInput input;
    if (!readRequestForm(panel, input)) {
        return;
    }
    std::string newRequestNo;
    if (!insertRequest(input, newRequestNo)) {
        appState.db.reportError(panel, "Could not create the request.");
        return;
    }
    std::string areaName = getComboText(GetDlgItem(panel, IDC_REQ_AREA));
    logActivity(appState, "Create Request", newRequestNo + " " + input.requestType + " (" + input.severity +
                ") in " + areaName);
    showInfo(panel, "Request " + newRequestNo + " was created.");
    clearRequestForm(panel);
    loadRequestsList(panel);
}

// Places the list, details text and action buttons for the panel size.
static void layoutRequestsPanel(HWND panel, int width, int height) {
    int listWidth = width - LAYOUT_LIST_X - LAYOUT_MARGIN;
    MoveWindow(GetDlgItem(panel, IDC_REQ_LIST), LAYOUT_LIST_X, 100, listWidth, height - 100 - 112, TRUE);
    MoveWindow(GetDlgItem(panel, IDC_REQ_DETAILS), LAYOUT_LIST_X, height - 104, listWidth, 48, TRUE);
    int buttonIds[4] = {IDC_REQ_DISPATCH, IDC_REQ_ON_SCENE, IDC_REQ_RESOLVE, IDC_REQ_FALSE_ALARM};
    for (int i = 0; i < 4; i++) {
        MoveWindow(GetDlgItem(panel, buttonIds[i]), LAYOUT_LIST_X + i * 136, height - 48, 126, 32, TRUE);
    }
}

// Handles a click on one of the four action buttons. id: the button id.
static void handleActionButton(HWND panel, int id) {
    int requestId = getSelectedId(GetDlgItem(panel, IDC_REQ_LIST));
    if (requestId == 0) {
        showError(panel, "Please select a request in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin", "Operator"})) {
        return;
    }
    if (id == IDC_REQ_DISPATCH) openDispatchWindow(requestId);
    else if (id == IDC_REQ_ON_SCENE) changeRequestStatus(requestId, "On Scene");
    else if (id == IDC_REQ_RESOLVE) changeRequestStatus(requestId, "Resolved");
    else if (id == IDC_REQ_FALSE_ALARM) changeRequestStatus(requestId, "False Alarm");
}

// Window procedure of the requests panel.
static LRESULT CALLBACK requestsPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);  // which event, e.g. CBN_SELCHANGE = new combo choice
        if (id == IDC_REQ_CREATE) createRequestFromForm(panel);
        else if (id == IDC_REQ_CLEAR) clearRequestForm(panel);
        else if (id == IDC_REQ_SEARCH_BUTTON) loadRequestsList(panel);
        else if (id == IDC_REQ_FILTER_STATUS && code == CBN_SELCHANGE) loadRequestsList(panel);
        else if (id >= IDC_REQ_DISPATCH && id <= IDC_REQ_FALSE_ALARM) handleActionButton(panel, id);
        updateActionButtons(panel);
        return 0;
    }
    case WM_NOTIFY: {
        // The ListView tells us when the selected row changes.
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_REQ_LIST && header->code == LVN_ITEMCHANGED) {
            NMLISTVIEW* change = (NMLISTVIEW*)lParam;
            if (change->uNewState & LVIS_SELECTED) {
                showSelectedRequestDetails(panel);
            }
            updateActionButtons(panel);
        }
        return 0;
    }
    case WM_SIZE:
        layoutRequestsPanel(panel, LOWORD(lParam), HIWORD(lParam));
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the form controls on the left side of the panel.
static void buildRequestForm(HWND panel) {
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeLabel(panel, "Type", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_REQ_TYPE, x, y + 20, w),
                  {"Gunshot", "Explosion", "Vehicle Collision", "Glass Break", "Scream / Distress",
                   "Fire Alarm", "Noise Violation", "Medical", "Other"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Severity", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_REQ_SEVERITY, x, y + 20, w), {"Low", "Medium", "High", "Critical"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Area", x, y, w, 20);
    makeCombo(panel, IDC_REQ_AREA, x, y + 20, w);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Caller name", x, y, w, 20);
    makeEdit(panel, IDC_REQ_CALLER_NAME, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Caller phone (digits only)", x, y, w, 20);
    makeEdit(panel, IDC_REQ_CALLER_PHONE, x, y + 20, w, 26, ES_NUMBER);  // ES_NUMBER blocks letters
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Source", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_REQ_SOURCE, x, y + 20, w), {"Phone Call", "Walk-in"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Description", x, y, w, 20);
    makeEdit(panel, IDC_REQ_DESCRIPTION, x, y + 20, w, 64, ES_MULTILINE | ES_WANTRETURN);
    y += 96;
    makeButton(panel, IDC_REQ_CREATE, "Create Request", x, y, 116, 32);
    makeButton(panel, IDC_REQ_CLEAR, "Clear", x + 124, y, 116, 32);
}

// Creates the requests panel. parent: the main window. Returns the panel handle.
HWND createRequestsPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPRequestsPanel", requestsPanelProc);
    makeTitle(panel, "Emergency Requests", LAYOUT_MARGIN, LAYOUT_TITLE_Y, 400);
    buildRequestForm(panel);

    addComboItems(makeCombo(panel, IDC_REQ_FILTER_STATUS, LAYOUT_LIST_X, LAYOUT_TOP_Y, 150),
                  {"All statuses", "New", "Dispatched", "On Scene", "Resolved", "False Alarm"});
    HWND search = makeEdit(panel, IDC_REQ_SEARCH, LAYOUT_LIST_X + 160, LAYOUT_TOP_Y, 220, 26, 0);
    SendMessageW(search, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search request no or area");  // grey hint text
    makeButton(panel, IDC_REQ_SEARCH_BUTTON, "Search", LAYOUT_LIST_X + 390, LAYOUT_TOP_Y - 1, 90, 28);

    HWND list = makeListView(panel, IDC_REQ_LIST, LAYOUT_LIST_X, 100, 600, 300);
    addListColumn(list, 0, "Request No", 90);
    addListColumn(list, 1, "Type", 130);
    addListColumn(list, 2, "Severity", 70);
    addListColumn(list, 3, "Area", 140);
    addListColumn(list, 4, "Status", 90);
    addListColumn(list, 5, "Unit", 70);
    addListColumn(list, 6, "Created", 120);
    HWND details = makeLabel(panel, "", LAYOUT_LIST_X, 420, 600, 48);
    SetWindowLongPtrW(details, GWLP_ID, IDC_REQ_DETAILS);

    makeButton(panel, IDC_REQ_DISPATCH, "Dispatch Unit", 0, 0, 10, 10);
    makeButton(panel, IDC_REQ_ON_SCENE, "Mark On Scene", 0, 0, 10, 10);
    makeButton(panel, IDC_REQ_RESOLVE, "Resolve", 0, 0, 10, 10);
    makeButton(panel, IDC_REQ_FALSE_ALARM, "False Alarm", 0, 0, 10, 10);

    // Viewers can only look: disable creating.
    bool canEdit = currentRoleIs(appState, {"Admin", "Operator"});
    enableControl(panel, IDC_REQ_CREATE, canEdit);
    updateActionButtons(panel);
    return panel;
}

// Called when the user opens Requests: reloads the area list and the requests.
void showRequestsPanel() {
    HWND panel = appState.panels[MODULE_REQUESTS];
    loadAreasIntoCombo(GetDlgItem(panel, IDC_REQ_AREA));
    loadRequestsList(panel);
    updateActionButtons(panel);
}
