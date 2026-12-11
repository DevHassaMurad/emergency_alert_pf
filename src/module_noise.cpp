// =====================================================================
// module_noise.cpp
// Noise Monitor module (window part):
//   - manual reading: choose a sensor, type a dB value (20-140), Save
//   - Start / Stop Simulation: a WM_TIMER that fires every 3 seconds
//   - list of the latest 50 readings; violation rows are light red
//     (drawn with NM_CUSTOMDRAW)
// The rules (limits, automatic requests) are in noise_logic.cpp.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Noise Monitor uses the 7000s)
#define IDC_NOISE_SENSOR     7001
#define IDC_NOISE_LEVEL      7002
#define IDC_NOISE_SAVE       7003
#define IDC_NOISE_SIMULATE   7004
#define IDC_NOISE_LIST       7005
#define IDC_NOISE_SIM_STATUS 7006
#define IDC_NOISE_PERIOD     7007
#define IDC_NOISE_REFRESH    7008

#define SIMULATION_TIMER_ID 1

// Loads every sensor into the sensor drop-down as "SN-001 - Area name".
static bool loadSensorsIntoCombo(HWND combo) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT s.id, s.code, a.name, s.status FROM sensors s "
                           "JOIN areas a ON a.id = s.area_id ORDER BY s.code", {}, rows)) {
        return false;
    }
    int oldId = getComboData(combo);
    SendMessageW(combo, CB_RESETCONTENT, 0, 0);
    for (const DbRow& row : rows) {
        addComboItem(combo, row[1] + " - " + row[2] + " (" + row[3] + ")", std::atoi(row[0].c_str()));
    }
    selectComboByData(combo, oldId);
    return true;
}

