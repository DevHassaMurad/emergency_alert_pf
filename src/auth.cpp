// =====================================================================
// auth.cpp
// Passwords, login, the JWT token, permission checks and the activity log.
//
// ---------------------------------------------------------------------
// What is a JWT? (JSON Web Token)
// ---------------------------------------------------------------------
// A JWT is a small piece of text that proves "who is logged in". It has
// three parts separated by dots:   header.payload.signature
//
//   header    - says which algorithm signed the token (here HS256).
//   payload   - the "claims": iss (issuer), sub (user id), name, role,
//               iat (issued at) and exp (expires at).
//   signature - HMAC-SHA256 of header + payload, made with our secret key
//               (jwt_secret from config.ini).
//
// Header and payload are only Base64 encoded, NOT encrypted - anybody can
// read them. But nobody can CHANGE them: if someone edits the role from
// "Viewer" to "Admin", the signature no longer matches, and without the
// secret key they cannot make a new valid signature. That is why the
// signature stops tampering.
//
// In this desktop app we create and check the token in the same program.
// In a client/server version, the SERVER would create the token at login
// and check it on every request; the client would only carry it.
//
// Passwords: we store SHA-256(salt + password) with a random 16-byte salt
// per user. The salt makes equal passwords produce different hashes.
// NOTE: real production systems should use a slow password hash such as
// bcrypt or Argon2, which makes guessing passwords much harder.
// =====================================================================
#include "auth.h"

#include <chrono>
#include <cstdlib>
#include <openssl/evp.h>
#include <openssl/rand.h>

// jwt-cpp is a header-only library; with Visual Studio we hide its internal
// compiler warnings (#pragma warning only exists in MSVC, so GCC skips it).
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#include <jwt-cpp/jwt.h>
#ifdef _MSC_VER
#pragma warning(pop)
#endif

// Turns raw bytes into hexadecimal text (each byte becomes two characters).
// bytes: pointer to the data, count: number of bytes. Returns the hex text.
static std::string toHex(const unsigned char* bytes, unsigned int count) {
    const char* digits = "0123456789abcdef";
    std::string hex;
    for (unsigned int i = 0; i < count; i++) {
        hex += digits[bytes[i] >> 4];    // high half of the byte
        hex += digits[bytes[i] & 0x0F];  // low half of the byte
    }
    return hex;
}

// Creates a new random salt: 16 random bytes from OpenSSL as 32 hex characters.
// Returns "" if the random generator failed.
std::string generateSalt() {
    unsigned char bytes[16];
    if (RAND_bytes(bytes, sizeof(bytes)) != 1) {
        return "";
    }
    return toHex(bytes, sizeof(bytes));
}

// Hashes a password with its salt: SHA-256(salt + password).
// Returns 64 hex characters.
std::string hashPassword(const std::string& password, const std::string& salt) {
    std::string input = salt + password;
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digestLength = 0;
    // EVP_Digest runs the whole SHA-256 calculation in one call.
    EVP_Digest(input.data(), input.size(), digest, &digestLength, EVP_sha256(), nullptr);
    return toHex(digest, digestLength);
}

// Username rule: 4-20 characters, only letters, digits and underscore.
// Returns true when the username follows the rule.
bool isUsernameValid(const std::string& username) {
    if (username.size() < 4 || username.size() > 20) {
        return false;
    }
    for (char c : username) {
        bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
        if (!ok) {
            return false;
        }
    }
    return true;
}

// Password rule: at least 8 characters with at least one letter and one number.
// Returns true when the password is strong enough.
bool isPasswordStrong(const std::string& password) {
    bool hasLetter = false;
    bool hasDigit = false;
    for (char c : password) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) hasLetter = true;
        if (c >= '0' && c <= '9') hasDigit = true;
    }
    return password.size() >= 8 && password.size() <= 64 && hasLetter && hasDigit;
}

// Counts the rows in the users table. Returns the count, or -1 on a database error.
int countUsers(AppState& state) {
    std::string value;
    if (!state.db.queryValue("SELECT COUNT(*) FROM users", {}, value)) {
        return -1;
    }
    return std::atoi(value.c_str());
}

// Creates a user with a new salt and hashed password.
// Returns true on success. On failure, state.db.getLastErrorCode() == 1062 means "username taken".
bool createUserAccount(AppState& state, const std::string& fullName, const std::string& username,
                       const std::string& password, const std::string& role, bool isActive) {
    std::string salt = generateSalt();
    if (salt.empty()) {
        return false;
    }
    std::string hash = hashPassword(password, salt);
    // Prepared statement: the typed values are sent separately, preventing SQL injection.
    return state.db.execute(
        "INSERT INTO users (full_name, username, password_hash, salt, role, is_active, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, NOW())",
        {fullName, username, hash, salt, role, isActive ? "1" : "0"});
}

// Gives a user a new password (with a brand-new salt). Returns true on success.
bool resetUserPassword(AppState& state, int userId, const std::string& newPassword) {
    std::string salt = generateSalt();
    if (salt.empty()) {
        return false;
    }
    std::string hash = hashPassword(newPassword, salt);
    // Prepared statement prevents SQL injection.
    return state.db.execute("UPDATE users SET password_hash = ?, salt = ? WHERE id = ?",
                            {hash, salt, std::to_string(userId)});
}

