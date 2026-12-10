// =====================================================================
// module_users.cpp
// Users module (Admin only): the user creation form.
//  - Create: full name, username (4-20: letters, digits, _), password +
//    confirm (8+ characters, a letter and a number), role, Active.
//  - Update: change full name, role and active status (not the username).
//  - Reset Password: give the selected user the password typed in the form.
//  - Delete: remove a user.
//  - An admin cannot deactivate, demote or delete their own account.
// The list never shows password hashes or salts.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <cstdlib>

// Control IDs (Users uses the 8000s)
#define IDC_USERS_FULLNAME 8001
#define IDC_USERS_USERNAME 8002
#define IDC_USERS_PASSWORD 8003
#define IDC_USERS_CONFIRM  8004
#define IDC_USERS_ROLE     8005
#define IDC_USERS_ACTIVE   8006
#define IDC_USERS_CREATE   8007
#define IDC_USERS_UPDATE   8008
#define IDC_USERS_RESET    8009
#define IDC_USERS_DELETE   8010
#define IDC_USERS_CLEAR    8011
#define IDC_USERS_LIST     8012

// Reloads the users list (no hashes, no salts). panel: the users panel.
static void loadUsersList(HWND panel) {
    std::vector<DbRow> rows;
    if (!appState.db.query("SELECT id, full_name, username, role, IF(is_active = 1, 'Yes', 'No'), "
                           "DATE_FORMAT(created_at, '%Y-%m-%d %H:%i') FROM users ORDER BY username", {}, rows)) {
        appState.db.reportError(panel, "Could not load the users.");
        return;
    }
    HWND list = GetDlgItem(panel, IDC_USERS_LIST);
    ListView_DeleteAllItems(list);
    for (const DbRow& row : rows) {
        addListRow(list, {row[1], row[2], row[3], row[4], row[5]}, std::atoi(row[0].c_str()));
    }
}

// Copies the selected user into the form. The username becomes read-only.
static void fillUserForm(HWND panel) {
    HWND list = GetDlgItem(panel, IDC_USERS_LIST);
    int row = getSelectedRow(list);
    if (row < 0) {
        return;
    }
    setFieldText(panel, IDC_USERS_FULLNAME, getListCell(list, row, 0));
    setFieldText(panel, IDC_USERS_USERNAME, getListCell(list, row, 1));
    SendMessageW(GetDlgItem(panel, IDC_USERS_USERNAME), EM_SETREADONLY, TRUE, 0);
    selectComboByText(GetDlgItem(panel, IDC_USERS_ROLE), getListCell(list, row, 2));
    setChecked(panel, IDC_USERS_ACTIVE, getListCell(list, row, 3) == "Yes");
    setFieldText(panel, IDC_USERS_PASSWORD, "");
    setFieldText(panel, IDC_USERS_CONFIRM, "");
}

// Empties the form, makes the username editable again and removes the selection.
static void clearUserForm(HWND panel) {
    setFieldText(panel, IDC_USERS_FULLNAME, "");
    setFieldText(panel, IDC_USERS_USERNAME, "");
    SendMessageW(GetDlgItem(panel, IDC_USERS_USERNAME), EM_SETREADONLY, FALSE, 0);
    setFieldText(panel, IDC_USERS_PASSWORD, "");
    setFieldText(panel, IDC_USERS_CONFIRM, "");
    selectComboByText(GetDlgItem(panel, IDC_USERS_ROLE), "Operator");
    setChecked(panel, IDC_USERS_ACTIVE, true);
    ListView_SetItemState(GetDlgItem(panel, IDC_USERS_LIST), -1, 0, LVIS_SELECTED);
}

// Checks the password and confirm fields. Returns false (after a message) when wrong.
static bool checkPasswordFields(HWND panel, std::string& password) {
    password = getText(GetDlgItem(panel, IDC_USERS_PASSWORD));
    std::string confirm = getText(GetDlgItem(panel, IDC_USERS_CONFIRM));
    if (!isPasswordStrong(password)) {
        showFieldError(panel, GetDlgItem(panel, IDC_USERS_PASSWORD),
                       "Password must be 8 to 64 characters and contain at least one letter and one number.");
        return false;
    }
    if (password != confirm) {
        showFieldError(panel, GetDlgItem(panel, IDC_USERS_CONFIRM), "The two passwords do not match.");
        return false;
    }
    return true;
}

