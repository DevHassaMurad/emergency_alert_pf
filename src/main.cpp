// =====================================================================
// main.cpp
// Program entry point (wWinMain = WinMain for Unicode programs).
//   1. Read config.ini (next to the exe).
//   2. Connect to MySQL and check that the database is up to date.
//      If anything is missing, open Initial Setup (ui_onboarding.cpp)
//      instead of stopping, so a new user can set up
//      everything from inside the app.
//   3. Show the administrator step (empty users table) or the login window.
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

// Reads config.ini from the exe folder into appState.config.
// problem: receives the reason when the settings cannot be used yet.
// Returns true when the settings look complete.
static bool loadSettings(std::string& problem) {
    std::string path = getExeFolder() + "\\config.ini";
    if (!fileExists(path)) {
        problem = "Welcome! Enter the details of your MySQL or XAMPP database,\n"
                  "then click Continue to set up the database.";
        return false;
    }
    std::string errorText;
    if (!readConfigFile(path, appState.config, errorText)) {
        problem = errorText;
        return false;
    }
    // A short secret could be guessed, which would let someone forge tokens.
    if (appState.config.jwtSecret.size() < 32) {
        problem = "The login settings need to be renewed.\nClick Continue to save the connection settings.";
        return false;
    }
    return true;
}

// Opens the administrator step when there are no users, otherwise the login window.
// Returns false (after a message) when the users table cannot be read.
bool showStartWindow() {
    int userCount = countUsers(appState);
    if (userCount < 0) {
        appState.db.reportError(nullptr, "Could not read the users table.");
        return false;
    }
    if (userCount == 0) {
        showSetupWindow();   // first run: no users yet
    } else {
        showLoginWindow();
    }
    return true;
}

// Decides which window to show first: Initial Setup when
// something is not ready yet, otherwise setup or login.
static void openFirstWindow() {
    std::string problem;
    if (!loadSettings(problem)) {
        showOnboardingWindow(problem);
        return;
    }
    AppConfig& config = appState.config;
    if (!appState.db.connect(config.dbHost, config.dbPort, config.dbUser, config.dbPassword, config.dbName)) {
        showOnboardingWindow("Could not connect to the database. MySQL says:\n" + appState.db.getLastErrorText());
        return;
    }
    int version = 0;
    if (!getDatabaseVersion(appState.db, version) || version < getLatestDatabaseVersion()) {
        showOnboardingWindow("The database must be created or updated for this version of the app.\n"
                           "Click Create / Update Database (your data is kept).");
        return;
    }
    if (!showStartWindow()) {
        showOnboardingWindow("The users table could not be read. Check the database settings.");
    }
}

// Windows calls wWinMain when the program starts.
// hInstance: this program's handle. The other parameters are not used.
// Returns the exit code of the program.
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR commandLine, int) {
    appState.hInstance = hInstance;

    // Maintenance is explicit: normal startup never creates a default account.
    if (trimText(toNarrow(commandLine)) == "--seed-admin") {
        std::string message;
        bool ok = loadSettings(message);
        if (ok) {
            const AppConfig& config = appState.config;
            ok = appState.db.connect(config.dbHost, config.dbPort, config.dbUser,
                                     config.dbPassword, config.dbName);
            if (!ok) message = "Could not connect. Complete Database Connection in the app first.";
        }
        if (ok) ok = seedAdminAccount(appState.db, message);
        MessageBoxW(nullptr, toWide(message).c_str(), L"MonitorEveryPart - Admin Seed",
                    MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
        return ok ? 0 : 1;
    }

    // Load the common controls (ListView, date picker) with the modern v6 look.
    INITCOMMONCONTROLSEX controls = {};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_DATE_CLASSES;
    InitCommonControlsEx(&controls);

    // Seed the random numbers used by the noise simulation.
    srand((unsigned int)time(nullptr));

    createFontsAndBrushes();
    openFirstWindow();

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
