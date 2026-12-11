// report_checks.cpp
// Integration checks using a new disposable database, never the app database.
// Set MONITOR_SEED_PASSWORD to the requested demo password before running.
#include "../src/modules.h"
#include "../src/auth.h"
#include "../src/report_format.h"
#include <cstdlib>
#include <iostream>

AppState appState;

// Reports one failed expectation. Returns its condition so callers stop safely.
static bool check(bool condition, const std::string& message) {
    if (!condition) std::cerr << "FAIL: " << message << "\n";
    return condition;
}

// Reads a test setting without printing secrets. Uses fallback when absent.
static std::string setting(const char* name, const std::string& fallback) {
    const char* value = std::getenv(name);
    return value == nullptr ? fallback : value;
}

// Tests first-admin validation, atomic account creation and existing-account rules.
// The database is empty again on success, ready for the separate demo seed checks.
static bool checkInitialSetup() {
    std::string message;
    std::string password = setting("MONITOR_SEED_PASSWORD", "") + "Setup";
    if (!check(getInitialAccountStatus(appState.db) == INITIAL_ACCOUNT_EMPTY, "setup starts empty")) return false;
    if (!check(validateInitialAdministrator("A", "setup_admin", password, password, message) == 1,
               "setup validates name")) return false;
    if (!check(validateInitialAdministrator("Setup Admin", "bad user", password, password, message) == 2,
               "setup validates username")) return false;
    if (!check(validateInitialAdministrator("Setup Admin", "setup_admin", "weak", "weak", message) == 3,
               "setup validates password")) return false;
    if (!check(validateInitialAdministrator("Setup Admin", "setup_admin", password, "different", message) == 4,
               "setup validates confirmation")) return false;
    // Force the second write to fail and verify the first write rolls back.
    if (!appState.db.runStatement("RENAME TABLE activity_log TO setup_log_hold")) return false;
    bool createdWithoutLog = createInitialAdministrator(appState, "Setup Admin", "setup_admin", password, password, message);
    if (!appState.db.runStatement("RENAME TABLE setup_log_hold TO activity_log")) return false;
    if (!check(!createdWithoutLog && getInitialAccountStatus(appState.db) == INITIAL_ACCOUNT_EMPTY,
               "setup rolls back account when logging fails")) return false;
    if (!check(createInitialAdministrator(appState, "Setup Admin", "setup_admin", password, password, message),
               "custom administrator created")) return false;
    if (!check(getInitialAccountStatus(appState.db) == INITIAL_ACCOUNT_READY, "setup now ready")) return false;
    if (!check(!seedInitialAdministrator(appState.db, message), "onboarding cannot seed over existing accounts")) return false;
    if (!check(!createInitialAdministrator(appState, "Second Admin", "second_admin", password, password, message),
               "onboarding cannot add another admin")) return false;
    if (!check(loginUser(appState, "setup_admin", password) == LOGIN_OK, "custom admin can sign in")) return false;
    std::string userId = std::to_string(appState.userId);
    if (!appState.db.execute("UPDATE users SET is_active = 0 WHERE id = ?", {userId})) return false;
    if (!check(getInitialAccountStatus(appState.db) == INITIAL_ACCOUNT_LOCKED && !seedInitialAdministrator(appState.db, message),
               "onboarding does not bypass inactive accounts")) return false;
    if (!appState.db.execute("DELETE FROM users WHERE id = ?", {userId})) return false;
    clearSession(appState);
    Database disconnected;
    return check(getInitialAccountStatus(disconnected) == INITIAL_ACCOUNT_ERROR &&
                 getInitialAccountStatus(appState.db) == INITIAL_ACCOUNT_EMPTY, "setup handles unavailable databases");
}