// Checks the full name field. Returns false (after a message) when wrong.
static bool checkFullName(HWND panel, const std::string& fullName) {
    if (fullName.size() < 2 || fullName.size() > 100) {
        showFieldError(panel, GetDlgItem(panel, IDC_USERS_FULLNAME), "Full name must be 2 to 100 characters.");
        return false;
    }
    return true;
}

// Creates a new user from the form (Create User button).
static void createUserFromForm(HWND panel) {
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string fullName = getFieldText(panel, IDC_USERS_FULLNAME);
    std::string username = getFieldText(panel, IDC_USERS_USERNAME);
    std::string role = getComboText(GetDlgItem(panel, IDC_USERS_ROLE));
    bool isActive = isChecked(panel, IDC_USERS_ACTIVE);
    std::string password;
    if (!checkFullName(panel, fullName)) {
        return;
    }
    if (!isUsernameValid(username)) {
        showFieldError(panel, GetDlgItem(panel, IDC_USERS_USERNAME),
                       "Username must be 4 to 20 characters: letters, digits or _ only.");
        return;
    }
    if (!checkPasswordFields(panel, password)) {
        return;
    }
    if (!createUserAccount(appState, fullName, username, password, role, isActive)) {
        if (appState.db.getLastErrorCode() == 1062) {  // duplicate username
            showFieldError(panel, GetDlgItem(panel, IDC_USERS_USERNAME), "This username is already taken.");
        } else {
            appState.db.reportError(panel, "Could not create the user.");
        }
        return;
    }
    logActivity(appState, "Create User", "User '" + username + "' created as " + role);
    showInfo(panel, "User " + username + " was created.");
    clearUserForm(panel);
    loadUsersList(panel);
}

