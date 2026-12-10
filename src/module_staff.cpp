// =====================================================================
// module_staff.cpp
// Staff module: add, view, update and delete staff members
// (full name, phone, role, assigned unit or "None", On Duty checkbox).
// The list shows the unit CODE (e.g. AMB-01), not the unit id.
// Only Admin can change staff; Operator and Viewer can only look.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Staff uses the 4000s)
#define IDC_STAFF_NAME    4001
#define IDC_STAFF_PHONE   4002
#define IDC_STAFF_ROLE    4003
#define IDC_STAFF_UNIT    4004
#define IDC_STAFF_ON_DUTY 4005
#define IDC_STAFF_SAVE    4006
#define IDC_STAFF_UPDATE  4007
#define IDC_STAFF_DELETE  4008
#define IDC_STAFF_CLEAR   4009
#define IDC_STAFF_LIST    4010

// Values typed in the staff form
struct StaffRecord {
    std::string fullName;
    std::string phone;
    std::string staffRole;
    int unitId = 0;        // 0 = "None"
    bool isOnDuty = false;
};

// Fills the unit drop-down with "None" (data 0) and every unit (data = unit id).
// Returns false on a database error.
static bool loadUnitsIntoCombo(HWND combo) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT id, unit_code, unit_type FROM units ORDER BY unit_code", {}, rows)) {
        return false;
    }
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    addComboItem(combo, "None", 0);
    for (const DbRow& row : rows) {
        addComboItem(combo, row[1] + " (" + row[2] + ")", std::atoi(row[0].c_str()));
    }
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
    return true;
}

// Reloads the staff list. Each row hides the staff id; the Unit column
// shows the unit code, which fillStaffForm() uses to pick the drop-down item.
static void loadStaffList(HWND panel) {
    std::vector<DbRow> rows;
    // LEFT JOIN keeps staff without a unit; IFNULL shows "None" for them.
    if (!appState.db.query("SELECT s.id, s.full_name, s.phone, s.staff_role, IFNULL(u.unit_code, 'None'), "
                           "IF(s.is_on_duty = 1, 'Yes', 'No') FROM staff s "
                           "LEFT JOIN units u ON u.id = s.unit_id ORDER BY s.full_name", {}, rows)) {
        appState.db.reportError(panel, "Could not load the staff.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_STAFF_LIST);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4], row[5]}, std::atoi(row[0].c_str()));
    }
}

// Selects the unit drop-down item whose text starts with the unit code (e.g. "AMB-01 (Ambulance)").
static void selectUnitByCode(HWND combo, const std::string& unitCode) {
    int count = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        SendMessageW(combo, CB_SETCURSEL, i, 0);
        std::string text = getComboText(combo);
        if (text == unitCode || text.rfind(unitCode + " (", 0) == 0) {  // rfind(...,0)==0 means "starts with"
            return;
        }
    }
    SendMessageW(combo, CB_SETCURSEL, 0, 0);  // not found: "None"
}

// Copies the selected row into the form.
static void fillStaffForm(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_STAFF_LIST);
    int row = getSelectedRow(list);
    if (row < 0) {
        return;
    }
    setFieldText(panel, IDC_STAFF_NAME, getListCell(list, row, 0));
    setFieldText(panel, IDC_STAFF_PHONE, getListCell(list, row, 1));
    selectComboByText(GetDlgItem(panel, IDC_STAFF_ROLE), getListCell(list, row, 2));
    selectUnitByCode(GetDlgItem(panel, IDC_STAFF_UNIT), getListCell(list, row, 3));
    setChecked(panel, IDC_STAFF_ON_DUTY, getListCell(list, row, 4) == "Yes");
}