// Checks a username and password. On success fills the session in state
// (user id, name, role, JWT token) and logs "Login".
// Returns LOGIN_OK, LOGIN_FAILED (wrong name/password or inactive) or LOGIN_DB_ERROR.
int loginUser(AppState& state, const std::string& username, const std::string& password) {
    std::vector<DbRow> rows;
    // Prepared statement: the username is never pasted into the SQL (prevents SQL injection).
    bool ok = state.db.query(
        "SELECT id, full_name, role, password_hash, salt, is_active FROM users WHERE username = ?",
        {username}, rows);
    if (!ok) {
        return LOGIN_DB_ERROR;
    }
    if (rows.empty()) {
        logActivity(state, "Login Failed", "Unknown username: " + username);
        return LOGIN_FAILED;
    }
    DbRow& user = rows[0];
    // Hash what was typed with the stored salt, then compare with the stored hash.
    if (hashPassword(password, user[4]) != user[3]) {
        logActivity(state, "Login Failed", "Wrong password for: " + username);
        return LOGIN_FAILED;
    }
    if (user[5] != "1") {
        logActivity(state, "Login Failed", "Inactive account: " + username);
        return LOGIN_FAILED;
    }
    state.userId = std::atoi(user[0].c_str());
    state.fullName = user[1];
    state.role = user[2];
    state.username = username;
    state.sessionExpired = false;
    state.token = createToken(state, state.userId, state.fullName, state.role);
    logActivity(state, "Login", state.fullName + " logged in as " + state.role);
    return LOGIN_OK;
}

// Creates a signed JWT (HS256) for the logged-in user.
// userId, name, role: the claims to put inside. Returns the token text.
std::string createToken(AppState& state, int userId, const std::string& name, const std::string& role) {
    std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
    std::chrono::system_clock::time_point expires = now + std::chrono::minutes(state.config.tokenMinutes);
    return jwt::create()
        .set_type("JWT")
        .set_issuer("MonitorEveryPart")                       // iss
        .set_subject(std::to_string(userId))                  // sub = user id
        .set_payload_claim("name", jwt::claim(name))          // name
        .set_payload_claim("role", jwt::claim(role))          // role
        .set_issued_at(now)                                   // iat
        .set_expires_at(expires)                              // exp
        .sign(jwt::algorithm::hs256{state.config.jwtSecret}); // signature with our secret
}

// Checks the stored token: signature, issuer and expiry time.
// roleOut: receives the role claim, expiredOut: set to true when the token is too old.
// Returns true when the token is valid.
bool verifyToken(AppState& state, std::string& roleOut, bool& expiredOut) {
    expiredOut = false;
    if (state.token.empty()) {
        return false;
    }
    try {
        // decode() splits the token into header / payload / signature and reads the JSON.
        jwt::decoded_jwt<jwt::traits::kazuho_picojson> decoded = jwt::decode(state.token);
        // verify() recalculates the signature with our secret and checks iss and exp.
        // If anything is wrong it throws an exception.
        jwt::verify()
            .allow_algorithm(jwt::algorithm::hs256{state.config.jwtSecret})
            .with_issuer("MonitorEveryPart")
            .verify(decoded);
        roleOut = decoded.get_payload_claim("role").as_string();
        return true;
    } catch (const std::exception& error) {
        std::string text = std::string("[MonitorEveryPart] Token check failed: ") + error.what() + "\n";
        OutputDebugStringA(text.c_str());
        expiredOut = true;  // any invalid token ends the session
        return false;
    }
}

// The permission check. Call it before EVERY protected action.
// allowedRoles: e.g. {"Admin", "Operator"}.
// Returns true when the token is valid and the role is allowed.
// If the token has expired it shows a message and logs the user out.
bool requireRole(AppState& state, const std::vector<std::string>& allowedRoles) {
    if (state.sessionExpired) {
        return false;  // a "session expired" message is already on its way
    }
    std::string role;
    bool expired = false;
    if (!verifyToken(state, role, expired)) {
        state.sessionExpired = true;
        MessageBoxW(GetActiveWindow(), L"Session expired, please log in again", L"MonitorEveryPart",
                    MB_OK | MB_ICONWARNING);
        // Post (not call) the logout so the current click handler can finish first.
        if (state.hMainWindow != nullptr) {
            PostMessageW(state.hMainWindow, WM_APP_LOGOUT, 0, 0);
        }
        return false;
    }
    for (const std::string& allowed : allowedRoles) {
        if (allowed == role) {
            return true;
        }
    }
    MessageBoxW(GetActiveWindow(), L"You do not have permission for this action.", L"MonitorEveryPart",
                MB_OK | MB_ICONWARNING);
    return false;
}

// Quick role check used only to hide or disable buttons (no messages).
// Returns true when the current role is in the list.
bool currentRoleIs(AppState& state, const std::vector<std::string>& roles) {
    for (const std::string& role : roles) {
        if (role == state.role) {
            return true;
        }
    }
    return false;
}

// Forgets the logged-in user and the token (used by logout).
void clearSession(AppState& state) {
    state.token.clear();
    state.userId = 0;
    state.fullName.clear();
    state.username.clear();
    state.role.clear();
    state.report = ReportResult();
    state.simulationRunning = false;
}

// Writes one row to activity_log. A logging failure is only written to the
// debugger output, so it never interrupts the user.
// action: short name like "Create Unit", details: a readable description.
void logActivity(AppState& state, const std::string& action, const std::string& details) {
    // user_id is NULL when nobody is logged in (for example a failed login).
    std::string userId = state.userId > 0 ? std::to_string(state.userId) : "";
    std::string shortDetails = details.size() > 250 ? details.substr(0, 250) : details;
    // Prepared statement prevents SQL injection (details can contain typed text).
    bool ok = state.db.execute(
        "INSERT INTO activity_log (user_id, action, details, created_at) VALUES (NULLIF(?, ''), ?, ?, NOW())",
        {userId, action, shortDetails});
    if (!ok) {
        OutputDebugStringA("[MonitorEveryPart] Could not write to activity_log\n");
    }
}
