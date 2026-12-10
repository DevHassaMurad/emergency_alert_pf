// =====================================================================
// module_units.cpp
// Units module: add, view, update and delete response units
// (unit code, type, base area, vehicle number, status).
// Rules: a unit that is Dispatched or On Scene cannot be deleted, and its
// status is controlled by the Requests module while it is on a job.
// Only Admin can change units; Operator and Viewer can only look.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Units uses the 3000s)
#define IDC_UNITS_CODE    3001
#define IDC_UNITS_TYPE    3002
#define IDC_UNITS_AREA    3003
#define IDC_UNITS_VEHICLE 3004
#define IDC_UNITS_STATUS  3005
#define IDC_UNITS_SAVE    3006
#define IDC_UNITS_UPDATE  3007
#define IDC_UNITS_DELETE  3008
#define IDC_UNITS_CLEAR   3009
#define IDC_UNITS_LIST    3010

// Values typed in the unit form
struct UnitRecord {
    std::string unitCode;
    std::string unitType;
    int baseAreaId = 0;
    std::string vehicleNo;
    std::string status;
};

// Returns true for the two "on a job" statuses.
static bool isOnJob(const std::string& status) {
    return status == "Dispatched" || status == "On Scene";
}

// Reloads the units list. panel: the units panel.
static void loadUnitsIntoList(HWND panel) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT u.id, u.unit_code, u.unit_type, a.name, u.vehicle_no, u.status "
                           "FROM units u JOIN areas a ON a.id = u.base_area_id ORDER BY u.unit_code", {}, rows)) {
        appState.db.reportError(panel, "Could not load the units.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_UNITS_LIST);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4], row[5]}, std::atoi(row[0].c_str()));
    }
}

// Copies the selected row into the form.
static void fillUnitForm(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_UNITS_LIST);
    int row = getSelectedRow(list);
    if (row < 0) {
        return;
    }
    setFieldText(panel, IDC_UNITS_CODE, getListCell(list, row, 0));
    selectComboByText(GetDlgItem(panel, IDC_UNITS_TYPE), getListCell(list, row, 1));
    selectComboByText(GetDlgItem(panel, IDC_UNITS_AREA), getListCell(list, row, 2));
    setFieldText(panel, IDC_UNITS_VEHICLE, getListCell(list, row, 3));
    selectComboByText(GetDlgItem(panel, IDC_UNITS_STATUS), getListCell(list, row, 4));
}

// Empties the form and removes the list selection.
static void clearUnitForm(HWND panel) {
    setFieldText(panel, IDC_UNITS_CODE, "");
    SendMessageW(GetDlgItem(panel, IDC_UNITS_TYPE), CB_SETCURSEL, 0, 0);
    SendMessageW(GetDlgItem(panel, IDC_UNITS_AREA), CB_SETCURSEL, (WPARAM)-1, 0);
    setFieldText(panel, IDC_UNITS_VEHICLE, "");
    SendMessageW(GetDlgItem(panel, IDC_UNITS_STATUS), CB_SETCURSEL, 0, 0);
    ListView_SetItemState(GetDlgItem(panel, IDC_UNITS_LIST), -1, 0, LVIS_SELECTED);
}

// Reads and validates the form. unit: receives the values.
// Returns false (after a message) when a field is wrong.
static bool readUnitForm(HWND panel, UnitRecord& unit) {
    unit.unitCode = getFieldText(panel, IDC_UNITS_CODE);
    unit.unitType = getComboText(GetDlgItem(panel, IDC_UNITS_TYPE));
    unit.baseAreaId = getComboData(GetDlgItem(panel, IDC_UNITS_AREA));
    unit.vehicleNo = getFieldText(panel, IDC_UNITS_VEHICLE);
    unit.status = getComboText(GetDlgItem(panel, IDC_UNITS_STATUS));
    if (unit.unitCode.size() < 3 || unit.unitCode.size() > 20 || !isCodeText(unit.unitCode)) {
        showFieldError(panel, GetDlgItem(panel, IDC_UNITS_CODE),
                       "Unit code must be 3 to 20 characters: letters, digits or - (e.g. POL-04).");
        return false;
    }
    if (unit.baseAreaId <= 0) {
        showFieldError(panel, GetDlgItem(panel, IDC_UNITS_AREA), "Please choose a base area.");
        return false;
    }
    if (unit.vehicleNo.size() < 2 || unit.vehicleNo.size() > 20 || !isCodeText(unit.vehicleNo)) {
        showFieldError(panel, GetDlgItem(panel, IDC_UNITS_VEHICLE),
                       "Vehicle number must be 2 to 20 characters: letters, digits or -.");
        return false;
    }
    return true;
}