// Empties the form and removes the list selection.
static void clearStaffForm(HWND panel) {
    setFieldText(panel, IDC_STAFF_NAME, "");
    setFieldText(panel, IDC_STAFF_PHONE, "");
    SendMessageW(GetDlgItem(panel, IDC_STAFF_ROLE), CB_SETCURSEL, 0, 0);
    SendMessageW(GetDlgItem(panel, IDC_STAFF_UNIT), CB_SETCURSEL, 0, 0);
    setChecked(panel, IDC_STAFF_ON_DUTY, false);
    ListView_SetItemState(GetDlgItem(panel, IDC_STAFF_LIST), -1, 0, LVIS_SELECTED);
}

// Reads and validates the form. staff: receives the values.
// Returns false (after a message) when a field is wrong.
static bool readStaffForm(HWND panel, StaffRecord& staff) {
    staff.fullName = getFieldText(panel, IDC_STAFF_NAME);
    staff.phone = getFieldText(panel, IDC_STAFF_PHONE);
    staff.staffRole = getComboText(GetDlgItem(panel, IDC_STAFF_ROLE));
    staff.unitId = getComboData(GetDlgItem(panel, IDC_STAFF_UNIT));
    staff.isOnDuty = isChecked(panel, IDC_STAFF_ON_DUTY);
    if (staff.fullName.size() < 2 || staff.fullName.size() > 100) {
        showFieldError(panel, GetDlgItem(panel, IDC_STAFF_NAME), "Full name must be 2 to 100 characters.");
        return false;
    }
    if (!isDigitsOnly(staff.phone) || staff.phone.size() < 7 || staff.phone.size() > 15) {
        showFieldError(panel, GetDlgItem(panel, IDC_STAFF_PHONE), "Phone must be 7 to 15 digits only.");
        return false;
    }
    if (staff.unitId < 0) {
        staff.unitId = 0;
    }
    return true;
}

// Builds the parameter list shared by INSERT and UPDATE.
// The unit id "" becomes NULL in SQL through NULLIF(?, '').
static std::vector<std::string> staffParams(const StaffRecord& staff) {
    std::string unit = staff.unitId > 0 ? std::to_string(staff.unitId) : "";
    return {staff.fullName, staff.phone, staff.staffRole, unit, staff.isOnDuty ? "1" : "0"};
}

// Saves the form as a NEW staff member.
static void saveStaffMember(HWND panel) {
    StaffRecord staff;
    if (!requireRole(appState, {"Admin"}) || !readStaffForm(panel, staff)) {
        return;
    }
    // Prepared statement: typed values are bound separately (prevents SQL injection).
    if (!appState.db.execute("INSERT INTO staff (full_name, phone, staff_role, unit_id, is_on_duty) "
                             "VALUES (?, ?, ?, NULLIF(?, ''), ?)", staffParams(staff))) {
        appState.db.reportError(panel, "Could not save the staff member.");
        return;
    }
    logActivity(appState, "Create Staff", staff.fullName + " (" + staff.staffRole + ") added");
    showInfo(panel, "Staff member saved.");
    clearStaffForm(panel);
    loadStaffList(panel);
}

// Updates the selected staff member with the form values.
static void updateStaffMember(HWND panel) {
    int staffId = getSelectedId(GetDlgItem(panel, IDC_STAFF_LIST));
    StaffRecord staff;
    if (staffId == 0) {
        showError(panel, "Please select a staff member in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"}) || !readStaffForm(panel, staff)) {
        return;
    }
    std::vector<std::string> params = staffParams(staff);
    params.push_back(std::to_string(staffId));
    // Prepared statement prevents SQL injection.
    if (!appState.db.execute("UPDATE staff SET full_name = ?, phone = ?, staff_role = ?, unit_id = NULLIF(?, ''), "
                             "is_on_duty = ? WHERE id = ?", params)) {
        appState.db.reportError(panel, "Could not update the staff member.");
        return;
    }
    logActivity(appState, "Update Staff", staff.fullName + " updated");
    showInfo(panel, "Staff member updated.");
    clearStaffForm(panel);
    loadStaffList(panel);
}

