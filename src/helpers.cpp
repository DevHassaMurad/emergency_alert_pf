// =====================================================================
// helpers.cpp
// Implementation of the small helper functions declared in helpers.h:
// text conversion, config.ini reading, checks, message boxes, fonts and
// the shared panel helpers. Control helpers are in helpers_controls.cpp.
// =====================================================================
#include "helpers.h"
#include "app_state.h"
#include "../resources/resource.h"

#include <commctrl.h>
#include <fstream>
#include <cstdio>
#include <cstdlib>

// Converts UTF-8 text (std::string) to UTF-16 text (std::wstring) for Win32 "W" functions.
// text: the UTF-8 string. Returns the wide string.
std::wstring toWide(const std::string& text) {
    if (text.empty()) {
        return L"";
    }
    // First call asks how many wide characters we need, second call converts.
    int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0);
    std::wstring result(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), (int)text.size(), &result[0], size);
    return result;
}

// Converts UTF-16 text from Win32 back to a UTF-8 std::string.
// text: the wide string. Returns the UTF-8 string.
std::string toNarrow(const std::wstring& text) {
    if (text.empty()) {
        return "";
    }
    int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), &result[0], size, nullptr, nullptr);
    return result;
}

// Returns the folder that contains MonitorEveryPart.exe (without a trailing backslash).
std::string getExeFolder() {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    std::string fullPath = toNarrow(path);
    size_t lastSlash = fullPath.find_last_of("\\/");
    if (lastSlash == std::string::npos) {
        return ".";
    }
    return fullPath.substr(0, lastSlash);
}

// Reads config.ini (lines like key=value). Lines starting with # or ; are comments.
// path: full path of the file, config: filled with the values,
// errorText: set to a friendly message when something is wrong.
// Returns true when the file was read and all required keys are present.
bool readConfigFile(const std::string& path, AppConfig& config, std::string& errorText) {
    std::ifstream file(toWide(path).c_str());  // wide path, so folders with any characters work
    if (!file.is_open()) {
        errorText = "config.ini was not found next to MonitorEveryPart.exe.\n"
                    "Copy config.ini.example to config.ini and fill in your settings.";
        return false;
    }
    std::string line;
    while (std::getline(file, line)) {
        line = trimText(line);
        if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') {
            continue;
        }
        size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        std::string key = trimText(line.substr(0, equals));
        std::string value = trimText(line.substr(equals + 1));
        if (key == "db_host") config.dbHost = value;
        else if (key == "db_port") parseWholeNumber(value, config.dbPort);
        else if (key == "db_user") config.dbUser = value;
        else if (key == "db_password") config.dbPassword = value;
        else if (key == "db_name") config.dbName = value;
        else if (key == "jwt_secret") config.jwtSecret = value;
        else if (key == "token_minutes") parseWholeNumber(value, config.tokenMinutes);
    }
    if (config.dbHost.empty() || config.dbUser.empty() || config.dbName.empty()) {
        errorText = "config.ini must contain db_host, db_user and db_name.";
        return false;
    }
    if (config.tokenMinutes <= 0) {
        config.tokenMinutes = 60;
    }
    return true;
}


// Writes config.ini (used by the Database Connection window).
// path: full file path, config: the values to save. Returns true on success.
// The file holds the database password and the JWT secret, so it is never
// shown in the app, never logged and never committed to git.
bool writeConfigFile(const std::string& path, const AppConfig& config) {
    // std::ios::trunc: replace the old file completely
    std::ofstream file(toWide(path).c_str(), std::ios::out | std::ios::trunc);
    if (!file.is_open()) {
        return false;
    }
    file << "# MonitorEveryPart settings - written by the Database Connection window.\n"
         << "# Keep this file private: it contains your database password.\n\n"
         << "db_host=" << config.dbHost << "\n"
         << "db_port=" << config.dbPort << "\n"
         << "db_user=" << config.dbUser << "\n"
         << "db_password=" << config.dbPassword << "\n"
         << "db_name=" << config.dbName << "\n\n"
         << "# Secret key that signs login tokens (JWT). Created automatically.\n"
         << "jwt_secret=" << config.jwtSecret << "\n"
         << "token_minutes=" << config.tokenMinutes << "\n";
    return file.good();
}