// Shows the right message after a failed INSERT/UPDATE.
static void reportUnitSaveError(HWND panel) {
    if (appState.db.getLastErrorCode() == 1062) {  // duplicate unit code
        showFieldError(panel, GetDlgItem(panel, IDC_UNITS_CODE), "A unit with this code already exists.");
    } else {
        appState.db.reportError(panel, "Could not save the unit.");
    }
}

// Saves the form as a NEW unit.
static void saveUnit(HWND panel) {
    UnitRecord unit;
    if (!requireRole(appState, {"Admin"}) || !readUnitForm(panel, unit)) {
        return;
    }
    if (isOnJob(unit.status)) {
        showFieldError(panel, GetDlgItem(panel, IDC_UNITS_STATUS),
                       "A new unit must be Available or Out of Service. Use Requests to dispatch it.");
        return;
    }
    // Prepared statement: typed values are bound separately (prevents SQL injection).
    if (!appState.db.execute("INSERT INTO units (unit_code, unit_type, base_area_id, vehicle_no, status) "
                             "VALUES (?, ?, ?, ?, ?)",
                             {unit.unitCode, unit.unitType, std::to_string(unit.baseAreaId), unit.vehicleNo,
                              unit.status})) {
        reportUnitSaveError(panel);
        return;
    }
    logActivity(appState, "Create Unit", "Unit " + unit.unitCode + " (" + unit.unitType + ") created");
    showInfo(panel, "Unit saved.");
    clearUnitForm(panel);
    loadUnitsIntoList(panel);
}

// Updates the selected unit. The status cannot be changed by hand while
// the unit is on a job, and cannot be set to Dispatched / On Scene by hand.
static void updateUnit(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_UNITS_LIST);
    int unitId = getSelectedId(list);
    UnitRecord unit;
    if (unitId == 0) {
        showError(panel, "Please select a unit in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"}) || !readUnitForm(panel, unit)) {
        return;
    }
    std::string currentStatus;
    if (!appState.db.queryValue("SELECT status FROM units WHERE id = ?", {std::to_string(unitId)}, currentStatus)) {
        appState.db.reportError(panel, "Could not read the unit.");
        return;
    }
    if (unit.status != currentStatus && (isOnJob(currentStatus) || isOnJob(unit.status))) {
        showFieldError(panel, GetDlgItem(panel, IDC_UNITS_STATUS),
                       "Dispatched and On Scene are set by the Requests module.\n"
                       "Resolve the request first, or choose Available / Out of Service.");
        return;
    }
    // Prepared statement prevents SQL injection.
    if (!appState.db.execute("UPDATE units SET unit_code = ?, unit_type = ?, base_area_id = ?, vehicle_no = ?, "
                             "status = ? WHERE id = ?",
                             {unit.unitCode, unit.unitType, std::to_string(unit.baseAreaId), unit.vehicleNo,
                              unit.status, std::to_string(unitId)})) {
        reportUnitSaveError(panel);
        return;
    }
    logActivity(appState, "Update Unit", "Unit " + unit.unitCode + " updated (" + unit.status + ")");
    showInfo(panel, "Unit updated.");
    clearUnitForm(panel);
    loadUnitsIntoList(panel);
}

