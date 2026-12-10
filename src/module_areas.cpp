// =====================================================================
// module_areas.cpp
// Areas module: add, view, update and delete city areas.
// Rules: limits must be 30-120 dB, night limit <= day limit, and an area
// cannot be deleted while sensors, units or requests use it.
// Only Admin can change areas; Operator and Viewer can only look.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Areas uses the 5000s)
#define IDC_AREAS_NAME        5001
#define IDC_AREAS_TYPE        5002
#define IDC_AREAS_DAY_LIMIT   5003
#define IDC_AREAS_NIGHT_LIMIT 5004
#define IDC_AREAS_DESCRIPTION 5005
#define IDC_AREAS_SAVE        5006
#define IDC_AREAS_UPDATE      5007
#define IDC_AREAS_DELETE      5008
#define IDC_AREAS_CLEAR       5009
#define IDC_AREAS_LIST        5010

// Values typed in the area form
struct AreaRecord {
    std::string name;
    std::string areaType;
    int dayLimit = 0;
    int nightLimit = 0;
    std::string description;
};

// Fills any combo box with all areas (text = name, data = area id).
// Used by Requests, Sensors and Units too. Returns false on a database error.
bool loadAreasIntoCombo(HWND combo) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT id, name FROM areas ORDER BY name", {}, rows)) {
        return false;
    }
    int oldId = getComboData(combo);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    for (const DbRow& row : rows) {
        addComboItem(combo, row[1], std::atoi(row[0].c_str()));
    }
    selectComboByData(combo, oldId);  // keep the previous choice if it still exists
    return true;
}

// Reloads the areas list. panel: the areas panel.
static void loadAreasList(HWND panel) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT id, name, area_type, day_limit_db, night_limit_db, IFNULL(description, '') "
                           "FROM areas ORDER BY name", {}, rows)) {
        appState.db.reportError(panel, "Could not load the areas.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_AREAS_LIST);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4], row[5]}, std::atoi(row[0].c_str()));
    }
}

// Copies the selected row into the form (called when the user clicks a row).
static void fillAreaForm(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_AREAS_LIST);
    int row = getSelectedRow(list);
    if (row < 0) {
        return;
    }
    setFieldText(panel, IDC_AREAS_NAME, getListCell(list, row, 0));
    selectComboByText(GetDlgItem(panel, IDC_AREAS_TYPE), getListCell(list, row, 1));
    setFieldText(panel, IDC_AREAS_DAY_LIMIT, getListCell(list, row, 2));
    setFieldText(panel, IDC_AREAS_NIGHT_LIMIT, getListCell(list, row, 3));
    setFieldText(panel, IDC_AREAS_DESCRIPTION, getListCell(list, row, 4));
}

// Empties the form and removes the list selection.
static void clearAreaForm(HWND panel) {
    setFieldText(panel, IDC_AREAS_NAME, "");
    SendMessageW(GetDlgItem(panel, IDC_AREAS_TYPE), CB_SETCURSEL, 0, 0);
    setFieldText(panel, IDC_AREAS_DAY_LIMIT, "");
    setFieldText(panel, IDC_AREAS_NIGHT_LIMIT, "");
    setFieldText(panel, IDC_AREAS_DESCRIPTION, "");
    ListView_SetItemState(GetDlgItem(panel, IDC_AREAS_LIST), -1, 0, LVIS_SELECTED);  // -1 = all rows
}