// Updates full name, role and active status of the selected user.
static void updateSelectedUser(HWND panel) {
    int userId = getSelectedId(GetDlgItem(panel, IDC_USERS_LIST));
    if (userId == 0) {
        showError(panel, "Please select a user in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string fullName = getFieldText(panel, IDC_USERS_FULLNAME);
    std::string username = getFieldText(panel, IDC_USERS_USERNAME);
    std::string role = getComboText(GetDlgItem(panel, IDC_USERS_ROLE));
    bool isActive = isChecked(panel, IDC_USERS_ACTIVE);
    if (!checkFullName(panel, fullName)) {
        return;
    }
    // Protect the admin from locking themselves out.
    if (userId == appState.userId && (!isActive || role != "Admin")) {
        showError(panel, "You cannot deactivate your own account or remove your own Admin role.");
        return;
    }
    // Prepared statement prevents SQL injection.
    if (!appState.db.execute("UPDATE users SET full_name = ?, role = ?, is_active = ? WHERE id = ?",
                             {fullName, role, isActive ? "1" : "0", std::to_string(userId)})) {
        appState.db.reportError(panel, "Could not update the user.");
        return;
    }
    logActivity(appState, "Update User", "User '" + username + "' updated: " + role +
                (isActive ? ", active" : ", inactive"));
    showInfo(panel, "User updated.");
    clearUserForm(panel);
    loadUsersList(panel);
}

// Gives the selected user the password typed in the Password fields.
static void resetSelectedPassword(HWND panel) {
    int userId = getSelectedId(GetDlgItem(panel, IDC_USERS_LIST));
    if (userId == 0) {
        showError(panel, "Please select a user in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    std::string username = getFieldText(panel, IDC_USERS_USERNAME);
    std::string password;
    if (!checkPasswordFields(panel, password)) {
        return;
    }
    if (!askYesNo(panel, "Reset the password of user '" + username + "'?")) {
        return;
    }
    if (!resetUserPassword(appState, userId, password)) {
        appState.db.reportError(panel, "Could not reset the password.");
        return;
    }
    logActivity(appState, "Update User", "Password reset for '" + username + "'");
    showInfo(panel, "Password changed for " + username + ".");
    clearUserForm(panel);
}

// Deletes the selected user (never your own account).
static void deleteSelectedUser(HWND panel) {
    int userId = getSelectedId(GetDlgItem(panel, IDC_USERS_LIST));
    if (userId == 0) {
        showError(panel, "Please select a user in the list first.");
        return;
    }
    if (!requireRole(appState, {"Admin"})) {
        return;
    }
    if (userId == appState.userId) {
        showError(panel, "You cannot delete your own account.");
        return;
    }
    std::string username = getFieldText(panel, IDC_USERS_USERNAME);
    if (!askYesNo(panel, "Delete user '" + username + "'?\nTheir log entries are kept without a name.")) {
        return;
    }
    if (!appState.db.execute("DELETE FROM users WHERE id = ?", {std::to_string(userId)})) {
        appState.db.reportError(panel, "Could not delete the user.");
        return;
    }
    logActivity(appState, "Delete User", "User '" + username + "' deleted");
    showInfo(panel, "User deleted.");
    clearUserForm(panel);
    loadUsersList(panel);
}

// Window procedure of the users panel.
static LRESULT CALLBACK usersPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDC_USERS_CREATE: createUserFromForm(panel); break;
        case IDC_USERS_UPDATE: updateSelectedUser(panel); break;
        case IDC_USERS_RESET:  resetSelectedPassword(panel); break;
        case IDC_USERS_DELETE: deleteSelectedUser(panel); break;
        case IDC_USERS_CLEAR:  clearUserForm(panel); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR* header = (NMHDR*)lParam;
        if (header->idFrom == IDC_USERS_LIST && header->code == LVN_ITEMCHANGED &&
            (((NMLISTVIEW*)lParam)->uNewState & LVIS_SELECTED)) {
            fillUserForm(panel);
        }
        return 0;
    }
    case WM_SIZE:
        MoveWindow(GetDlgItem(panel, IDC_USERS_LIST), LAYOUT_LIST_X, LAYOUT_TOP_Y,
                   LOWORD(lParam) - LAYOUT_LIST_X - LAYOUT_MARGIN, HIWORD(lParam) - LAYOUT_TOP_Y - 20, TRUE);
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Creates the users panel. parent: the main window. Returns the panel handle.
HWND createUsersPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPUsersPanel", usersPanelProc);
    int x = LAYOUT_MARGIN;
    int w = LAYOUT_FORM_WIDTH;
    int y = LAYOUT_TOP_Y;
    makeTitle(panel, "Users", x, LAYOUT_TITLE_Y, 400);
    makeLabel(panel, "Full name", x, y, w, 20);
    makeEdit(panel, IDC_USERS_FULLNAME, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Username (4-20: letters, digits, _)", x, y, w, 20);
    makeEdit(panel, IDC_USERS_USERNAME, x, y + 20, w, 26, 0);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Password (8+, a letter and a number)", x, y, w, 20);
    makeEdit(panel, IDC_USERS_PASSWORD, x, y + 20, w, 26, ES_PASSWORD);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Confirm password", x, y, w, 20);
    makeEdit(panel, IDC_USERS_CONFIRM, x, y + 20, w, 26, ES_PASSWORD);
    y += LAYOUT_FIELD_GAP;
    makeLabel(panel, "Role", x, y, w, 20);
    addComboItems(makeCombo(panel, IDC_USERS_ROLE, x, y + 20, w), {"Admin", "Operator", "Viewer"});
    y += LAYOUT_FIELD_GAP;
    makeCheckbox(panel, IDC_USERS_ACTIVE, "Active (can log in)", x, y + 2, w);
    y += 38;
    makeButton(panel, IDC_USERS_CREATE, "Create User", x, y, 116, 32);
    makeButton(panel, IDC_USERS_UPDATE, "Update", x + 124, y, 116, 32);
    makeButton(panel, IDC_USERS_RESET, "Reset Password", x, y + 40, 116, 32);
    makeButton(panel, IDC_USERS_DELETE, "Delete", x + 124, y + 40, 116, 32);
    makeButton(panel, IDC_USERS_CLEAR, "Clear", x, y + 80, 240, 32);

    HWND list = makeListView(panel, IDC_USERS_LIST, LAYOUT_LIST_X, LAYOUT_TOP_Y, 600, 400);
    addListColumn(list, 0, "Full Name", 170);
    addListColumn(list, 1, "Username", 120);
    addListColumn(list, 2, "Role", 90);
    addListColumn(list, 3, "Active", 60);
    addListColumn(list, 4, "Created", 140);
    clearUserForm(panel);
    return panel;
}

// Called when the admin opens Users.
void showUsersPanel() {
    loadUsersList(appState.panels[MODULE_USERS]);
}