// Deletes the selected unit after a Yes/No question, unless it is on a job.
static void deleteUnit(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_UNITS_LIST);
    int unitId = getSelectedId(list);
    if (unitId == 0) {
        showError(panel, "Please select a unit in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string status;
    // Read the status from the database (the list could be out of date).
    if (!appState.db.queryValue("SELECT status FROM units WHERE id = ?", {std::to_string(unitId)}, status)) {
        appState.db.reportError(panel, "Could not read the unit.");
        return;
    }
    std::string code = getListCell(list, getSelectedRow(list), 0);
    if (isOnJob(status)) {
        showError(panel, "Unit " + code + " is " + status + " and cannot be deleted.\nResolve its request first.");
        return;
    }
    if (!askYesNo(panel, "Delete unit " + code + "?\nStaff in this unit will be set to 'None'.")) {
        return;
    }
    if (!appState.db.execute("DELETE FROM units WHERE id = ?", {std::to_string(unitId)})) {
        appState.db.reportError(panel, "Could not delete the unit.");
        return;
    }
    logActivity(appState, "Delete Unit", "Unit " + code + " deleted");
    showInfo(panel, "Unit deleted.");
    clearUnitForm(panel);
    loadUnitsIntoList(panel);
}

// Window procedure of the units panel.
static LRESULT CALLBACK unitsPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_UNITS_SAVE:   saveUnit(panel); break;
        case IDC_UNITS_UPDATE: updateUnit(panel); break;
        case IDC_UNITS_DELETE: deleteUnit(panel); break;
        case IDC_UNITS_CLEAR:  clearUnitForm(panel); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_UNITS_LIST && header->code == LVN_ITEMCHANGED &&
            (((NMLISTVIEW*)lParam)->uNewState & LVIS_SELECTED)) {
            fillUnitForm(panel);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_UNITS_LIST), LAYOUT_LIST_X, LAYOUT_TOP_Y,
                   LOWORD(lParam) - LAYOUT_LIST_X - LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the units panel. parent: the main window. Returns the panel handle.
HWND createUnitsPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPUnitsPanel", unitsPanelProc);
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeTitle(panel, "Response Units", x, LAYOUT_TITLE_Y, 400);
    makeLabel(panel, "Unit code", x, y, w, 20);
    makeEdit(panel, IDC_UNITS_CODE, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Unit type", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_UNITS_TYPE, x, y + 20, w), {"Ambulance", "Fire", "Police"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Base area", x, y, w, 20);
    makeCombo(panel, IDC_UNITS_AREA, x, y + 20, w);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Vehicle number", x, y, w, 20);
    makeEdit(panel, IDC_UNITS_VEHICLE, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Status", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_UNITS_STATUS, x, y + 20, w),
                  {"Available", "Dispatched", "On Scene", "Out of Service"});
    y += LAYOUT_FIELD_GAP + 10;
    makeButton(panel, IDC_UNITS_SAVE, "Save", x, y, 116, 32);
    makeButton(panel, IDC_UNITS_UPDATE, "Update", x + 124, y, 116, 32);
    makeButton(panel, IDC_UNITS_DELETE, "Delete", x, y + 40, 116, 32);
    makeButton(panel, IDC_UNITS_CLEAR, "Clear", x + 124, y + 40, 116, 32);

    HWND list = makeListView(panel, IDC_UNITS_LIST, LAYOUT_LIST_X, LAYOUT_TOP_Y, 600, 400);
    addListColumn(list, 0, "Unit Code", 100);
    addListColumn(list, 1, "Type", 100);
    addListColumn(list, 2, "Base Area", 180);
    addListColumn(list, 3, "Vehicle No", 110);
    addListColumn(list, 4, "Status", 120);

    bool isAdmin = currentRoleIs(appState, {"Admin"});
    enableControl(panel, IDC_UNITS_SAVE, isAdmin);
    enableControl(panel, IDC_UNITS_UPDATE, isAdmin);
    enableControl(panel, IDC_UNITS_DELETE, isAdmin);
    return panel;
}

// Called when the user opens Units: reloads the area drop-down and the list.
void showUnitsPanel() {
    HWND panel = appState.panels[MODULE_UNITS];
    if (!loadAreasIntoCombo(GetDlgItem(panel, IDC_UNITS_AREA))) {
        appState.db.reportError(panel, "Could not load the areas.");
        return;
    }
    loadUnitsIntoList(panel);
}