// Reads and validates the form. area: receives the values.
// Returns false (after a message) when a field is wrong.
static bool readAreaForm(HWND panel, AreaRecord& area) {
    area.name = getFieldText(panel, IDC_AREAS_NAME);
    area.areaType = getComboText(GetDlgItem(panel, IDC_AREAS_TYPE));
    area.description = getFieldText(panel, IDC_AREAS_DESCRIPTION);
    if (area.name.size() < 2 || area.name.size() > 80) {
        showFieldError(panel, GetDlgItem(panel, IDC_AREAS_NAME), "Area name must be 2 to 80 characters.");
        return false;
    }
    if (!parseWholeNumber(getFieldText(panel, IDC_AREAS_DAY_LIMIT), area.dayLimit) ||
        area.dayLimit < 30 || area.dayLimit > 120) {
        showFieldError(panel, GetDlgItem(panel, IDC_AREAS_DAY_LIMIT), "Day limit must be a whole number from 30 to 120.");
        return false;
    }
    if (!parseWholeNumber(getFieldText(panel, IDC_AREAS_NIGHT_LIMIT), area.nightLimit) ||
        area.nightLimit < 30 || area.nightLimit > 120) {
        showFieldError(panel, GetDlgItem(panel, IDC_AREAS_NIGHT_LIMIT), "Night limit must be a whole number from 30 to 120.");
        return false;
    }
    if (area.nightLimit > area.dayLimit) {
        showFieldError(panel, GetDlgItem(panel, IDC_AREAS_NIGHT_LIMIT), "Night limit cannot be higher than the day limit.");
        return false;
    }
    if (area.description.size() > 255) {
        showFieldError(panel, GetDlgItem(panel, IDC_AREAS_DESCRIPTION), "Description can be at most 255 characters.");
        return false;
    }
    return true;
}

// Shows the right message after a failed INSERT/UPDATE (duplicate name or other error).
static void reportAreaSaveError(HWND panel) {
    if (appState.db.getLastErrorCode() == 1062) {  // 1062 = duplicate value in a UNIQUE column
        showFieldError(panel, GetDlgItem(panel, IDC_AREAS_NAME), "An area with this name already exists.");
    } else {
        appState.db.reportError(panel, "Could not save the area.");
    }
}

// Saves the form as a NEW area (Save button).
static void saveArea(HWND panel) {
    AreaRecord area;
    if (!requireRole(appState, {"Admin"}) || !readAreaForm(panel, area)) {
        return;
    }
    // Prepared statement: typed values are bound separately (prevents SQL injection).
    if (!appState.db.execute("INSERT INTO areas (name, area_type, day_limit_db, night_limit_db, description) "
                             "VALUES (?, ?, ?, ?, ?)",
                             {area.name, area.areaType, std::to_string(area.dayLimit),
                              std::to_string(area.nightLimit), area.description})) {
        reportAreaSaveError(panel);
        return;
    }
    logActivity(appState, "Create Area", "Area '" + area.name + "' created");
    showInfo(panel, "Area saved.");
    clearAreaForm(panel);
    loadAreasList(panel);
}

// Updates the selected area with the form values (Update button).
static void updateArea(HWND panel) {
    int areaId = getSelectedId(GetDlgItem(panel, IDC_AREAS_LIST));
    AreaRecord area;
    if (areaId == 0) {
        showError(panel, "Please select an area in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"}) || !readAreaForm(panel, area)) {
        return;
    }
    // Prepared statement prevents SQL injection.
    if (!appState.db.execute("UPDATE areas SET name = ?, area_type = ?, day_limit_db = ?, night_limit_db = ?, "
                             "description = ? WHERE id = ?",
                             {area.name, area.areaType, std::to_string(area.dayLimit),
                              std::to_string(area.nightLimit), area.description, std::to_string(areaId)})) {
        reportAreaSaveError(panel);
        return;
    }
    logActivity(appState, "Update Area", "Area '" + area.name + "' updated");
    showInfo(panel, "Area updated.");
    clearAreaForm(panel);
    loadAreasList(panel);
}

