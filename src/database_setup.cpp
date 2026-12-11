// =====================================================================
// database_setup.cpp
// Creates and updates the app's own database ("migrations"), so a user
// who only has MonitorEveryPart.exe and XAMPP can set everything up from
// the Database Connection window. No .sql file has to be shared.
//
// How migrations work:
//  - Each change to the database structure is one numbered SQL file in
//    database\migrations\ (001_create_tables.sql, later 002_..., 003_...).
//  - app.rc builds those files INTO the exe as resources (RCDATA).
//  - The table schema_migrations remembers which numbers a database
//    already has. "Create / Update Database" runs only the missing ones,
//    in order, so existing data is never deleted.
//  - To change the structure later: add a NEW file and one line in
//    getMigrationSteps(). Never edit a migration that was already shared.
//
// Note: MySQL cannot undo CREATE TABLE with ROLLBACK (it commits at once),
// so the migration files use "IF NOT EXISTS" to be safe to run again.
// =====================================================================
#include "app_state.h"
#include "modules.h"
#include "../resources/resource.h"

#include <cctype>
#include <cstdlib>

// One migration: its number, a short name and the resource id of its SQL file.
struct MigrationStep {
    int         version;
    std::string name;
    int         resourceId;
};

// Returns all migrations in order. Add new ones at the END of this list.
static std::vector<MigrationStep> getMigrationSteps() {
    std::vector<MigrationStep> steps;
    steps.push_back({1, "Create tables", IDR_MIGRATION_001});
    return steps;
}

// Returns the newest migration number this exe knows (the version a ready database has).
int getLatestDatabaseVersion() {
    return getMigrationSteps().back().version;
}

// Checks a database name: 1 to 64 letters, digits or underscores.
// A name cannot be sent as a "?" value (it is part of the SQL itself), so this
// strict check is what stops SQL injection through the name. Returns true when valid.
bool isDatabaseNameValid(const std::string& name) {
    if (name.empty() || name.size() > 64) {
        return false;
    }
    for (char c : name) {
        if (!isalnum((unsigned char)c) && c != '_') {
            return false;
        }
    }
    return true;
}

// Copies a text resource (one of our SQL files) out of the exe.
// resourceId: e.g. IDR_MIGRATION_001, text: receives the file content. Returns true on success.
static bool loadSqlResource(int resourceId, std::string& text) {
    HRSRC info = FindResourceW(appState.hInstance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (info == nullptr) {
        return false;
    }
    HGLOBAL data = LoadResource(appState.hInstance, info);
    const char* bytes = (const char*)LockResource(data);  // a pointer into the exe, no copy yet
    if (bytes == nullptr) {
        return false;
    }
    text.assign(bytes, SizeofResource(appState.hInstance, info));
    return true;
}

// Runs every statement of a SQL script, one by one.
// Our scripts follow two simple rules: a statement ends with ";" at the end
// of a line, and comment lines start with "--". Returns true when all worked.
static bool runSqlScript(Database& db, const std::string& script) {
    std::string statement;
    size_t start = 0;
    while (start < script.size()) {
        size_t end = script.find('\n', start);
        if (end == std::string::npos) end = script.size();
        std::string line = trimText(script.substr(start, end - start));
        start = end + 1;
        if (line.empty() || line.rfind("--", 0) == 0) {
            continue;  // empty line or comment
        }
        statement += line + "\n";
        if (line.back() == ';') {
            statement.pop_back();  // the "\n"
            statement.pop_back();  // the ";" (mysql_real_query wants one statement without it)
            if (!db.runStatement(statement)) {
                return false;
            }
            statement.clear();
        }
    }
    return statement.empty() || db.runStatement(statement);
}

// Reads which migration number a connected database has (0 = none yet).
// db: connected to the app database, version: receives the number. Returns false on a real error.
bool getDatabaseVersion(Database& db, int& version) {
    std::string value;
    if (!db.queryValue("SELECT IFNULL(MAX(version), 0) FROM schema_migrations", {}, value)) {
        version = 0;
        // 1146 = "table doesn't exist": an empty or older database, not an error.
        return db.getLastErrorCode() == 1146;
    }
    version = std::atoi(value.c_str());
    return true;
}

// Connects to the MySQL server and looks at the database named in config.
// message: receives a sentence for the user. Returns one of the DB_STATUS_ values.
int checkDatabaseStatus(const AppConfig& config, std::string& message) {
    Database db;
    if (!db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, "")) {
        message = "Could not connect to MySQL at " + config.dbHost + ":" + std::to_string(config.dbPort) +
                  ".\nMySQL says: " + db.getLastErrorText();
        return DB_STATUS_NO_SERVER;
    }
    std::string server = db.getServerVersion();
    std::string count;
    // Prepared statement: the typed database name is sent as a value (prevents SQL injection).
    if (!db.queryValue("SELECT COUNT(*) FROM information_schema.SCHEMATA WHERE SCHEMA_NAME = ?",
                       {config.dbName}, count) || count == "0") {
        message = "Connected to MySQL " + server + ".\nThe database '" + config.dbName +
                  "' does not exist yet: click Create / Update Database.";
        return DB_STATUS_NO_DATABASE;
    }
    int version = 0;
    if (!db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, config.dbName) ||
        !getDatabaseVersion(db, version)) {
        message = "Connected, but the database '" + config.dbName + "' could not be read.\nMySQL says: " +
                  db.getLastErrorText();
        return DB_STATUS_NO_SERVER;
    }
    int latest = getLatestDatabaseVersion();
    if (version < latest) {
        message = "Connected to MySQL " + server + ". The database '" + config.dbName + "' is at version " +
                  std::to_string(version) + " of " + std::to_string(latest) + ":\nclick Create / Update Database.";
        return DB_STATUS_NEEDS_UPDATE;
    }
    message = "Connected to MySQL " + server + ".\nThe database '" + config.dbName + "' is ready (version " +
              std::to_string(version) + ").";
    return DB_STATUS_READY;
}