// Deletes the selected staff member after a Yes/No question.
static void deleteStaffMember(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_STAFF_LIST);
    int staffId = getSelectedId(list);
    if (staffId == 0) {
        showError(panel, "Please select a staff member in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string name = getListCell(list, getSelectedRow(list), 0);
    if (!askYesNo(panel, "Delete staff member " + name + "?")) {
        return;
    }
    if (!appState.db.execute("DELETE FROM staff WHERE id = ?", {std::to_string(staffId)})) {
        appState.db.reportError(panel, "Could not delete the staff member.");
        return;
    }
    logActivity(appState, "Delete Staff", name + " deleted");
    showInfo(panel, "Staff member deleted.");
    clearStaffForm(panel);
    loadStaffList(panel);
}

// Window procedure of the staff panel.
static LRESULT CALLBACK staffPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_STAFF_SAVE:   saveStaffMember(panel); break;
        case IDC_STAFF_UPDATE: updateStaffMember(panel); break;
        case IDC_STAFF_DELETE: deleteStaffMember(panel); break;
        case IDC_STAFF_CLEAR:  clearStaffForm(panel); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_STAFF_LIST && header->code == LVN_ITEMCHANGED &&
            (((NMLISTVIEW*)lParam)->uNewState & LVIS_SELECTED)) {
            fillStaffForm(panel);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_STAFF_LIST), LAYOUT_LIST_X, LAYOUT_TOP_Y,
                   LOWORD(lParam) - LAYOUT_LIST_X - LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the staff panel. parent: the main window. Returns the panel handle.
HWND createStaffPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPStaffPanel", staffPanelProc);
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeTitle(panel, "Staff", x, LAYOUT_TITLE_Y, 400);
    makeLabel(panel, "Full name", x, y, w, 20);
    makeEdit(panel, IDC_STAFF_NAME, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Phone (digits only)", x, y, w, 20);
    makeEdit(panel, IDC_STAFF_PHONE, x, y + 20, w, 26, ES_NUMBER);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Role", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_STAFF_ROLE, x, y + 20, w),
                  {"Driver", "Paramedic", "Firefighter", "Police Officer", "Dispatcher"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Assigned unit", x, y, w, 20);
    makeCombo(panel, IDC_STAFF_UNIT, x, y + 20, w);
    y += LAYOUT_FIELD_GAP;
    makeCheckbox(panel, IDC_STAFF_ON_DUTY, "On duty", x, y + 4, w);
    y += 44;
    makeButton(panel, IDC_STAFF_SAVE, "Save", x, y, 116, 32);
    makeButton(panel, IDC_STAFF_UPDATE, "Update", x + 124, y, 116, 32);
    makeButton(panel, IDC_STAFF_DELETE, "Delete", x, y + 40, 116, 32);
    makeButton(panel, IDC_STAFF_CLEAR, "Clear", x + 124, y + 40, 116, 32);

    HWND list = makeListView(panel, IDC_STAFF_LIST, LAYOUT_LIST_X, LAYOUT_TOP_Y, 600, 400);
    addListColumn(list, 0, "Full Name", 170);
    addListColumn(list, 1, "Phone", 110);
    addListColumn(list, 2, "Role", 120);
    addListColumn(list, 3, "Unit", 90);
    addListColumn(list, 4, "On Duty", 70);

    bool isAdmin = currentRoleIs(appState, {"Admin"});
    enableControl(panel, IDC_STAFF_SAVE, isAdmin);
    enableControl(panel, IDC_STAFF_UPDATE, isAdmin);
    enableControl(panel, IDC_STAFF_DELETE, isAdmin);
    return panel;
}

// Called when the user opens Staff: reloads the unit drop-down and the list.
void showStaffPanel() {
    HWND panel = appState.panels[MODULE_STAFF];
    if (!loadUnitsIntoCombo(GetDlgItem(panel, IDC_STAFF_UNIT))) {
        appState.db.reportError(panel, "Could not load the units.");
        return;
    }
    loadStaffList(panel);
}