// Deletes the selected area after a Yes/No question, unless something still uses it.
static void deleteArea(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_AREAS_LIST);
    int areaId = getSelectedId(list);
    if (areaId == 0) {
        showError(panel, "Please select an area in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string id = std::to_string(areaId);
    std::vector<DbRow> rows;
    // Count what still points to this area (prepared statement prevents SQL injection).
    if (!appState.db.query("SELECT (SELECT COUNT(*) FROM sensors WHERE area_id = ?), "
                           "(SELECT COUNT(*) FROM units WHERE base_area_id = ?), "
                           "(SELECT COUNT(*) FROM requests WHERE area_id = ?)", {id, id, id}, rows) || rows.empty()) {
        appState.db.reportError(panel, "Could not check whether the area is in use.");
        return;
    }
    if (rows[0][0] != "0" || rows[0][1] != "0" || rows[0][2] != "0") {
        showError(panel, "This area cannot be deleted because it is in use:\n" + rows[0][0] + " sensor(s), " +
                         rows[0][1] + " unit(s), " + rows[0][2] + " request(s).");
        return;
    }
    std::string name = getListCell(list, getSelectedRow(list), 0);
    if (!askYesNo(panel, "Delete area '" + name + "'?")) {
        return;
    }
    if (!appState.db.execute("DELETE FROM areas WHERE id = ?", {id})) {
        appState.db.reportError(panel, "Could not delete the area.");
        return;
    }
    logActivity(appState, "Delete Area", "Area '" + name + "' deleted");
    showInfo(panel, "Area deleted.");
    clearAreaForm(panel);
    loadAreasList(panel);
}

// Window procedure of the areas panel.
static LRESULT CALLBACK areasPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_AREAS_SAVE:   saveArea(panel); break;
        case IDC_AREAS_UPDATE: updateArea(panel); break;
        case IDC_AREAS_DELETE: deleteArea(panel); break;
        case IDC_AREAS_CLEAR:  clearAreaForm(panel); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_AREAS_LIST && header->code == LVN_ITEMCHANGED &&
            (((NMLISTVIEW*)lParam)->uNewState & LVIS_SELECTED)) {
            fillAreaForm(panel);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_AREAS_LIST), LAYOUT_LIST_X, LAYOUT_TOP_Y,
                   LOWORD(lParam) - LAYOUT_LIST_X - LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the areas panel. parent: the main window. Returns the panel handle.
HWND createAreasPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPAreasPanel", areasPanelProc);
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeTitle(panel, "Areas", x, LAYOUT_TITLE_Y, 400);
    makeLabel(panel, "Area name", x, y, w, 20);
    makeEdit(panel, IDC_AREAS_NAME, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Area type", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_AREAS_TYPE, x, y + 20, w),
                  {"Residential", "Commercial", "Industrial", "Silence Zone"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Day limit (dB, 30-120)", x, y, w, 20);
    makeEdit(panel, IDC_AREAS_DAY_LIMIT, x, y + 20, w, 26, ES_NUMBER);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Night limit (dB, 30-120)", x, y, w, 20);
    makeEdit(panel, IDC_AREAS_NIGHT_LIMIT, x, y + 20, w, 26, ES_NUMBER);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Description", x, y, w, 20);
    makeEdit(panel, IDC_AREAS_DESCRIPTION, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP + 10;
    makeButton(panel, IDC_AREAS_SAVE, "Save", x, y, 116, 32);
    makeButton(panel, IDC_AREAS_UPDATE, "Update", x + 124, y, 116, 32);
    makeButton(panel, IDC_AREAS_DELETE, "Delete", x, y + 40, 116, 32);
    makeButton(panel, IDC_AREAS_CLEAR, "Clear", x + 124, y + 40, 116, 32);

    HWND list = makeListView(panel, IDC_AREAS_LIST, LAYOUT_LIST_X, LAYOUT_TOP_Y, 600, 400);
    addListColumn(list, 0, "Name", 170);
    addListColumn(list, 1, "Type", 110);
    addListColumn(list, 2, "Day dB", 70);
    addListColumn(list, 3, "Night dB", 70);
    addListColumn(list, 4, "Description", 260);

    // Only Admin may change areas.
    bool isAdmin = currentRoleIs(appState, {"Admin"});
    enableControl(panel, IDC_AREAS_SAVE, isAdmin);
    enableControl(panel, IDC_AREAS_UPDATE, isAdmin);
    enableControl(panel, IDC_AREAS_DELETE, isAdmin);
    return panel;
}

// Called when the user opens Areas.
void showAreasPanel() {
    loadAreasList(appState.panels[MODULE_AREAS]);
}