// Runs the migrations this database does not have yet, in order.
// db: connected to the app database, appliedNames: receives "Create tables, ...".
// Returns true when all worked.
static bool applyPendingMigrations(Database& db, std::string& appliedNames) {
    // The bookkeeping table: one row per migration that has been run.
    if (!db.runStatement("CREATE TABLE IF NOT EXISTS schema_migrations ("
                         "version INT PRIMARY KEY, name VARCHAR(100) NOT NULL, "
                         "applied_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP"
                         ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4")) {
        return false;
    }
    int version = 0;
    if (!getDatabaseVersion(db, version)) {
        return false;
    }
    for (const MigrationStep& step : getMigrationSteps()) {
        if (step.version <= version) {
            continue;  // already done earlier
        }
        std::string script;
        if (!loadSqlResource(step.resourceId, script) || !runSqlScript(db, script)) {
            return false;
        }
        // Prepared statement for the bookkeeping row (values sent separately).
        if (!db.execute("INSERT INTO schema_migrations (version, name, applied_at) VALUES (?, ?, NOW())",
                        {std::to_string(step.version), step.name})) {
            return false;
        }
        appliedNames += (appliedNames.empty() ? "" : ", ") + step.name;
    }
    return true;
}

// Adds the sample areas, sensors, units and staff, but only to a database
// where all four tables are still empty. note: receives what happened.
// Returns false only on a database error.
static bool addSampleDataIfEmpty(Database& db, std::string& note) {
    std::string total;
    if (!db.queryValue("SELECT (SELECT COUNT(*) FROM areas) + (SELECT COUNT(*) FROM sensors) + "
                       "(SELECT COUNT(*) FROM units) + (SELECT COUNT(*) FROM staff)", {}, total)) {
        return false;
    }
    if (total != "0") {
        note = " Sample data was not added because the database already has data.";
        return true;
    }
    std::string script;
    if (!loadSqlResource(IDR_SAMPLE_DATA, script)) {
        return false;
    }
    // Several tables at once: all sample rows, or none of them.
    if (!db.beginTransaction()) {
        return false;
    }
    if (!runSqlScript(db, script) || !db.commit()) {
        db.rollback();
        return false;
    }
    note = " Sample areas, sensors, units and staff were added.";
    return true;
}

// Creates the database if needed, runs the missing migrations and, if asked,
// adds sample data. Existing data is never deleted.
// config: connection settings, addSampleData: the tick box, message: result for the user.
// Returns true on success.
bool createOrUpdateDatabase(const AppConfig& config, bool addSampleData, std::string& message) {
    if (!isDatabaseNameValid(config.dbName)) {
        message = "The database name may only contain letters, digits and _.";
        return false;
    }
    Database db;
    if (!db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, "")) {
        message = "Could not connect to MySQL.\nMySQL says: " + db.getLastErrorText();
        return false;
    }
    // The name is part of the SQL text; it is safe because isDatabaseNameValid() allowed only a-z, 0-9 and _.
    std::string sql = "CREATE DATABASE IF NOT EXISTS `" + config.dbName +
                      "` CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci";
    std::string applied;
    std::string sampleNote;
    bool ok = db.runStatement(sql) &&
              db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, config.dbName) &&
              applyPendingMigrations(db, applied) &&
              (!addSampleData || addSampleDataIfEmpty(db, sampleNote));
    if (!ok) {
        message = "Creating or updating the database failed.\nMySQL says: " + db.getLastErrorText();
        return false;
    }
    std::string done = applied.empty() ? "nothing to update" : "applied: " + applied;
    // Logged without a user (nobody is logged in yet); prepared statement for the text.
    db.execute("INSERT INTO activity_log (user_id, action, details, created_at) VALUES (NULL, 'Database Setup', ?, NOW())",
               {"Database version " + std::to_string(getLatestDatabaseVersion()) + ", " + done});
    message = "The database '" + config.dbName + "' is ready (version " +
              std::to_string(getLatestDatabaseVersion()) + "), " + done + "." + sampleNote;
    return true;
}
