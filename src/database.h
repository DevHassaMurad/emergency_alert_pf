// =====================================================================
// database.h
// The Database class: the ONLY class in this project.
// It wraps the MySQL C API (Connector/C) so the rest of the app can:
//   - connect / disconnect
//   - run prepared statements with "?" placeholders
//   - read result rows as text
//   - use transactions (START TRANSACTION / COMMIT / ROLLBACK)
// Every value goes in and comes out as std::string. MySQL converts the
// text to INT, DECIMAL, DATE, ... by itself. A NULL column comes back as "".
// =====================================================================
#pragma once

#include <winsock2.h>
#include <windows.h>
#include <mysql.h>

// The "is this column NULL?" flag is a bool in MySQL 8 but a char (my_bool)
// in the MariaDB client library used by the MinGW build. NullFlag picks the right one.
#ifdef LIBMARIADB
typedef my_bool NullFlag;
#else
typedef bool NullFlag;
#endif
#include <string>
#include <vector>

// One result row: one string per column
typedef std::vector<std::string> DbRow;

class Database {
public:
    Database();
    ~Database();

    bool connect(const std::string& host, int port, const std::string& user,
                 const std::string& password, const std::string& databaseName);
    void disconnect();

    // Runs INSERT / UPDATE / DELETE. Returns true on success.
    bool execute(const std::string& sql, const std::vector<std::string>& params);

    // Runs a SELECT and puts every row into "rows". Returns true on success.
    bool query(const std::string& sql, const std::vector<std::string>& params, std::vector<DbRow>& rows);

    // Runs a SELECT that returns one value (for example COUNT(*)).
    bool queryValue(const std::string& sql, const std::vector<std::string>& params, std::string& value);

    // Runs SQL that contains NO user input, e.g. a statement from our own
    // migration files (CREATE TABLE ...). Returns true on success.
    bool runStatement(const std::string& sql);

    bool beginTransaction();
    bool commit();
    bool rollback();

    long long getLastInsertId() const;
    long long getAffectedRows() const;
    unsigned int getLastErrorCode() const;
    std::string getLastErrorText() const;   // MySQL's own error text (never contains passwords)
    std::string getServerVersion() const;   // e.g. "10.4.32-MariaDB"
    bool isConnected() const;

    // Shows a friendly message box and writes the technical error to the debugger output.
    void reportError(HWND owner, const std::string& friendlyText) const;

private:
    MYSQL*       connection;
    long long    lastInsertId;
    long long    affectedRows;
    unsigned int lastErrorCode;
    std::string  lastError;

    MYSQL_STMT* prepareStatement(const std::string& sql, const std::vector<std::string>& params,
                                 std::vector<MYSQL_BIND>& binds, std::vector<unsigned long>& lengths);
    void rememberStatementError(MYSQL_STMT* statement, const std::string& sql);
};