// Returns true when a file exists. path: full file path.
bool fileExists(const std::string& path) {
    DWORD attributes = GetFileAttributesW(toWide(path).c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}
// Removes spaces, tabs and line breaks from both ends of the text. Returns the trimmed text.
std::string trimText(const std::string& text) {
    const char* spaces = " \t\r\n";
    size_t start = text.find_first_not_of(spaces);
    if (start == std::string::npos) {
        return "";
    }
    size_t end = text.find_last_not_of(spaces);
    return text.substr(start, end - start + 1);
}

// Returns true when text is not empty and every character is 0-9.
bool isDigitsOnly(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    for (char c : text) {
        if (c < '0' || c > '9') {
            return false;
        }
    }
    return true;
}

// Returns true when text only has letters, digits and '-' (used for codes like AMB-01).
bool isCodeText(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    for (char c : text) {
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

// Turns text like "55" into an int. value: receives the number.
// Returns false when the text is not a whole number.
bool parseWholeNumber(const std::string& text, int& value) {
    std::string clean = trimText(text);
    if (!isDigitsOnly(clean) || clean.size() > 9) {
        return false;
    }
    value = std::atoi(clean.c_str());
    return true;
}

// Turns text like "62.5" into a double. value: receives the number.
// Returns false when the text is not a valid number.
bool parseDecimal(const std::string& text, double& value) {
    std::string clean = trimText(text);
    if (clean.empty()) {
        return false;
    }
    char* end = nullptr;
    value = std::strtod(clean.c_str(), &end);
    return *end == '\0';  // the whole text must have been used
}

// Formats a number with a fixed count of decimals, e.g. 62.456 -> "62.5". Returns the text.
std::string formatDecimal(double value, int decimals) {
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%.*f", decimals, value);
    return buffer;
}

// Returns the current local date and time for the header clock, e.g. "Thu 10 Dec 2026  14:05:33".
std::string currentClockText() {
    SYSTEMTIME now;
    GetLocalTime(&now);
    const char* days[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
    const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char buffer[64];
    snprintf(buffer, sizeof(buffer), "%s %02d %s %04d  %02d:%02d:%02d",
             days[now.wDayOfWeek], now.wDay, months[now.wMonth - 1], now.wYear,
             now.wHour, now.wMinute, now.wSecond);
    return buffer;
}

// Returns true between 22:00 and 06:00, when the (lower) night noise limits apply.
bool isNightTime() {
    SYSTEMTIME now;
    GetLocalTime(&now);
    return now.wHour >= 22 || now.wHour < 6;
}

// Shows an error message box. owner: parent window, text: the message.
void showError(HWND owner, const std::string& text) {
    MessageBoxW(owner, toWide(text).c_str(), L"MonitorEveryPart", MB_OK | MB_ICONERROR);
}

// Tells the user that something worked ("Unit saved.").
// Inside the main window this is a green toast that fades away by itself;
// before login (no main window yet) it is a normal message box.
// owner: parent window for the message box, text: the message.
void showInfo(HWND owner, const std::string& text) {
    if (appState.hMainWindow != nullptr && IsWindowVisible(appState.hMainWindow)) {
        showToast(TOAST_SUCCESS, "Done", text);
        return;
    }
    MessageBoxW(owner, toWide(text).c_str(), L"MonitorEveryPart", MB_OK | MB_ICONINFORMATION);
}

// Asks a Yes/No question. Returns true when the user clicked Yes.
bool askYesNo(HWND owner, const std::string& text) {
    int answer = MessageBoxW(owner, toWide(text).c_str(), L"MonitorEveryPart", MB_YESNO | MB_ICONQUESTION);
    return answer == IDYES;
}

// Shows a validation message and puts the keyboard focus on the wrong field.
// owner: parent window, field: the input to focus, text: the message.
void showFieldError(HWND owner, HWND field, const std::string& text) {
    MessageBoxW(owner, toWide(text).c_str(), L"Please check the form", MB_OK | MB_ICONWARNING);
    SetFocus(field);
}

// Creates a font. pointSize: size in points, face: font name. Returns the font handle.
static HFONT createAppFont(int pointSize, const wchar_t* face) {
    // Convert points to pixels using the screen's dots-per-inch.
    HDC screen = GetDC(nullptr);
    int height = -MulDiv(pointSize, GetDeviceCaps(screen, LOGPIXELSY), 72);
    ReleaseDC(nullptr, screen);
    return CreateFontW(height, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, face);
}

// Creates all fonts and brushes ONCE at start-up and stores them in appState.
void createFontsAndBrushes() {
    appState.fontBody = createAppFont(10, L"Segoe UI");
    appState.fontSemibold = createAppFont(10, L"Segoe UI Semibold");
    appState.fontTitle = createAppFont(16, L"Segoe UI Semibold");
    appState.fontBig = createAppFont(20, L"Segoe UI Semibold");
    appState.brushBackground = CreateSolidBrush(COLOR_WHITE_BG);
    appState.brushSidebar = CreateSolidBrush(COLOR_SIDEBAR);
    // The logo icon in three sizes, read from the exe (IDI_APP_ICON in app.rc)
    HINSTANCE exe = appState.hInstance;
    appState.iconSmall = (HICON)LoadImageW(exe, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 16, 16, 0);
    appState.iconLarge = (HICON)LoadImageW(exe, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 32, 32, 0);
    appState.iconLogin = (HICON)LoadImageW(exe, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON, 48, 48, 0);
}

// Frees the fonts and brushes when the program ends.
void deleteFontsAndBrushes() {
    DeleteObject(appState.fontBody);
    DeleteObject(appState.fontSemibold);
    DeleteObject(appState.fontTitle);
    DeleteObject(appState.fontBig);
    DeleteObject(appState.brushBackground);
    DeleteObject(appState.brushSidebar);
    DestroyIcon(appState.iconSmall);
    DestroyIcon(appState.iconLarge);
    DestroyIcon(appState.iconLogin);
}

// Creates a hidden child window ("panel") that holds one module.
// parent: main window, className: unique class name, windowProc: the module's WndProc.
// Returns the panel handle.
HWND createPanelWindow(HWND parent, const wchar_t* className, WNDPROC windowProc) {
    WNDCLASSEXW windowClass = {};
    // Register the class only the first time (the user may log in several times).
    if (!GetClassInfoExW(appState.hInstance, className, &windowClass)) {
        windowClass.cbSize = sizeof(windowClass);
        windowClass.lpfnWndProc = windowProc;
        windowClass.hInstance = appState.hInstance;
        windowClass.hCursor = LoadCursor(nullptr, IDC_ARROW);
        windowClass.hbrBackground = appState.brushBackground;
        windowClass.lpszClassName = className;
        RegisterClassExW(&windowClass);
    }
    // WS_EX_CONTROLPARENT lets the Tab key move into the controls of this panel.
    return CreateWindowExW(WS_EX_CONTROLPARENT, className, L"", WS_CHILD | WS_CLIPCHILDREN,
                           0, 0, 100, 100, parent, nullptr, appState.hInstance, nullptr);
}

// Default message handling shared by all panels and small windows.
// It paints every label, edit and button background white so nothing turns grey.
// Parameters are the normal WndProc parameters. Returns the message result.
LRESULT handlePanelDefault(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX: {
        // wParam is the device context the control is about to draw with.
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, COLOR_TEXT);
        SetBkColor(hdc, COLOR_WHITE_BG);
        return (LRESULT)appState.brushBackground;
    }
    case WM_ERASEBKGND: {
        RECT area;
        GetClientRect(window, &area);
        FillRect((HDC)wParam, &area, appState.brushBackground);
        return 1;  // 1 = "background done"
    }
    case WM_DRAWITEM:
        // Our buttons are BS_OWNERDRAW: Windows asks the parent to draw them.
        if (((const DRAWITEMSTRUCT*)lParam)->CtlType == ODT_BUTTON) {
            drawModernButton((const DRAWITEMSTRUCT*)lParam);
            return TRUE;
        }
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

