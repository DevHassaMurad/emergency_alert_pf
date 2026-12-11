// =====================================================================
// reports_data.cpp
// The reports of the Reports module: their names, SQL and column headings,
// and runReport(), which runs one of them.
//
// Two kinds of report:
//   - Summaries: GROUP BY queries that count and average (per type, area, unit)
//   - Data exports: the full rows of one table, ready for Excel
// Reports with dates use two "?" values (From and To) in a prepared
// statement, so the dates can never change the SQL (prevents SQL injection).
// "x >= From AND x < To + 1 day" includes the whole To day.
// =====================================================================
#include "app_state.h"
#include "modules.h"

// Builds one report definition (keeps the lists below short and readable).
static ReportDefinition makeReport(const std::string& name, const std::string& description, bool usesDates,
                                   const std::string& sql, const std::vector<std::string>& columns) {
    ReportDefinition report;
    report.name = name;
    report.description = description;
    report.usesDates = usesDates;
    report.sql = sql;
    report.columns = columns;
    return report;
}

// Adds the summary reports (counts and averages) to the list.
static void addSummaryReports(std::vector<ReportDefinition>& reports) {
    reports.push_back(makeReport("Summary: requests by type",
        "How many requests of each type were created between the dates, and how they ended.", true,
        "SELECT r.request_type, COUNT(*), SUM(r.status IN ('New','Dispatched','On Scene')), "
        "SUM(r.status = 'Resolved'), SUM(r.status = 'False Alarm'), "
        "IFNULL(ROUND(AVG(TIMESTAMPDIFF(SECOND, r.created_at, r.arrived_at)) / 60, 1), '-') "
        "FROM requests r WHERE r.created_at >= ? AND r.created_at < DATE_ADD(?, INTERVAL 1 DAY) "
        "GROUP BY r.request_type ORDER BY COUNT(*) DESC",
        {"Type", "Total", "Still open", "Resolved", "False alarm", "Avg response (min)"}));

    reports.push_back(makeReport("Summary: requests by area",
        "Requests per city area between the dates, with critical ones and the average response time.", true,
        "SELECT a.name, COUNT(r.id), IFNULL(SUM(r.severity = 'Critical'), 0), "
        "IFNULL(SUM(r.status IN ('New','Dispatched','On Scene')), 0), IFNULL(SUM(r.status = 'Resolved'), 0), "
        "IFNULL(ROUND(AVG(TIMESTAMPDIFF(SECOND, r.created_at, r.arrived_at)) / 60, 1), '-') "
        "FROM areas a LEFT JOIN requests r ON r.area_id = a.id "
        "AND r.created_at >= ? AND r.created_at < DATE_ADD(?, INTERVAL 1 DAY) "
        "GROUP BY a.id, a.name ORDER BY COUNT(r.id) DESC, a.name",
        {"Area", "Requests", "Critical", "Still open", "Resolved", "Avg response (min)"}));

    reports.push_back(makeReport("Summary: noise violations by area",
        "Noise readings per area between the dates: how many were over the limit, average and loudest level.", true,
        "SELECT a.name, a.area_type, COUNT(n.id), IFNULL(SUM(n.is_violation), 0), "
        "IF(COUNT(n.id) = 0, '-', CONCAT(ROUND(100 * SUM(n.is_violation) / COUNT(n.id), 1), ' %')), "
        "IFNULL(ROUND(AVG(n.level_db), 1), '-'), IFNULL(MAX(n.level_db), '-') "
        "FROM areas a LEFT JOIN sensors s ON s.area_id = a.id "
        "LEFT JOIN noise_readings n ON n.sensor_id = s.id "
        "AND n.recorded_at >= ? AND n.recorded_at < DATE_ADD(?, INTERVAL 1 DAY) "
        "GROUP BY a.id, a.name, a.area_type ORDER BY IFNULL(SUM(n.is_violation), 0) DESC, a.name",
        {"Area", "Area type", "Readings", "Violations", "Violation rate", "Average dB", "Loudest dB"}));

    reports.push_back(makeReport("Summary: unit activity",
        "How often each unit was dispatched between the dates, and its average travel time to the scene.", true,
        "SELECT u.unit_code, u.unit_type, u.status, COUNT(r.id), IFNULL(SUM(r.status = 'Resolved'), 0), "
        "IFNULL(ROUND(AVG(TIMESTAMPDIFF(SECOND, r.dispatched_at, r.arrived_at)) / 60, 1), '-') "
        "FROM units u LEFT JOIN requests r ON r.assigned_unit_id = u.id "
        "AND r.dispatched_at >= ? AND r.dispatched_at < DATE_ADD(?, INTERVAL 1 DAY) "
        "GROUP BY u.id, u.unit_code, u.unit_type, u.status ORDER BY COUNT(r.id) DESC, u.unit_code",
        {"Unit", "Type", "Status now", "Dispatches", "Resolved", "Avg travel time (min)"}));
}

