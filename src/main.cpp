// =====================================================================
// main.cpp
// Program entry point (wWinMain = WinMain for Unicode programs).
//   1. Read config.ini and check the JWT secret.
//   2. Connect to MySQL.
//   3. Show "Create First Admin" (empty users table) or the login window.
//   4. Run the message loop until the program quits.
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <commctrl.h>
#include <ctime>
#include <cstdlib>

// The single shared AppState object (declared "extern" in app_state.h).
AppState appState;

// Reads config.ini from the exe folder and checks the JWT secret.
// Returns true when the settings can be used.
static bool loadSettings() {
    std::string errorText;
    std::string path = getExeFolder() + "\\config.ini";
    if (!readConfigFile(path, appState.config, errorText)) {
        showError(nullptr, errorText);
        return false;
    }
    // A short secret could be guessed, which would let someone forge tokens.
    if (appState.config.jwtSecret.size() < 32) {
        showError(nullptr, "jwt_secret in config.ini is missing or shorter than 32 characters.\n"
                           "Please put a long random secret in config.ini.");
        return false;
    }
    return true;
}

// Connects to MySQL with the settings from config.ini.
// Returns true when connected.
static bool connectToDatabase() {
    AppConfig& config = appState.config;
    if (!appState.db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, config.dbName)) {
        appState.db.reportError(nullptr,
            "Could not connect to the MySQL database.\n\n"
            "Please check that the MySQL server is running and that\n"
            "db_host, db_port, db_user, db_password and db_name in config.ini are correct.");
        return false;
    }
    return true;
}

// Windows calls wWinMain when the program starts.
// hInstance: this program's handle. The other parameters are not used.
// Returns the exit code of the program.
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    appState.hInstance = hInstance;

    // Load the common controls (ListView, date picker) with the modern v6 look.
    INITCOMMONCONTROLSEX controls = {};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_DATE_CLASSES;
    InitCommonControlsEx(&controls);

    // Seed the random numbers used by the noise simulation.
    srand((unsigned int)time(nullptr));

    if (!loadSettings() || !connectToDatabase()) {
        return 1;
    }
    createFontsAndBrushes();

    int userCount = countUsers(appState);
    if (userCount < 0) {
        appState.db.reportError(nullptr, "Could not read the users table. Did you run database\\schema.sql?");
        deleteFontsAndBrushes();
        return 1;
    }
    if (userCount == 0) {
        showSetupWindow();   // first run: no users yet
    } else {
        showLoginWindow();
    }

    // The message loop: take each message (click, key, timer...) from the
    // queue and hand it to the right window procedure.
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        // IsDialogMessage gives us Tab / Shift+Tab between controls and Enter = OK.
        HWND active = GetActiveWindow();
        if (active != nullptr && IsDialogMessageW(active, &message)) {
            continue;
        }
        TranslateMessage(&message);  // turns key presses into characters
        DispatchMessageW(&message);  // calls the WndProc of the target window
    }

    appState.db.disconnect();
    deleteFontsAndBrushes();
    return (int)message.wParam;
}
