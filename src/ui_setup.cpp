// ui_setup.cpp
// Step two of initial setup: create a personal first admin, explicitly use the
// demo seed, or continue with an existing administrator without changing accounts.
#include "modules.h"
#include "auth.h"

#define IDC_SETUP_FULLNAME 301
#define IDC_SETUP_USERNAME 302
#define IDC_SETUP_PASSWORD 303
#define IDC_SETUP_CONFIRM  304
#define IDC_SETUP_INFO     305
#define IDC_SETUP_DEMO     306
#define IDC_SETUP_LABEL_FIRST 320
#define IDC_SETUP_DEMO_HINT 324

// Updates the account step after selecting a database or creating an admin.
// Existing accounts hide all account-creation controls.
void refreshInitialAccountPanel(HWND panel) {
    int status = getInitialAccountStatus(appState.db);
    bool empty = status == INITIAL_ACCOUNT_EMPTY;
    for (int i = 0; i < 4; i++) {
        ShowWindow(GetDlgItem(panel, IDC_SETUP_FULLNAME + i), empty ? SW_SHOW : SW_HIDE);
        ShowWindow(GetDlgItem(panel, IDC_SETUP_LABEL_FIRST + i), empty ? SW_SHOW : SW_HIDE);
    }
    ShowWindow(GetDlgItem(panel, IDC_SETUP_DEMO), empty ? SW_SHOW : SW_HIDE);
    ShowWindow(GetDlgItem(panel, IDC_SETUP_DEMO_HINT), empty ? SW_SHOW : SW_HIDE);
    std::string message = "Create your administrator account below, or choose the demo administrator.";
    if (status == INITIAL_ACCOUNT_READY) {
        message = "An active administrator already exists. Click Continue to use your existing account. "
                  "Accounts and passwords are kept.";
    } else if (status == INITIAL_ACCOUNT_LOCKED) {
        message = "Accounts already exist, but no active administrator is available. "
                  "Ask the database owner to restore administrator access before continuing.";
    } else if (status == INITIAL_ACCOUNT_ERROR) {
        message = "Could not check accounts. Go Back and check your database connection.";
    }
    setFieldText(panel, IDC_SETUP_INFO, message);
    setFieldText(panel, IDC_SETUP_PASSWORD, "");
    setFieldText(panel, IDC_SETUP_CONFIRM, "");
}

// Saves a custom first administrator or accepts an existing one.
// Returns true when step three can open; false keeps the user on this form.
bool finishInitialAccountStep(HWND panel) {
    int status = getInitialAccountStatus(appState.db);
    if (status == INITIAL_ACCOUNT_READY) return true;
    if (status != INITIAL_ACCOUNT_EMPTY) {
        showError(panel, status == INITIAL_ACCOUNT_ERROR ? "Could not check accounts. Please check your connection."
                     : "An existing administrator must be restored before you can continue.");
        refreshInitialAccountPanel(panel);
        return false;
    }
    std::string fullName = getFieldText(panel, IDC_SETUP_FULLNAME);
    std::string username = getFieldText(panel, IDC_SETUP_USERNAME);
    std::string password = getText(GetDlgItem(panel, IDC_SETUP_PASSWORD));
    std::string confirm = getText(GetDlgItem(panel, IDC_SETUP_CONFIRM));
    std::string message;
    int invalidField = validateInitialAdministrator(fullName, username, password, confirm, message);
    if (invalidField != 0) {
        showFieldError(panel, GetDlgItem(panel, IDC_SETUP_FULLNAME + invalidField - 1), message);
        return false;
    }
    if (!createInitialAdministrator(appState, fullName, username, password, confirm, message)) {
        showError(panel, message);
        return false;
    }
    appState.onboardingUsername = username;
    refreshInitialAccountPanel(panel);
    return true;
}

// Handles the explicit demo option only on an empty database.
static LRESULT CALLBACK initialAccountPanelProc(HWND panel, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_COMMAND && LOWORD(wParam) == IDC_SETUP_DEMO) {
        std::string result;
        if (seedInitialAdministrator(appState.db, result)) {
            appState.onboardingUsername = "admin@gmail.com";
            refreshInitialAccountPanel(panel);
            showOnboardingStep(3);
        } else {
            showError(panel, result);
            refreshInitialAccountPanel(panel);
        }
        return 0;
    }
    return handlePanelDefault(panel, message, wParam, lParam);
}

// Builds the administrator form inside the wizard. parent is its top-level window.
HWND createInitialAccountPanel(HWND parent) {
    HWND panel = createPanelWindow(parent, L"MEPInitialAccountPanel", initialAccountPanelProc);
    makeTitle(panel, "Administrator Account", 40, 22, 440);
    HWND info = makeLabel(panel, "", 40, 62, 440, 68);
    SetWindowLongPtrW(info, GWLP_ID, IDC_SETUP_INFO);
    const std::vector<std::string> labels = {"Full name", "Username (4-20 letters, digits or _)",
        "Password (8-64 characters, a letter and a number)", "Confirm password"};
    for (int i = 0; i < 4; i++) {
        int y = 140 + i * 56;
        HWND label = makeLabel(panel, labels[i], 40, y, 440, 20);
        SetWindowLongPtrW(label, GWLP_ID, IDC_SETUP_LABEL_FIRST + i);
        makeEdit(panel, IDC_SETUP_FULLNAME + i, 40, y + 22, 440, 28, i >= 2 ? ES_PASSWORD : 0);
    }
    makeButton(panel, IDC_SETUP_DEMO, "Use demo admin (admin@gmail.com)", 40, 386, 440, 34);
    HWND hint = makeLabel(panel, "The demo option uses the password supplied for this project.", 40, 430, 440, 32);
    SetWindowLongPtrW(hint, GWLP_ID, IDC_SETUP_DEMO_HINT);
    return panel;
}

// Opens the account step when a configured database has no users yet.
void showSetupWindow() {
    showOnboardingWindow("", 2);
}
