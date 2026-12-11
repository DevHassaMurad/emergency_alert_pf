// report_export.cpp
// Saves the displayed report through a standard Windows Save As dialog.
#include "modules.h"
#include "auth.h"
#include "report_format.h"
#include <commdlg.h>

// Asks where to save a report, then writes the UTF-8 data. On cancellation or
// failure returns false; savedPath receives the chosen filename only on success.
static bool saveReport(HWND owner, const ReportResult& report, bool csv, std::string& savedPath) {
    savedPath.clear();
    if (!requireRole(appState, {"Admin", "Operator", "Viewer"})) return false;
    if (report.columns.empty()) {
        showError(owner, "Run a report before exporting it.");
        return false;
    }
    wchar_t filename[32768] = L"MonitorEveryPart_report";
    OPENFILENAMEW dialog = {};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFile = filename;
    dialog.nMaxFile = 32768;
    dialog.lpstrFilter = csv ? L"CSV files (*.csv)\0*.csv\0\0" : L"HTML files (*.html)\0*.html\0\0";
    dialog.lpstrDefExt = csv ? L"csv" : L"html";
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&dialog)) {
        if (CommDlgExtendedError() != 0) showError(owner, "Could not open the Save As dialog.");
        return false;
    }
    std::string text = csv ? formatReportCsv(report) : formatReportHtml(report);
    HANDLE file = CreateFileW(filename, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        showError(owner, "Could not save the report. Choose a folder you can write to.");
        return false;
    }
    DWORD written = 0;
    bool ok = WriteFile(file, text.data(), (DWORD)text.size(), &written, nullptr) && written == text.size();
    bool closed = CloseHandle(file) != FALSE;
    if (!ok || !closed) {
        showError(owner, "The report could not be fully saved. Check free disk space and try again.");
        return false;
    }
    savedPath = toNarrow(filename);
    logActivity(appState, "Export Report", report.title + (csv ? " (CSV)" : " (HTML)"));
    return true;
}

// Exports report as CSV; owner owns the dialog, savedPath receives the filename.
bool exportReportToCsv(HWND owner, const ReportResult& report, std::string& savedPath) {
    return saveReport(owner, report, true, savedPath);
}

// Exports report as printable HTML; owner owns the dialog, savedPath receives the filename.
bool exportReportToHtml(HWND owner, const ReportResult& report, std::string& savedPath) {
    return saveReport(owner, report, false, savedPath);
}
