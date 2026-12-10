// =====================================================================
// module_sensors.cpp
// Sensors module: add, view, update and delete noise sensors
// (code, area drop-down, status, install date).
// Deleting a sensor also deletes its readings (ON DELETE CASCADE).
// Only Admin can change sensors; Operator and Viewer can only look.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Sensors uses the 6000s)
#define IDC_SENSORS_CODE      6001
#define IDC_SENSORS_AREA      6002
#define IDC_SENSORS_STATUS    6003
#define IDC_SENSORS_INSTALLED 6004
#define IDC_SENSORS_SAVE      6005
#define IDC_SENSORS_UPDATE    6006
#define IDC_SENSORS_DELETE    6007
#define IDC_SENSORS_CLEAR     6008
#define IDC_SENSORS_LIST      6009

// Values typed in the sensor form
struct SensorRecord {
    std::string code;
    int areaId = 0;
    std::string status;
    std::string installedOn;
};

// Reloads the sensors list. panel: the sensors panel.
static void loadSensorsList(HWND panel) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT s.id, s.code, a.name, s.status, DATE_FORMAT(s.installed_on, '%Y-%m-%d') "
                           "FROM sensors s JOIN areas a ON a.id = s.area_id ORDER BY s.code", {}, rows)) {
        appState.db.reportError(panel, "Could not load the sensors.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_SENSORS_LIST);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4]}, std::atoi(row[0].c_str()));
    }
}

// Copies the selected row into the form.
static void fillSensorForm(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_SENSORS_LIST);
    int row = getSelectedRow(list);
    if (row < 0) {
        return;
    }
    setFieldText(panel, IDC_SENSORS_CODE, getListCell(list, row, 0));
    selectComboByText(GetDlgItem(panel, IDC_SENSORS_AREA), getListCell(list, row, 1));
    selectComboByText(GetDlgItem(panel, IDC_SENSORS_STATUS), getListCell(list, row, 2));
    setDateText(panel, IDC_SENSORS_INSTALLED, getListCell(list, row, 3));
}

// Empties the form and removes the list selection.
static void clearSensorForm(HWND panel) {
    setFieldText(panel, IDC_SENSORS_CODE, "");
    SendMessageW(GetDlgItem(panel, IDC_SENSORS_AREA), CB_SETCURSEL, (WPARAM)-1, 0);
    SendMessageW(GetDlgItem(panel, IDC_SENSORS_STATUS), CB_SETCURSEL, 0, 0);
    setDateText(panel, IDC_SENSORS_INSTALLED, "");  // "" = today
    ListView_SetItemState(GetDlgItem(panel, IDC_SENSORS_LIST), -1, 0, LVIS_SELECTED);
}

// Reads and validates the form. sensor: receives the values.
// Returns false (after a message) when a field is wrong.
static bool readSensorForm(HWND panel, SensorRecord& sensor) {
    sensor.code = getFieldText(panel, IDC_SENSORS_CODE);
    sensor.areaId = getComboData(GetDlgItem(panel, IDC_SENSORS_AREA));
    sensor.status = getComboText(GetDlgItem(panel, IDC_SENSORS_STATUS));
    sensor.installedOn = getDateText(panel, IDC_SENSORS_INSTALLED);
    if (sensor.code.size() < 3 || sensor.code.size() > 20 || !isCodeText(sensor.code)) {
        showFieldError(panel, GetDlgItem(panel, IDC_SENSORS_CODE),
                       "Sensor code must be 3 to 20 characters: letters, digits or - (e.g. SN-011).");
        return false;
    }
    if (sensor.areaId <= 0) {
        showFieldError(panel, GetDlgItem(panel, IDC_SENSORS_AREA), "Please choose an area.");
        return false;
    }
    return true;
}

// Shows the right message after a failed INSERT/UPDATE.
static void reportSensorSaveError(HWND panel) {
    if (appState.db.getLastErrorCode() == 1062) {  // duplicate sensor code
        showFieldError(panel, GetDlgItem(panel, IDC_SENSORS_CODE), "A sensor with this code already exists.");
    } else {
        appState.db.reportError(panel, "Could not save the sensor.");
    }
}

// Saves the form as a NEW sensor.
static void saveSensor(HWND panel) {
    SensorRecord sensor;
    if (!requireRole(appState, {"Admin"}) || !readSensorForm(panel, sensor)) {
        return;
    }
    // Prepared statement: typed values are bound separately (prevents SQL injection).
    if (!appState.db.execute("INSERT INTO sensors (code, area_id, status, installed_on) VALUES (?, ?, ?, ?)",
                             {sensor.code, std::to_string(sensor.areaId), sensor.status, sensor.installedOn})) {
        reportSensorSaveError(panel);
        return;
    }
    logActivity(appState, "Create Sensor", "Sensor " + sensor.code + " created");
    showInfo(panel, "Sensor saved.");
    clearSensorForm(panel);
    loadSensorsList(panel);
}

