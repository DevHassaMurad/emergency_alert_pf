// admin_seed.cpp
// Optional demo administrator. Only the salted password hash is stored here.
// Repeating the seed never changes an existing account or its password.
#include "modules.h"

// Inserts the requested admin into a connected database and records the action.
// message receives the result. Returns false on a database error or account conflict.
bool seedAdminAccount(Database& db, std::string& message) {
    const std::string username = "admin@gmail.com";
    std::vector<DbRow> users;
    // Prepared statement: the account name is sent separately from the SQL.
    if (!db.query("SELECT role, is_active FROM users WHERE username = ?", {username}, users)) {
        message = "Could not check the admin account. Check the database setup.";
        return false;
    }
    if (!users.empty()) {
        bool ready = users[0][0] == "Admin" && users[0][1] == "1";
        message = ready ? "admin@gmail.com already exists. Its current password was kept."
                        : "admin@gmail.com already exists but is not an active Admin. No account was changed.";
        return ready;
    }
    if (!db.beginTransaction()) {
        message = "Could not start the admin seed transaction.";
        return false;
    }
    // Random 16-byte salt and SHA-256(salt + requested password), matching auth.cpp.
    // The plaintext password is absent from the application source.
    bool ok = db.execute(
        "INSERT INTO users (full_name, username, password_hash, salt, role, is_active) "
        "VALUES (?, ?, ?, ?, 'Admin', 1)",
        {"Administrator", username,
         "a2d230d28f460fd938274b9160b658698455db1b67113e34c00f7908c793dd42",
         "47e1ad53384afbc159384ad4824422eb"});
    if (ok) {
        ok = db.execute("INSERT INTO activity_log (user_id, action, details) VALUES (?, 'Seed Admin', ?)",
                        {std::to_string(db.getLastInsertId()), "Created the requested demo administrator"});
    }
    if (!ok || !db.commit()) {
        OutputDebugStringA(("[MonitorEveryPart] Admin seed failed: " + db.getLastErrorText() + "\n").c_str());
        db.rollback();
        message = "Could not create the admin account. No seed changes were saved.";
        return false;
    }
    message = "Created admin@gmail.com. Log in with the password supplied for this seed.";
    return true;
}