// Tests seed idempotence, salted hashes, login, roles and preserving changed passwords.
static bool checkAdminSeed() {
    std::string message;
    std::string password = setting("MONITOR_SEED_PASSWORD", "");
    if (!check(!password.empty(), "MONITOR_SEED_PASSWORD is required")) return false;
    if (!check(seedInitialAdministrator(appState.db, message), message)) return false;
    if (!check(seedAdminAccount(appState.db, message), "repeat admin seed")) return false;
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT password_hash, salt, role, is_active FROM users WHERE username = ?",
                           {"admin@gmail.com"}, rows)) return false;
    if (!check(rows.size() == 1 && rows[0][0].size() == 64 && rows[0][1].size() == 32 &&
               rows[0][0] != password && rows[0][2] == "Admin" && rows[0][3] == "1", "seeded account fields")) return false;
    std::string count;
    if (!appState.db.queryValue("SELECT COUNT(*) FROM activity_log WHERE action = 'Seed Admin'", {}, count)) return false;
    if (!check(count == "1", "seed logged exactly once")) return false;
    if (!check(loginUser(appState, "admin@gmail.com", password) == LOGIN_OK, "seed password logs in")) return false;
    if (!check(requireRole(appState, {"Admin"}), "seed has valid Admin JWT")) return false;
    if (!check(loginUser(appState, "admin@gmail.com", password + "wrong") == LOGIN_FAILED, "wrong password rejected")) return false;
    int userId = appState.userId;
    if (!resetUserPassword(appState, userId, password + "changed")) return false;
    if (!check(seedAdminAccount(appState.db, message), "repeat after password change")) return false;
    if (!check(loginUser(appState, "admin@gmail.com", password + "changed") == LOGIN_OK, "seed preserves changed password")) return false;
    if (!appState.db.execute("UPDATE users SET role = 'Viewer' WHERE id = ?", {std::to_string(userId)})) return false;
    if (!check(!seedAdminAccount(appState.db, message), "seed does not promote an existing account")) return false;
    if (!appState.db.execute("UPDATE users SET role = 'Admin' WHERE id = ?", {std::to_string(userId)})) return false;
    return true;
}

// Inserts report fixtures with readings and requests on both sides of date boundaries.
static bool insertFixtures() {
    if (!appState.db.execute("INSERT INTO areas (name, area_type, day_limit_db, night_limit_db) VALUES (?, 'Residential', 55, 45)",
                             {"Test <Area> & city"})) return false;
    if (!appState.db.execute("INSERT INTO sensors (code, area_id, status, installed_on) VALUES ('TEST-01', 1, 'Online', '2026-01-01')", {})) return false;
    if (!appState.db.execute("INSERT INTO units (unit_code, unit_type, base_area_id, vehicle_no, status) "
                             "VALUES ('TEST-UNIT', 'Police', 1, 'TEST', 'Available')", {})) return false;
    if (!appState.db.execute("INSERT INTO staff (full_name, phone, staff_role, unit_id, is_on_duty) "
                             "VALUES ('Test Staff', '0000', 'Police Officer', 1, 1)", {})) return false;
    const std::vector<std::string> times = {"2026-12-10 23:59:59", "2026-12-11 00:00:00",
                                           "2026-12-11 23:59:59", "2026-12-12 00:00:00"};
    for (size_t i = 0; i < times.size(); i++) {
        if (!appState.db.execute("INSERT INTO requests (request_no, request_type, severity, area_id, source, "
                                 "status, assigned_unit_id, created_at, description) "
                                 "VALUES (?, 'Fire Alarm', 'Critical', 1, 'Phone Call', 'New', 1, ?, ?)",
                                 {"TEST-" + std::to_string(i), times[i], "Comma, quote\"\n<script>alert(1)</script>"})) return false;
        if (!appState.db.execute("INSERT INTO noise_readings (sensor_id, level_db, recorded_at, is_violation) VALUES (1, 75, ?, 1)",
                                 {times[i]})) return false;
    }
    return appState.db.execute("UPDATE requests SET status = 'Resolved', dispatched_at = '2026-12-11 00:01:00', "
                               "arrived_at = '2026-12-11 00:10:00', resolved_at = '2026-12-11 00:20:00' WHERE request_no = 'TEST-1'", {});
}

// Executes every report and verifies counts, boundary inclusion and summary values.
static bool checkReports() {
    std::vector<ReportDefinition> reports = getReportDefinitions();
    if (!check(reports.size() == 11, "all eleven reports registered")) return false;
    for (size_t i = 0; i < reports.size(); i++) {
        ReportResult result;
        if (!check(runReport((int)i, "2026-12-11", "2026-12-11", result), reports[i].name)) return false;
        for (const DbRow& row : result.rows) {
            if (!check(row.size() == result.columns.size(), "column count for " + reports[i].name)) return false;
        }
        if (i == 0 && !check(result.rows.size() == 1 && result.rows[0][1] == "2" && result.rows[0][2] == "1" &&
                             result.rows[0][3] == "1" && result.rows[0][5] == "10.0", "request summary counts and response")) return false;
        if (i == 2 && !check(result.rows.size() == 1 && result.rows[0][2] == "2" && result.rows[0][3] == "2",
                             "noise counts include the full To day")) return false;
        if (i == 3 && !check(result.rows.size() == 1 && result.rows[0][3] == "1" && result.rows[0][5] == "9.0",
                             "unit dispatch and travel summary")) return false;
        if (i == 4 && !check(result.rows.size() == 2 && result.rows[0][0] == "TEST-1" && result.rows[1][0] == "TEST-2",
                             "request date boundaries")) return false;
        if (i == 5 && !check(result.rows.size() == 2, "noise date boundaries")) return false;
        if (i >= 7 && !check(result.rows.size() == 1, "resource report rows")) return false;
    }
    ReportResult empty;
    if (!check(runReport(4, "2020-01-01", "2020-01-01", empty) && empty.rows.empty(), "empty report")) return false;
    return check(!runReport(-1, "", "", empty) && !runReport(11, "", "", empty), "invalid report index rejected");
}

