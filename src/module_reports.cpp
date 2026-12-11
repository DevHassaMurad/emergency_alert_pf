// module_reports.cpp
// Report selection, inclusive date filters, table preview and CSV / HTML export.
#include "modules.h"
#include "auth.h"
#include <commctrl.h>

#define IDC_REPORT_KIND   10001
#define IDC_REPORT_FROM   10002
#define IDC_REPORT_TO     10003
#define IDC_REPORT_RUN    10004
#define IDC_REPORT_CSV    10005
#define IDC_REPORT_HTML   10006
#define IDC_REPORT_HINT   10007
#define IDC_REPORT_STATUS 10008
#define IDC_REPORT_LIST   10009

// Clears the old snapshot and table, preventing export of an outdated selection.
static void clearReport(HWND panel) {
    appState.report = ReportResult();
    HWND list = GetDlgItem(panel, IDC_REPORT_LIST);
    ListView_DeleteAllItems(list);
    while (ListView_DeleteColumn(list, 0)) {}
    enableControl(panel, IDC_REPORT_CSV, false);
    enableControl(panel, IDC_REPORT_HTML, false);
    setFieldText(panel, IDC_REPORT_STATUS, "Choose a report and click Run Report.");
}

// Updates the report description and enables date inputs only for dated reports.
static void changeReport(HWND panel) {
    clearReport(panel);
    int index = getComboData(GetDlgItem(panel, IDC_REPORT_KIND));
    std::vector<ReportDefinition> reports = getReportDefinitions();
    if (index < 0 || index >= (int)reports.size()) return;
    setFieldText(panel, IDC_REPORT_HINT, reports[index].description);
    enableControl(panel, IDC_REPORT_FROM, reports[index].usesDates);
    enableControl(panel, IDC_REPORT_TO, reports[index].usesDates);
}

// Runs the selected query and fills the preview. Dates are inclusive at both ends.
static void loadReport(HWND panel) {
    if (!requireRole(appState, {"Admin", "Operator", "Viewer"})) return;
    int index = getComboData(GetDlgItem(panel, IDC_REPORT_KIND));
    std::string from = getDateText(panel, IDC_REPORT_FROM);
    std::string to = getDateText(panel, IDC_REPORT_TO);
    clearReport(panel);
    if (IsWindowEnabled(GetDlgItem(panel, IDC_REPORT_FROM)) && from > to) {
        showFieldError(panel, GetDlgItem(panel, IDC_REPORT_FROM), "From date must be on or before To date.");
        return;
    }
    ReportResult result;
    if (!runReport(index, from, to, result)) {
        appState.db.reportError(panel, "Could not run the report. Check your connection and date range.");
        return;
    }
    appState.report = result;
    HWND list = GetDlgItem(panel, IDC_REPORT_LIST);
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    for (size_t i = 0; i < result.columns.size(); i++) addListColumn(list, (int)i, result.columns[i], 160);
    // Keep the preview responsive; exports always contain the entire query result.
    size_t previewCount = result.rows.size() > 1000 ? 1000 : result.rows.size();
    for (size_t i = 0; i < previewCount; i++) addListRow(list, result.rows[i], (LPARAM)i);
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, TRUE);
    setFieldText(panel, IDC_REPORT_STATUS, result.period + " | " + std::to_string(result.rows.size()) +
                 " rows. Preview: " + std::to_string(previewCount) + ". Exports include all result rows.");
    enableControl(panel, IDC_REPORT_CSV, true);
    enableControl(panel, IDC_REPORT_HTML, true);
    logActivity(appState, "Run Report", result.title);
}

// Handles report controls, date changes and panel resizing.
static LRESULT CALLBACK reportsPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDC_REPORT_KIND && HIWORD(wParam) == CBN_SELCHANGE) changeReport(panel);
        if (id == IDC_REPORT_RUN) loadReport(panel);
        if (id == IDC_REPORT_CSV || id == IDC_REPORT_HTML) {
            std::string savedPath;
            bool saved = id == IDC_REPORT_CSV ? exportReportToCsv(panel, appState.report, savedPath)
                                             : exportReportToHtml(panel, appState.report, savedPath);
            if (saved) showInfo(panel, "Report saved to " + savedPath);
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR* notification = (NMHDR*)lParam;
        if ((notification->idFrom == IDC_REPORT_FROM || notification->idFrom == IDC_REPORT_TO) &&
            notification->code == DTN_DATETIMECHANGE) clearReport(panel);
        break;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_REPORT_LIST), 24, 230,
                   LOWORD(lParam) > 48 ? LOWORD(lParam) - 48 : 1,
                   HIWORD(lParam) > 250 ? HIWORD(lParam) - 250 : 1, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the report form and preview table. parent is the main window.
HWND createReportsPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPReportsPanel", reportsPanelProc);
    makeTitle(panel, "Reports & Export", 24, 16, 600);
    makeLabel(panel, "Report", 24, 62, 400, 20);
    HWND combo = makeCombo(panel, IDC_REPORT_KIND, 24, 84, 430);
    std::vector<ReportDefinition> reports = getReportDefinitions();
    for (size_t i = 0; i < reports.size(); i++) addComboItem(combo, reports[i].name, (int)i);
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
    makeLabel(panel, "From", 474, 62, 150, 20);
    makeDatePicker(panel, IDC_REPORT_FROM, 474, 84, 150);
    makeLabel(panel, "To (inclusive)", 644, 62, 150, 20);
    makeDatePicker(panel, IDC_REPORT_TO, 644, 84, 150);
    std::string today = getDateText(panel, IDC_REPORT_TO);
    setDateText(panel, IDC_REPORT_FROM, today.substr(0, 8) + "01");
    HWND hint = makeLabel(panel, "", 24, 120, 830, 34);
    SetWindowLongPtrW(hint, GWLP_ID, IDC_REPORT_HINT);
    makeButton(panel, IDC_REPORT_RUN, "Run Report", 24, 160, 150, 32);
    makeButton(panel, IDC_REPORT_CSV, "Export CSV", 190, 160, 150, 32);
    makeButton(panel, IDC_REPORT_HTML, "Export HTML", 356, 160, 150, 32);
    HWND status = makeLabel(panel, "", 24, 202, 830, 22);
    SetWindowLongPtrW(status, GWLP_ID, IDC_REPORT_STATUS);
    makeListView(panel, IDC_REPORT_LIST, 24, 230, 830, 350);
    changeReport(panel);
    return panel;
}

// Starts each visit with a clean snapshot. The user explicitly runs the report.
void showReportsPanel() {
    changeReport(appState.panels[MODULE_REPORTS]);
}
