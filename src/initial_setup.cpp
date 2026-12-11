// initial_setup.cpp
// Initial account rules shared by onboarding and integration checks.
#include "modules.h"
#include "auth.h"

// Returns whether an empty database needs an admin, has an active admin, or has
// existing accounts requiring their owner's help. A query failure returns -1.
int getInitialAccountStatus(Database& db) {
    std::vector<DbRow> rows;
    if (!db.query("SELECT COUNT(*), COALESCE(SUM(role = 'Admin' AND is_active = 1), 0) FROM users", {}, rows)) {
        return INITIAL_ACCOUNT_ERROR;
    }
    if (rows[0][0] == "0") return INITIAL_ACCOUNT_EMPTY;
    return rows[0][1] == "0" ? INITIAL_ACCOUNT_LOCKED : INITIAL_ACCOUNT_READY;
}

// Applies the demo seed only while onboarding an empty database.
// Existing installations use their existing accounts; message explains failures.
bool seedInitialAdministrator(Database& db, std::string& message) {
    int status = getInitialAccountStatus(db);
    if (status != INITIAL_ACCOUNT_EMPTY) {
        message = status == INITIAL_ACCOUNT_ERROR ? "Could not check accounts. Please check your connection."
                                                  : "Accounts already exist. Use your existing administrator.";
        return false;
    }
    return seedAdminAccount(db, message);
}

// Validates first-admin fields. Returns 0 when valid, otherwise the field number
// (1=name, 2=username, 3=password, 4=confirmation); message explains the error.
int validateInitialAdministrator(const std::string& fullName, const std::string& username,
    const std::string& password, const std::string& confirm, std::string& message) {
    if (fullName.size() < 2 || fullName.size() > 100) {
        message = "Full name must be 2 to 100 characters.";
        return 1;
    }
    if (!isUsernameValid(username)) {
        message = "Username must be 4 to 20 characters: letters, digits or _ only.";
        return 2;
    }
    if (!isPasswordStrong(password)) {
        message = "Password must be 8 to 64 characters and contain a letter and a number.";
        return 3;
    }
    if (password != confirm) {
        message = "The two passwords do not match.";
        return 4;
    }
    message.clear();
    return 0;
}

// Creates the first admin only on an empty database, with a fresh salt and an
// activity-log entry in one transaction. Existing accounts are never modified.
bool createInitialAdministrator(AppState& state, const std::string& fullName, const std::string& username,
    const std::string& password, const std::string& confirm, std::string& message) {
    if (validateInitialAdministrator(fullName, username, password, confirm, message) != 0) return false;
    int status = getInitialAccountStatus(state.db);
    if (status != INITIAL_ACCOUNT_EMPTY) {
        message = status == INITIAL_ACCOUNT_ERROR ? "Could not check existing accounts. Check your connection."
                                                  : "Accounts already exist. Sign in with an existing administrator.";
        return false;
    }
    if (!state.db.beginTransaction()) {
        message = "Could not start account setup. Please try again.";
        return false;
    }
    bool ok = createUserAccount(state, fullName, username, password, "Admin", true);
    if (ok) {
        // Prepared statement: the chosen name is sent separately, preventing SQL injection.
        ok = state.db.execute("INSERT INTO activity_log (user_id, action, details) VALUES (?, 'Create User', ?)",
                              {std::to_string(state.db.getLastInsertId()), "First admin created during initial setup"});
    }
    if (!ok || !state.db.commit()) {
        OutputDebugStringA(("[MonitorEveryPart] Initial account: " + state.db.getLastErrorText() + "\n").c_str());
        state.db.rollback();
        message = "Could not create the administrator. Please check your connection and try again.";
        return false;
    }
    message = "Administrator created.";
    return true;
}
