// =====================================================================
// database.cpp
// Implementation of the Database class (MySQL Connector/C).
//
// How a prepared statement works (used for EVERY query):
//   1. mysql_stmt_prepare  - send the SQL with "?" placeholders to MySQL.
//   2. mysql_stmt_bind_param - give MySQL the values for the "?" marks.
//   3. mysql_stmt_execute  - run it.
// The values travel separately from the SQL text, so a value can never
// change the meaning of the SQL. This is what prevents SQL injection.
// =====================================================================
#include "database.h"
#include "helpers.h"

#include <cstring>

// Biggest text we read from one column (descriptions are limited to 1000 characters).
const unsigned long COLUMN_BUFFER_SIZE = 4096;
// Most columns any of our SELECT statements returns.
const unsigned int MAX_RESULT_COLUMNS = 32;

// Creates an unconnected Database object.
Database::Database() {
    connection = nullptr;
    lastInsertId = 0;
    affectedRows = 0;
    lastErrorCode = 0;
}

// Closes the connection when the object is destroyed.
Database::~Database() {
    disconnect();
}

// Opens the connection to MySQL.
// host, port, user, password, databaseName: values from config.ini.
// Returns true when connected.
bool Database::connect(const std::string& host, int port, const std::string& user,
                       const std::string& password, const std::string& databaseName) {
    disconnect();
    connection = mysql_init(nullptr);
    if (connection == nullptr) {
        lastError = "mysql_init failed (out of memory)";
        return false;
    }
    // utf8mb4 = full Unicode, so names with any characters are stored correctly.
    mysql_options(connection, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    // Give up after 5 seconds when the server cannot be reached (wrong address, MySQL stopped).
    unsigned int timeoutSeconds = 5;
    mysql_options(connection, MYSQL_OPT_CONNECT_TIMEOUT, &timeoutSeconds);
#ifdef LIBMARIADB
    // The MariaDB client (MinGW build) refuses servers without an SSL certificate,
    // such as XAMPP. This makes it behave like the MySQL client: use encryption
    // when the server offers it, but do not demand a verified certificate.
    my_bool verifyCertificate = 0;
    mysql_options(connection, MYSQL_OPT_SSL_VERIFY_SERVER_CERT, &verifyCertificate);
#endif
    // An empty database name connects to the server only (used to create the database).
    const char* database = databaseName.empty() ? nullptr : databaseName.c_str();
    MYSQL* result = mysql_real_connect(connection, host.c_str(), user.c_str(), password.c_str(),
                                       database, (unsigned int)port, nullptr, 0);
    if (result == nullptr) {
        lastErrorCode = mysql_errno(connection);
        lastError = mysql_error(connection);
        mysql_close(connection);
        connection = nullptr;
        return false;
    }
    return true;
}

// Closes the connection (safe to call more than once).
void Database::disconnect() {
    if (connection != nullptr) {
        mysql_close(connection);
        connection = nullptr;
    }
}

// Saves the error text of a failed statement so reportError() can log it.
// statement: the failed statement (may be null), sql: the SQL we tried to run.
void Database::rememberStatementError(MYSQL_STMT* statement, const std::string& sql) {
    if (statement != nullptr) {
        lastErrorCode = mysql_stmt_errno(statement);
        lastError = mysql_stmt_error(statement);
    } else if (connection != nullptr) {
        lastErrorCode = mysql_errno(connection);
        lastError = mysql_error(connection);
    } else {
        lastErrorCode = 0;
        lastError = "Not connected to the database";
    }
    lastError += " | SQL: " + sql;
}

// Prepares a statement and binds every parameter as text.
// sql: SQL with "?" marks, params: one value per "?",
// binds / lengths: storage that must stay alive until the statement has run.
// Returns the prepared statement, or nullptr on failure.
MYSQL_STMT* Database::prepareStatement(const std::string& sql, const std::vector<std::string>& params,
                                       std::vector<MYSQL_BIND>& binds, std::vector<unsigned long>& lengths) {
    if (connection == nullptr) {
        rememberStatementError(nullptr, sql);
        return nullptr;
    }
    MYSQL_STMT* statement = mysql_stmt_init(connection);
    if (statement == nullptr) {
        rememberStatementError(nullptr, sql);
        return nullptr;
    }
    if (mysql_stmt_prepare(statement, sql.c_str(), (unsigned long)sql.size()) != 0) {
        rememberStatementError(statement, sql);
        mysql_stmt_close(statement);
        return nullptr;
    }
    // Fill one MYSQL_BIND per "?" - each value is sent as a string.
    binds.assign(params.size(), MYSQL_BIND());
    lengths.assign(params.size(), 0);
    for (size_t i = 0; i < params.size(); i++) {
        memset(&binds[i], 0, sizeof(MYSQL_BIND));
        lengths[i] = (unsigned long)params[i].size();
        binds[i].buffer_type = MYSQL_TYPE_STRING;
        binds[i].buffer = (void*)params[i].c_str();
        binds[i].buffer_length = lengths[i];
        binds[i].length = &lengths[i];
    }
    if (!params.empty() && mysql_stmt_bind_param(statement, binds.data()) != 0) {
        rememberStatementError(statement, sql);
        mysql_stmt_close(statement);
        return nullptr;
    }
    return statement;
}

// Runs an INSERT, UPDATE or DELETE as a prepared statement.
// sql: SQL with "?" marks, params: the values. Returns true on success.
bool Database::execute(const std::string& sql, const std::vector<std::string>& params) {
    std::vector<MYSQL_BIND> binds;
    std::vector<unsigned long> lengths;
    MYSQL_STMT* statement = prepareStatement(sql, params, binds, lengths);
    if (statement == nullptr) {
        return false;
    }
    if (mysql_stmt_execute(statement) != 0) {
        rememberStatementError(statement, sql);
        mysql_stmt_close(statement);
        return false;
    }
    affectedRows = (long long)mysql_stmt_affected_rows(statement);
    lastInsertId = (long long)mysql_stmt_insert_id(statement);
    mysql_stmt_close(statement);
    return true;
}

// Runs a SELECT as a prepared statement and reads all rows as text.
// sql: SQL with "?" marks, params: the values, rows: receives the result.
// Returns true on success.
bool Database::query(const std::string& sql, const std::vector<std::string>& params, std::vector<DbRow>& rows) {
    rows.clear();
    std::vector<MYSQL_BIND> binds;
    std::vector<unsigned long> lengths;
    MYSQL_STMT* statement = prepareStatement(sql, params, binds, lengths);
    if (statement == nullptr) {
        return false;
    }
    // The "metadata" tells us how many columns the result has.
    MYSQL_RES* metadata = mysql_stmt_result_metadata(statement);
    if (metadata == nullptr || mysql_stmt_execute(statement) != 0 || mysql_stmt_store_result(statement) != 0) {
        rememberStatementError(statement, sql);
        if (metadata != nullptr) mysql_free_result(metadata);
        mysql_stmt_close(statement);
        return false;
    }
    unsigned int columnCount = mysql_num_fields(metadata);
    if (columnCount > MAX_RESULT_COLUMNS) {
        columnCount = MAX_RESULT_COLUMNS;
    }

    // One text buffer per column. MySQL copies each value of the current row into them.
    std::vector<std::string> buffers(columnCount, std::string(COLUMN_BUFFER_SIZE, '\0'));
    std::vector<MYSQL_BIND> resultBinds(columnCount, MYSQL_BIND());
    std::vector<unsigned long> resultLengths(columnCount, 0);
    NullFlag nullFlags[MAX_RESULT_COLUMNS] = {};
    for (unsigned int i = 0; i < columnCount; i++) {
        memset(&resultBinds[i], 0, sizeof(MYSQL_BIND));
        resultBinds[i].buffer_type = MYSQL_TYPE_STRING;  // ask MySQL to give us text
        resultBinds[i].buffer = &buffers[i][0];
        resultBinds[i].buffer_length = COLUMN_BUFFER_SIZE;
        resultBinds[i].length = &resultLengths[i];
        resultBinds[i].is_null = &nullFlags[i];
    }
    bool ok = (mysql_stmt_bind_result(statement, resultBinds.data()) == 0);

    // Fetch rows one by one until MYSQL_NO_DATA.
    while (ok) {
        int status = mysql_stmt_fetch(statement);
        if (status == MYSQL_NO_DATA) {
            break;
        }
        if (status == 1) {
            ok = false;
            break;
        }
        DbRow row;
        for (unsigned int i = 0; i < columnCount; i++) {
            unsigned long length = resultLengths[i];
            if (length > COLUMN_BUFFER_SIZE) length = COLUMN_BUFFER_SIZE;  // value was cut (truncated)
            row.push_back(nullFlags[i] ? std::string() : std::string(buffers[i].c_str(), length));
        }
        rows.push_back(row);
    }
    if (!ok) {
        rememberStatementError(statement, sql);
    }
    mysql_free_result(metadata);
    mysql_stmt_free_result(statement);
    mysql_stmt_close(statement);
    return ok;
}

// Runs a SELECT that returns a single value (first column of the first row).
// value: receives the value ("" when there is no row). Returns true on success.
bool Database::queryValue(const std::string& sql, const std::vector<std::string>& params, std::string& value) {
    std::vector<DbRow> rows;
    if (!query(sql, params, rows)) {
        return false;
    }
    value = (rows.empty() || rows[0].empty()) ? "" : rows[0][0];
    return true;
}

// Runs SQL that contains NO user input: transaction commands and the
// statements of our own migration files (built into the exe).
// mysql_real_query sends the text as it is, without "?" placeholders, so it
// must never be used with text the user typed (that would allow SQL injection).
// Returns true on success.
bool Database::runStatement(const std::string& sql) {
    if (connection == nullptr || mysql_real_query(connection, sql.c_str(), (unsigned long)sql.size()) != 0) {
        rememberStatementError(nullptr, sql);
        return false;
    }
    // A statement may still produce a result (it should not); free it so the
    // connection is ready for the next command.
    MYSQL_RES* unused = mysql_store_result(connection);
    if (unused != nullptr) {
        mysql_free_result(unused);
    }
    return true;
}

// Starts a transaction: the following changes only become permanent on commit().
bool Database::beginTransaction() {
    return runStatement("START TRANSACTION");
}

// Makes all changes since beginTransaction() permanent.
bool Database::commit() {
    return runStatement("COMMIT");
}

// Cancels all changes since beginTransaction().
bool Database::rollback() {
    return runStatement("ROLLBACK");
}

// Returns the AUTO_INCREMENT id created by the last successful INSERT.
long long Database::getLastInsertId() const {
    return lastInsertId;
}

// Returns how many rows the last INSERT / UPDATE / DELETE changed.
long long Database::getAffectedRows() const {
    return affectedRows;
}

// Returns the MySQL error number of the last failure (1062 = duplicate value).
unsigned int Database::getLastErrorCode() const {
    return lastErrorCode;
}

// Returns MySQL's text for the last error, e.g. "Access denied for user 'root'".
std::string Database::getLastErrorText() const {
    // lastError may end with " | SQL: ..." (for the debugger); the user only needs MySQL's message.
    size_t sqlPart = lastError.find(" | SQL:");
    return sqlPart == std::string::npos ? lastError : lastError.substr(0, sqlPart);
}

// Returns the server's version text, or "" when not connected.
std::string Database::getServerVersion() const {
    if (connection == nullptr) {
        return "";
    }
    return mysql_get_server_info(connection);
}

// Returns true while a connection is open.
bool Database::isConnected() const {
    return connection != nullptr;
}

// Shows a friendly message to the user and writes the technical error
// (never passwords or secrets) to the debugger output window.
// owner: parent window, friendlyText: what the user should read.
void Database::reportError(HWND owner, const std::string& friendlyText) const {
    std::string technical = "[MonitorEveryPart] MySQL error " + std::to_string(lastErrorCode) + ": " + lastError + "\n";
    OutputDebugStringA(technical.c_str());
    MessageBoxW(owner, toWide(friendlyText).c_str(), L"MonitorEveryPart - Database problem", MB_OK | MB_ICONERROR);
}