// Adds the full-data exports of the requests, readings and the activity log.
static void addDatedExports(std::vector<ReportDefinition>& reports) {
    reports.push_back(makeReport("Data: all requests (full details)",
        "Every request created between the dates, with caller, unit and all times.", true,
        "SELECT r.request_no, r.request_type, r.severity, a.name, r.status, IFNULL(u.unit_code, '-'), r.source, "
        "IFNULL(r.caller_name, ''), IFNULL(r.caller_phone, ''), DATE_FORMAT(r.created_at, '%Y-%m-%d %H:%i'), "
        "IFNULL(DATE_FORMAT(r.dispatched_at, '%Y-%m-%d %H:%i'), ''), IFNULL(DATE_FORMAT(r.arrived_at, '%Y-%m-%d %H:%i'), ''), "
        "IFNULL(DATE_FORMAT(r.resolved_at, '%Y-%m-%d %H:%i'), ''), IFNULL(r.description, '') "
        "FROM requests r JOIN areas a ON a.id = r.area_id LEFT JOIN units u ON u.id = r.assigned_unit_id "
        "WHERE r.created_at >= ? AND r.created_at < DATE_ADD(?, INTERVAL 1 DAY) ORDER BY r.id",
        {"Request No", "Type", "Severity", "Area", "Status", "Unit", "Source", "Caller", "Phone",
         "Created", "Dispatched", "On scene", "Closed", "Description"}));

    reports.push_back(makeReport("Data: noise readings",
        "Every noise reading between the dates (at most 50,000 rows).", true,
        "SELECT DATE_FORMAT(n.recorded_at, '%Y-%m-%d %H:%i:%s'), s.code, a.name, a.area_type, n.level_db, "
        "IF(n.is_violation = 1, 'Yes', 'No') FROM noise_readings n JOIN sensors s ON s.id = n.sensor_id "
        "JOIN areas a ON a.id = s.area_id "
        "WHERE n.recorded_at >= ? AND n.recorded_at < DATE_ADD(?, INTERVAL 1 DAY) ORDER BY n.id LIMIT 50000",
        {"Recorded at", "Sensor", "Area", "Area type", "Level (dB)", "Violation"}));

    reports.push_back(makeReport("Data: activity log",
        "Everything users did between the dates (at most 50,000 rows).", true,
        "SELECT DATE_FORMAT(l.created_at, '%Y-%m-%d %H:%i:%s'), IFNULL(u.username, '-'), l.action, "
        "IFNULL(l.details, '') FROM activity_log l LEFT JOIN users u ON u.id = l.user_id "
        "WHERE l.created_at >= ? AND l.created_at < DATE_ADD(?, INTERVAL 1 DAY) ORDER BY l.id LIMIT 50000",
        {"Time", "User", "Action", "Details"}));
}

// Adds the lists of resources (no dates: they show the current state).
static void addResourceLists(std::vector<ReportDefinition>& reports) {
    reports.push_back(makeReport("Data: response units",
        "All units with their base area, vehicle, current status and number of staff.", false,
        "SELECT u.unit_code, u.unit_type, a.name, u.vehicle_no, u.status, "
        "(SELECT COUNT(*) FROM staff s WHERE s.unit_id = u.id) "
        "FROM units u JOIN areas a ON a.id = u.base_area_id ORDER BY u.unit_code",
        {"Unit", "Type", "Base area", "Vehicle", "Status", "Staff"}));

    reports.push_back(makeReport("Data: staff",
        "All staff members with their role, unit and whether they are on duty.", false,
        "SELECT s.full_name, s.phone, s.staff_role, IFNULL(u.unit_code, 'None'), "
        "IF(s.is_on_duty = 1, 'Yes', 'No') FROM staff s LEFT JOIN units u ON u.id = s.unit_id ORDER BY s.full_name",
        {"Name", "Phone", "Role", "Unit", "On duty"}));

    reports.push_back(makeReport("Data: areas",
        "All city areas with their noise limits and number of sensors.", false,
        "SELECT a.name, a.area_type, a.day_limit_db, a.night_limit_db, "
        "(SELECT COUNT(*) FROM sensors s WHERE s.area_id = a.id), IFNULL(a.description, '') "
        "FROM areas a ORDER BY a.name",
        {"Area", "Type", "Day limit (dB)", "Night limit (dB)", "Sensors", "Description"}));

    reports.push_back(makeReport("Data: sensors",
        "All sensors with their area, status and latest reading.", false,
        "SELECT s.code, a.name, s.status, DATE_FORMAT(s.installed_on, '%Y-%m-%d'), "
        "IFNULL((SELECT n.level_db FROM noise_readings n WHERE n.sensor_id = s.id ORDER BY n.id DESC LIMIT 1), '-'), "
        "IFNULL((SELECT DATE_FORMAT(n.recorded_at, '%Y-%m-%d %H:%i') FROM noise_readings n "
        "WHERE n.sensor_id = s.id ORDER BY n.id DESC LIMIT 1), '-') "
        "FROM sensors s JOIN areas a ON a.id = s.area_id ORDER BY s.code",
        {"Sensor", "Area", "Status", "Installed on", "Last level (dB)", "Last reading"}));
}

// Returns every report, in the order of the drop-down.
std::vector<ReportDefinition> getReportDefinitions() {
    std::vector<ReportDefinition> reports;
    addSummaryReports(reports);
    addDatedExports(reports);
    addResourceLists(reports);
    return reports;
}

// Runs one report.
// reportIndex: position in getReportDefinitions(), fromDate / toDate: "YYYY-MM-DD",
// result: receives title, period, columns and rows. Returns false on a database error.
bool runReport(int reportIndex, const std::string& fromDate, const std::string& toDate, ReportResult& result) {
    std::vector<ReportDefinition> reports = getReportDefinitions();
    if (reportIndex < 0 || reportIndex >= (int)reports.size()) {
        return false;
    }
    const ReportDefinition& report = reports[reportIndex];
    std::vector<std::string> params;
    if (report.usesDates) {
        params = {fromDate, toDate};  // sent separately from the SQL (prepared statement)
    }
    result.title = report.name;
    result.period = report.usesDates ? fromDate + " to " + toDate : "All records (current state)";
    result.columns = report.columns;
    result.rows.clear();
    return appState.db.query(report.sql, params, result.rows);
}