// Reloads the latest 50 readings. panel: the noise panel.
static void loadReadingsList(HWND panel) {
    std::vector<DbRow> rows;
    bool ok = appState.db.query(
        "SELECT r.is_violation, DATE_FORMAT(r.recorded_at, '%Y-%m-%d %H:%i:%s'), s.code, a.name, "
        "a.area_type, r.level_db FROM noise_readings r JOIN sensors s ON s.id = r.sensor_id "
        "JOIN areas a ON a.id = s.area_id ORDER BY r.id DESC LIMIT 50", {}, rows);
    if (!ok) {
        appState.db.reportError(panel, "Could not load the noise readings.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_NOISE_LIST);
    // WM_SETREDRAW FALSE stops painting while we refill the list (no flicker).
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        bool violation = row[0] == "1";
        // The hidden row data is 1 for a violation; NM_CUSTOMDRAW uses it to colour the row.
        addListRow(list, {row[1], row[2], row[3], row[4], row[5], violation ? "YES" : "no"}, violation ? 1 : 0);
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    std::string period = isNightTime() ? "Night limits apply now (22:00 - 06:00)."
                                       : "Day limits apply now (06:00 - 22:00).";
    setFieldText(panel, IDC_NOISE_PERIOD, period);
}

// Handles "Save Reading": validates and saves a manual reading.
static void saveManualReading(HWND panel) {
    if (!requireRole(appState, {"Admin", "Operator"})) {
        return;
    }
    int sensorId = getComboData(GetDlgItem(panel, IDC_NOISE_SENSOR));
    if (sensorId <= 0) {
        showFieldError(panel, GetDlgItem(panel, IDC_NOISE_SENSOR), "Please choose a sensor.");
        return;
    }
    double level = 0.0;
    if (!parseDecimal(getFieldText(panel, IDC_NOISE_LEVEL), level) || level < 20.0 || level > 140.0) {
        showFieldError(panel, GetDlgItem(panel, IDC_NOISE_LEVEL), "Noise level must be a number from 20 to 140 dB.");
        return;
    }
    std::string autoRequestNo;
    if (!saveNoiseReading(sensorId, level, autoRequestNo)) {
        appState.db.reportError(panel, "Could not save the noise reading.");
        return;
    }
    std::string sensorText = getComboText(GetDlgItem(panel, IDC_NOISE_SENSOR));
    logActivity(appState, "Create Reading", formatDecimal(level, 1) + " dB from " + sensorText);
    if (autoRequestNo.empty()) {
        showInfo(panel, "Reading saved.");
    } else {
        showToast(TOAST_WARNING, "Noise Violation request " + autoRequestNo,
                  "Reading saved. 3 violations in a row, so a request was created automatically.");
    }
    setFieldText(panel, IDC_NOISE_LEVEL, "");
    loadReadingsList(panel);
}

// Starts or stops the 3-second simulation timer.
static void toggleSimulation(HWND panel) {
    if (!requireRole(appState, {"Admin", "Operator"})) {
        return;
    }
    if (appState.simulationRunning) {
        KillTimer(panel, SIMULATION_TIMER_ID);
        appState.simulationRunning = false;
        setFieldText(panel, IDC_NOISE_SIMULATE, "Start Simulation");
        setFieldText(panel, IDC_NOISE_SIM_STATUS, "Simulation is stopped.");
        logActivity(appState, "Simulation", "Noise simulation stopped");
        showToast(TOAST_INFO, "Simulation stopped", "No new readings will be made.");
    } else {
        // From now on Windows sends WM_TIMER to this panel every 3000 ms.
        SetTimer(panel, SIMULATION_TIMER_ID, 3000, nullptr);
        appState.simulationRunning = true;
        setFieldText(panel, IDC_NOISE_SIMULATE, "Stop Simulation");
        setFieldText(panel, IDC_NOISE_SIM_STATUS, "Simulation is running: new readings every 3 seconds.");
        logActivity(appState, "Simulation", "Noise simulation started");
        showToast(TOAST_INFO, "Simulation started", "Every Online sensor sends a reading every 3 seconds.");
    }
}

// Called by WM_TIMER every 3 seconds while the simulation runs.
static void onSimulationTimer(HWND panel) {
    if (!requireRole(appState, {"Admin", "Operator"})) {
        KillTimer(panel, SIMULATION_TIMER_ID);
        appState.simulationRunning = false;
        return;
    }
    std::string autoRequests;
    if (!runSimulationTick(autoRequests)) {
        // Stop first, so the timer does not show the same error again and again.
        toggleSimulation(panel);
        appState.db.reportError(panel, "The simulation was stopped because of a database problem.");
        return;
    }
    if (!autoRequests.empty()) {
        setFieldText(panel, IDC_NOISE_SIM_STATUS, "Running. Auto-created request(s): " + autoRequests);
        showToast(TOAST_WARNING, "Noise Violation request created",
                  "3 violations in a row. New request(s): " + autoRequests);
    }
    loadReadingsList(panel);
}

// Colours violation rows light red. Called for NM_CUSTOMDRAW from the list.
// lParam: points to the NMLVCUSTOMDRAW structure. Returns what to tell the ListView.
static LRESULT colourReadingRow(LPARAM lParam) {
    NMLVCUSTOMDRAW* draw = (NMLVCUSTOMDRAW*)lParam;
    if (draw->nmcd.dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;  // "please ask me again for every row"
    }
    if (draw->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        if (draw->nmcd.lItemlParam == 1) {  // the hidden row data: 1 = violation
            draw->clrTextBk = COLOR_LIGHT_RED;
            draw->clrText = COLOR_RED;
        }
        return CDRF_NEWFONT;  // "I changed the colours"
    }
    return CDRF_DODEFAULT;
}

// Window procedure of the noise panel.
static LRESULT CALLBACK noisePanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_NOISE_SAVE) saveManualReading(panel);
        else if (LOWORD(wParam) == IDC_NOISE_SIMULATE) toggleSimulation(panel);
        else if (LOWORD(wParam) == IDC_NOISE_REFRESH) loadReadingsList(panel);
        return 0;
    case WM_TIMER:
        if (wParam == SIMULATION_TIMER_ID) {
            onSimulationTimer(panel);
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_NOISE_LIST && header->code == NM_CUSTOMDRAW) {
            return colourReadingRow(lParam);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_NOISE_LIST), LAYOUT_LIST_X, LAYOUT_TOP_Y + 36,
                   LOWORD(lParam) - LAYOUT_LIST_X - LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 36 - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the noise panel. parent: the main window. Returns the panel handle.
HWND createNoisePanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPNoisePanel", noisePanelProc);
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeTitle(panel, "Noise Monitor", x, LAYOUT_TITLE_Y, 400);

    makeLabel(panel, "Sensor", x, y, w, 20);
    makeCombo(panel, IDC_NOISE_SENSOR, x, y + 20, w);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Noise level (dB, 20-140)", x, y, w, 20);
    makeEdit(panel, IDC_NOISE_LEVEL, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP + 6;
    makeButton(panel, IDC_NOISE_SAVE, "Save Reading", x, y, w, 32);

    y += 64;
    makeLabel(panel, "Simulation", x, y, w, 20);
    makeButton(panel, IDC_NOISE_SIMULATE, "Start Simulation", x, y + 22, w, 32);
    HWND status = makeLabel(panel, "Simulation is stopped.", x, y + 62, w, 60);
    SetWindowLongPtrW(status, GWLP_ID, IDC_NOISE_SIM_STATUS);
    HWND period = makeLabel(panel, "", x, y + 130, w, 40);
    SetWindowLongPtrW(period, GWLP_ID, IDC_NOISE_PERIOD);

    makeLabel(panel, "Latest 50 readings (violations in red)", LAYOUT_LIST_X, LAYOUT_TOP_Y + 4, 320, 22);
    makeButton(panel, IDC_NOISE_REFRESH, "Refresh", LAYOUT_LIST_X + 330, LAYOUT_TOP_Y - 2, 90, 28);
    HWND list = makeListView(panel, IDC_NOISE_LIST, LAYOUT_LIST_X, LAYOUT_TOP_Y + 36, 600, 400);
    addListColumn(list, 0, "Recorded At", 150);
    addListColumn(list, 1, "Sensor", 80);
    addListColumn(list, 2, "Area", 160);
    addListColumn(list, 3, "Area Type", 110);
    addListColumn(list, 4, "Level (dB)", 80);
    addListColumn(list, 5, "Violation", 80);

    bool canEdit = currentRoleIs(appState, {"Admin", "Operator"});
    enableControl(panel, IDC_NOISE_SAVE, canEdit);
    enableControl(panel, IDC_NOISE_SIMULATE, canEdit);
    return panel;
}

// Called when the user opens the Noise Monitor.
void showNoisePanel() {
    HWND panel = appState.panels[MODULE_NOISE];
    if (!loadSensorsIntoCombo(GetDlgItem(panel, IDC_NOISE_SENSOR))) {
        appState.db.reportError(panel, "Could not load the sensors.");
        return;
    }
    loadReadingsList(panel);
}