// Checks CSV quoting, Unicode, formula protection, HTML escaping and empty exports.
static bool checkExportText() {
    ReportResult report;
    report.title = "Test <report>";
    report.period = "2026-12-11 & period";
    report.columns = {"Text", "Formula", "Unicode"};
    report.rows = {{"Comma, quote\"\r\n<script>x</script>", " \t=1+1", "\xD8\xAD\xD8\xB3\xD9\x86"}};
    std::string csv = formatReportCsv(report);
    if (!check(csv.substr(0, 3) == "\xEF\xBB\xBF", "CSV UTF-8 marker")) return false;
    if (!check(csv.find("\"Comma, quote\"\"\r\n<script>x</script>\"") != std::string::npos, "CSV escaping")) return false;
    if (!check(csv.find("\"' \t=1+1\"") != std::string::npos, "CSV formula protection")) return false;
    if (!check(csv.find(report.rows[0][2]) != std::string::npos, "CSV Unicode preserved")) return false;
    std::string html = formatReportHtml(report);
    if (!check(html.find("<script>") == std::string::npos && html.find("&lt;script&gt;") != std::string::npos &&
               html.find("Test &lt;report&gt;") != std::string::npos && html.find("&amp; period") != std::string::npos,
               "HTML text escaped")) return false;
    report.rows.clear();
    if (!check(formatReportCsv(report) == "\xEF\xBB\xBF\"Text\",\"Formula\",\"Unicode\"\r\n", "empty CSV has headings")) return false;
    return check(formatReportHtml(report).find("Rows: 0") != std::string::npos, "empty HTML has count");
}

// Creates an isolated database, runs checks, then drops only that database.
int main() {
    appState.hInstance = GetModuleHandleW(nullptr);
    appState.config.dbHost = setting("MONITOR_TEST_HOST", "127.0.0.1");
    appState.config.dbPort = std::atoi(setting("MONITOR_TEST_PORT", "3306").c_str());
    appState.config.dbUser = setting("MONITOR_TEST_USER", "root");
    appState.config.dbPassword = setting("MONITOR_TEST_PASSWORD", "");
    appState.config.dbName = "monitor_reports_test_" + std::to_string(GetCurrentProcessId());
    appState.config.jwtSecret = generateSalt() + generateSalt();
    std::string message;
    Database server;
    if (!server.connect(appState.config.dbHost, appState.config.dbPort, appState.config.dbUser,
                         appState.config.dbPassword, "")) return 1;
    std::string exists;
    if (!server.queryValue("SELECT COUNT(*) FROM information_schema.SCHEMATA WHERE SCHEMA_NAME = ?",
                           {appState.config.dbName}, exists) || exists != "0") return 1;
    bool ok = checkExportText() && createOrUpdateDatabase(appState.config, false, message);
    if (ok) ok = appState.db.connect(appState.config.dbHost, appState.config.dbPort, appState.config.dbUser,
                                     appState.config.dbPassword, appState.config.dbName);
    if (ok) ok = checkInitialSetup() && checkAdminSeed() && insertFixtures() && checkReports();
    if (!ok) std::cerr << "Database error: " << appState.db.getLastErrorText() << "\n";
    appState.db.disconnect();
    // Name is generated above from a fixed prefix and numeric process id, never user input.
    bool cleaned = server.runStatement("DROP DATABASE IF EXISTS `" + appState.config.dbName + "`");
    if (!check(cleaned, "temporary database removed")) return 1;
    if (ok) std::cout << "PASS: initial setup, admin seed, authentication, eleven reports, date boundaries and export formatting.\n";
    return ok ? 0 : 1;
}
