// report_format.cpp
// Converts report snapshots into UTF-8 CSV or printable HTML, escaping every cell.
#include "report_format.h"

// Quotes one CSV field, preserving commas, quotes and line breaks. Values that
// spreadsheets could execute as formulas are prefixed with a text apostrophe.
static std::string csvCell(const std::string& value) {
    std::string safe = value;
    size_t first = safe.find_first_not_of(" \t\r\n");
    if (first != std::string::npos && std::string("=+-@").find(safe[first]) != std::string::npos) {
        safe = "'" + safe;
    }
    std::string text = "\"";
    for (char c : safe) {
        if (c == '"') text += '"';
        text += c;
    }
    return text + "\"";
}

// Formats a row as CSV text with Windows line endings. cells contains its values.
static std::string csvRow(const std::vector<std::string>& cells) {
    std::string text;
    for (size_t i = 0; i < cells.size(); i++) {
        if (i > 0) text += ',';
        text += csvCell(cells[i]);
    }
    return text + "\r\n";
}

// Returns a CSV table with a UTF-8 marker so Excel recognises Unicode names.
std::string formatReportCsv(const ReportResult& report) {
    std::string text = "\xEF\xBB\xBF" + csvRow(report.columns);
    for (const DbRow& row : report.rows) text += csvRow(row);
    return text;
}

// Escapes plain database text for HTML so data cannot become markup or scripts.
static std::string htmlText(const std::string& value) {
    std::string text;
    for (char c : value) {
        switch (c) {
        case '&': text += "&amp;"; break;
        case '<': text += "&lt;"; break;
        case '>': text += "&gt;"; break;
        case '"': text += "&quot;"; break;
        case '\'': text += "&#39;"; break;
        default: text += c; break;
        }
    }
    return text;
}

// Returns a standalone printable HTML table with title, period and row count.
std::string formatReportHtml(const ReportResult& report) {
    std::string text = "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">"
        "<title>" + htmlText(report.title) + "</title><style>"
        "body{font:14px 'Segoe UI',sans-serif;margin:32px;color:#1f2933}"
        "table{border-collapse:collapse;width:100%}th,td{border:1px solid #e2e6ea;"
        "padding:8px;text-align:left;white-space:pre-wrap}th{background:#f4f6f8}"
        "thead{display:table-header-group}tr{break-inside:avoid}"
        "</style></head><body><h1>" + htmlText(report.title) + "</h1><p>" +
        htmlText(report.period) + " | Rows: " + std::to_string(report.rows.size()) +
        "</p><table><thead><tr>";
    for (const std::string& column : report.columns) text += "<th>" + htmlText(column) + "</th>";
    text += "</tr></thead><tbody>";
    for (const DbRow& row : report.rows) {
        text += "<tr>";
        for (const std::string& cell : row) text += "<td>" + htmlText(cell) + "</td>";
        text += "</tr>";
    }
    return text + "</tbody></table></body></html>";
}