// Updates the selected sensor with the form values.
static void updateSensor(HWND panel) {
    int sensorId = getSelectedId(GetDlgItem(panel, IDC_SENSORS_LIST));
    SensorRecord sensor;
    if (sensorId == 0) {
        showError(panel, "Please select a sensor in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"}) || !readSensorForm(panel, sensor)) {
        return;
    }
    // Prepared statement prevents SQL injection.
    if (!appState.db.execute("UPDATE sensors SET code = ?, area_id = ?, status = ?, installed_on = ? WHERE id = ?",
                             {sensor.code, std::to_string(sensor.areaId), sensor.status, sensor.installedOn,
                              std::to_string(sensorId)})) {
        reportSensorSaveError(panel);
        return;
    }
    logActivity(appState, "Update Sensor", "Sensor " + sensor.code + " updated (" + sensor.status + ")");
    showInfo(panel, "Sensor updated.");
    clearSensorForm(panel);
    loadSensorsList(panel);
}

// Deletes the selected sensor (and its readings) after a Yes/No question.
static void deleteSensor(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_SENSORS_LIST);
    int sensorId = getSelectedId(list);
    if (sensorId == 0) {
        showError(panel, "Please select a sensor in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string code = getListCell(list, getSelectedRow(list), 0);
    if (!askYesNo(panel, "Delete sensor " + code + "?\nAll of its noise readings will be deleted too.")) {
        return;
    }
    if (!appState.db.execute("DELETE FROM sensors WHERE id = ?", {std::to_string(sensorId)})) {
        appState.db.reportError(panel, "Could not delete the sensor.");
        return;
    }
    logActivity(appState, "Delete Sensor", "Sensor " + code + " deleted");
    showInfo(panel, "Sensor deleted.");
    clearSensorForm(panel);
    loadSensorsList(panel);
}

// Window procedure of the sensors panel.
static LRESULT CALLBACK sensorsPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_SENSORS_SAVE:   saveSensor(panel); break;
        case IDC_SENSORS_UPDATE: updateSensor(panel); break;
        case IDC_SENSORS_DELETE: deleteSensor(panel); break;
        case IDC_SENSORS_CLEAR:  clearSensorForm(panel); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_SENSORS_LIST && header->code == LVN_ITEMCHANGED &&
            (((NMLISTVIEW*)lParam)->uNewState & LVIS_SELECTED)) {
            fillSensorForm(panel);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_SENSORS_LIST), LAYOUT_LIST_X, LAYOUT_TOP_Y,
                   LOWORD(lParam) - LAYOUT_LIST_X - LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the sensors panel. parent: the main window. Returns the panel handle.
HWND createSensorsPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPSensorsPanel", sensorsPanelProc);
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeTitle(panel, "Sensors", x, LAYOUT_TITLE_Y, 400);
    makeLabel(panel, "Sensor code", x, y, w, 20);
    makeEdit(panel, IDC_SENSORS_CODE, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Area", x, y, w, 20);
    makeCombo(panel, IDC_SENSORS_AREA, x, y + 20, w);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Status", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_SENSORS_STATUS, x, y + 20, w), {"Online", "Offline", "Maintenance"});
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Installed on", x, y, w, 20);
    makeDatePicker(panel, IDC_SENSORS_INSTALLED, x, y + 20, w);
    y += LAYOUT_FIELD_GAP + 10;
    makeButton(panel, IDC_SENSORS_SAVE, "Save", x, y, 116, 32);
    makeButton(panel, IDC_SENSORS_UPDATE, "Update", x + 124, y, 116, 32);
    makeButton(panel, IDC_SENSORS_DELETE, "Delete", x, y + 40, 116, 32);
    makeButton(panel, IDC_SENSORS_CLEAR, "Clear", x + 124, y + 40, 116, 32);

    HWND list = makeListView(panel, IDC_SENSORS_LIST, LAYOUT_LIST_X, LAYOUT_TOP_Y, 600, 400);
    addListColumn(list, 0, "Code", 100);
    addListColumn(list, 1, "Area", 200);
    addListColumn(list, 2, "Status", 120);
    addListColumn(list, 3, "Installed On", 120);

    bool isAdmin = currentRoleIs(appState, {"Admin"});
    enableControl(panel, IDC_SENSORS_SAVE, isAdmin);
    enableControl(panel, IDC_SENSORS_UPDATE, isAdmin);
    enableControl(panel, IDC_SENSORS_DELETE, isAdmin);
    return panel;
}

// Called when the user opens Sensors: reloads the area drop-down and the list.
void showSensorsPanel() {
    HWND panel = appState.panels[MODULE_SENSORS];
    if (!loadAreasIntoCombo(GetDlgItem(panel, IDC_SENSORS_AREA))) {
        appState.db.reportError(panel, "Could not load the areas.");
        return;
    }
    loadSensorsList(panel);
}
