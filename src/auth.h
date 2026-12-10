// =====================================================================
// auth.h
// Everything about users and security:
//   - password hashing (SHA-256 + salt)
//   - username / password rules
//   - creating user accounts and logging in
//   - creating and checking the JWT login token
//   - requireRole(): the permission check before every protected action
//   - logActivity(): writes a row to the activity_log table
// =====================================================================
#pragma once

#include <string>
#include <vector>
#include "app_state.h"

// Results of loginUser()
#define LOGIN_OK       0
#define LOGIN_FAILED   1
#define LOGIN_DB_ERROR 2

// ----- passwords -----
std::string generateSalt();
std::string hashPassword(const std::string& password, const std::string& salt);
bool isUsernameValid(const std::string& username);
bool isPasswordStrong(const std::string& password);

// ----- users -----
int countUsers(AppState& state);
bool createUserAccount(AppState& state, const std::string& fullName, const std::string& username,
                       const std::string& password, const std::string& role, bool isActive);
bool resetUserPassword(AppState& state, int userId, const std::string& newPassword);
int loginUser(AppState& state, const std::string& username, const std::string& password);

// ----- JWT token -----
std::string createToken(AppState& state, int userId, const std::string& name, const std::string& role);
bool verifyToken(AppState& state, std::string& roleOut, bool& expiredOut);

// ----- permissions -----
bool requireRole(AppState& state, const std::vector<std::string>& allowedRoles);
bool currentRoleIs(AppState& state, const std::vector<std::string>& roles);
void clearSession(AppState& state);

// ----- activity log -----
void logActivity(AppState& state, const std::string& action, const std::string& details);
