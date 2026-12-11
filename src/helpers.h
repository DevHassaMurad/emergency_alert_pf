// =====================================================================
// helpers.h
// Small helper functions used everywhere in the app:
//   - converting between std::string (UTF-8) and std::wstring (Win32 "W")
//   - reading config.ini
//   - date / time text
//   - simple input checks (digits, numbers)
//   - message boxes and toasts
//   - creating controls (labels, edits, buttons, combos, lists) with our font
//   - the white-theme colours
// =====================================================================
#pragma once

#include <windows.h>
#include <string>
#include <vector>

// ---------------------------------------------------------------------
// White theme colours. RGB(red, green, blue) builds a Windows colour.
// ---------------------------------------------------------------------
const COLORREF COLOR_WHITE_BG   = RGB(0xFF, 0xFF, 0xFF);  // #FFFFFF background (COLOR_BACKGROUND is taken by windows.h)
const COLORREF COLOR_SIDEBAR    = RGB(0xF4, 0xF6, 0xF8);  // #F4F6F8
const COLORREF COLOR_BORDER     = RGB(0xE2, 0xE6, 0xEA);  // #E2E6EA
const COLORREF COLOR_TEXT       = RGB(0x1F, 0x29, 0x33);  // #1F2933
const COLORREF COLOR_MUTED      = RGB(0x6B, 0x76, 0x80);  // #6B7680
const COLORREF COLOR_RED        = RGB(0xD9, 0x30, 0x25);  // #D93025 accent / emergency
const COLORREF COLOR_GREEN      = RGB(0x1E, 0x8E, 0x3E);  // #1E8E3E
const COLORREF COLOR_AMBER      = RGB(0xE3, 0x74, 0x00);  // #E37400
const COLORREF COLOR_BLUE       = RGB(0x1A, 0x73, 0xE8);  // #1A73E8
const COLORREF COLOR_LIGHT_RED  = RGB(0xFC, 0xE8, 0xE6);  // background of violation rows
const COLORREF COLOR_LIGHT_BLUE = RGB(0xE8, 0xF0, 0xFE);  // background of the active sidebar button

// ---------------------------------------------------------------------
// Standard form layout used by every module panel (in pixels)
// ---------------------------------------------------------------------
const int LAYOUT_MARGIN     = 24;   // space from the panel edge
const int LAYOUT_TITLE_Y    = 16;   // y of the module title
const int LAYOUT_TOP_Y      = 64;   // y where forms and lists start
const int LAYOUT_FORM_WIDTH = 240;  // width of the form column on the left
const int LAYOUT_LIST_X     = 290;  // x where the list starts
const int LAYOUT_FIELD_GAP  = 54;   // vertical distance between two form fields

// ---------------------------------------------------------------------
// Settings read from config.ini
// ---------------------------------------------------------------------
struct AppConfig {
    std::string dbHost;
    int         dbPort = 3306;
    std::string dbUser;
    std::string dbPassword;
    std::string dbName;
    std::string jwtSecret;
    int         tokenMinutes = 60;
};

// ----- text conversion -----
std::wstring toWide(const std::string& text);
std::string toNarrow(const std::wstring& text);

// ----- config and files -----
std::string getExeFolder();
bool readConfigFile(const std::string& path, AppConfig& config, std::string& errorText);
bool writeConfigFile(const std::string& path, const AppConfig& config);
bool fileExists(const std::string& path);

// ----- simple text checks -----
std::string trimText(const std::string& text);
bool isDigitsOnly(const std::string& text);
bool isCodeText(const std::string& text);
bool parseWholeNumber(const std::string& text, int& value);
bool parseDecimal(const std::string& text, double& value);
std::string formatDecimal(double value, int decimals);

// ----- date and time -----
std::string currentClockText();
bool isNightTime();

// ----- message boxes -----
void showError(HWND owner, const std::string& text);
void showInfo(HWND owner, const std::string& text);
bool askYesNo(HWND owner, const std::string& text);
void showFieldError(HWND owner, HWND field, const std::string& text);

// ----- toasts: small messages that fade in and out (ui_toast.cpp) -----
void showToast(int kind, const std::string& title, const std::string& text);

// ----- fonts and brushes (stored in AppState) -----
void createFontsAndBrushes();
void deleteFontsAndBrushes();

// ----- panels (one child window per module) -----
HWND createPanelWindow(HWND parent, const wchar_t* className, WNDPROC windowProc);
LRESULT handlePanelDefault(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

// ----- creating controls -----
HWND makeTitle(HWND parent, const std::string& text, int x, int y, int width);
HWND makeLabel(HWND parent, const std::string& text, int x, int y, int width, int height);
HWND makeEdit(HWND parent, int id, int x, int y, int width, int height, DWORD extraStyle);
HWND makeButton(HWND parent, int id, const std::string& text, int x, int y, int width, int height);
void drawModernButton(const DRAWITEMSTRUCT* item);
HWND makeCombo(HWND parent, int id, int x, int y, int width);
HWND makeCheckbox(HWND parent, int id, const std::string& text, int x, int y, int width);
HWND makeDatePicker(HWND parent, int id, int x, int y, int width);
HWND makeListView(HWND parent, int id, int x, int y, int width, int height);

// ----- reading and writing control values -----
std::string getText(HWND control);
void setText(HWND control, const std::string& text);
std::string getFieldText(HWND panel, int id);
void setFieldText(HWND panel, int id, const std::string& text);
bool isChecked(HWND panel, int id);
void setChecked(HWND panel, int id, bool checked);
void enableControl(HWND panel, int id, bool enabled);
std::string getDateText(HWND panel, int id);
void setDateText(HWND panel, int id, const std::string& dateText);

// ----- combo boxes -----
void addComboItem(HWND combo, const std::string& text, int data);
void addComboItems(HWND combo, const std::vector<std::string>& items);
int getComboData(HWND combo);
std::string getComboText(HWND combo);
void selectComboByText(HWND combo, const std::string& text);
void selectComboByData(HWND combo, int data);

// ----- list views -----
void addListColumn(HWND list, int index, const std::string& title, int width);
int addListRow(HWND list, const std::vector<std::string>& cells, LPARAM rowData);
std::string getListCell(HWND list, int row, int column);
int getSelectedRow(HWND list);
int getSelectedId(HWND list);
