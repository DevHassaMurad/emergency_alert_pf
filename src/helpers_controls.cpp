// =====================================================================
// helpers_controls.cpp
// Short helper functions that create Win32 controls (labels, edits,
// buttons, combo boxes, checkboxes, date pickers, list views) with our
// body font, and that read or change their values.
// (Split from helpers.cpp to keep each file short. Declared in helpers.h.)
// =====================================================================
#include "helpers.h"
#include "app_state.h"

#include <commctrl.h>
#include <cstdio>

// Creates a control and gives it our body font. Used by the make... functions below.
static HWND createControl(DWORD exStyle, const wchar_t* className, const std::string& text, DWORD style,
                          int x, int y, int width, int height, HWND parent, int id) {
    HWND control = CreateWindowExW(exStyle, className, toWide(text).c_str(), WS_CHILD | WS_VISIBLE | style,
                                   x, y, width, height, parent, (HMENU)(INT_PTR)id, appState.hInstance, nullptr);
    SendMessageW(control, WM_SETFONT, (WPARAM)appState.fontBody, TRUE);
    return control;
}

// Creates a big module title (Segoe UI Semibold 16 pt). Returns the label handle.
HWND makeTitle(HWND parent, const std::string& text, int x, int y, int width) {
    HWND title = createControl(0, L"STATIC", text, SS_LEFT, x, y, width, 34, parent, -1);
    SendMessageW(title, WM_SETFONT, (WPARAM)appState.fontTitle, TRUE);
    return title;
}

// Creates a text label. Returns the label handle.
HWND makeLabel(HWND parent, const std::string& text, int x, int y, int width, int height) {
    return createControl(0, L"STATIC", text, SS_LEFT, x, y, width, height, parent, -1);
}

// Creates an edit box. extraStyle: e.g. ES_PASSWORD or ES_MULTILINE (0 for none). Returns the handle.
HWND makeEdit(HWND parent, int id, int x, int y, int width, int height, DWORD extraStyle) {
    // Single-line edits scroll sideways; multi-line edits wrap words and scroll down instead.
    DWORD scrollStyle = (extraStyle & ES_MULTILINE) ? (WS_VSCROLL | ES_AUTOVSCROLL) : ES_AUTOHSCROLL;
    return createControl(WS_EX_CLIENTEDGE, L"EDIT", "", WS_TABSTOP | scrollStyle | extraStyle,
                         x, y, width, height, parent, id);
}

// Creates a push button. Returns the button handle.
HWND makeButton(HWND parent, int id, const std::string& text, int x, int y, int width, int height) {
    return createControl(0, L"BUTTON", text, WS_TABSTOP | BS_PUSHBUTTON, x, y, width, height, parent, id);
}

// Creates a drop-down list (the user can only pick, not type). Returns the combo handle.
HWND makeCombo(HWND parent, int id, int x, int y, int width) {
    // The height (240) is the size of the opened list, not of the closed box.
    return createControl(0, L"COMBOBOX", "", WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
                         x, y, width, 240, parent, id);
}

// Creates a checkbox that ticks itself when clicked. Returns the checkbox handle.
HWND makeCheckbox(HWND parent, int id, const std::string& text, int x, int y, int width) {
    return createControl(0, L"BUTTON", text, WS_TABSTOP | BS_AUTOCHECKBOX, x, y, width, 24, parent, id);
}

// Creates a date picker (short date format). Returns the control handle.
HWND makeDatePicker(HWND parent, int id, int x, int y, int width) {
    return createControl(0, DATETIMEPICK_CLASSW, "", WS_TABSTOP | DTS_SHORTDATEFORMAT,
                         x, y, width, 26, parent, id);
}

// Creates a ListView in report mode with full-row select and grid lines. Returns the list handle.
HWND makeListView(HWND parent, int id, int x, int y, int width, int height) {
    HWND list = createControl(WS_EX_CLIENTEDGE, WC_LISTVIEWW, "",
                              WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                              x, y, width, height, parent, id);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    return list;
}

// Reads the text of any control. Returns it as UTF-8.
std::string getText(HWND control) {
    int length = GetWindowTextLengthW(control);
    std::wstring buffer(length + 1, L'\0');
    GetWindowTextW(control, &buffer[0], length + 1);
    buffer.resize(length);
    return toNarrow(buffer);
}

// Sets the text of any control.
void setText(HWND control, const std::string& text) {
    SetWindowTextW(control, toWide(text).c_str());
}

// Reads the trimmed text of the control with this id inside a panel.
std::string getFieldText(HWND panel, int id) {
    return trimText(getText(GetDlgItem(panel, id)));
}

// Sets the text of the control with this id inside a panel.
void setFieldText(HWND panel, int id, const std::string& text) {
    setText(GetDlgItem(panel, id), text);
}

// Returns true when the checkbox with this id is ticked.
bool isChecked(HWND panel, int id) {
    return SendMessageW(GetDlgItem(panel, id), BM_GETCHECK, 0, 0) == BST_CHECKED;
}

// Ticks or unticks the checkbox with this id.
void setChecked(HWND panel, int id, bool checked) {
    SendMessageW(GetDlgItem(panel, id), BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

// Enables (true) or greys out (false) the control with this id.
void enableControl(HWND panel, int id, bool enabled) {
    EnableWindow(GetDlgItem(panel, id), enabled ? TRUE : FALSE);
}

// Reads a date picker as "YYYY-MM-DD" (the format MySQL expects).
std::string getDateText(HWND panel, int id) {
    SYSTEMTIME date = {};
    DateTime_GetSystemtime(GetDlgItem(panel, id), &date);
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", date.wYear, date.wMonth, date.wDay);
    return buffer;
}

// Sets a date picker from "YYYY-MM-DD". Uses today when the text is not a date.
void setDateText(HWND panel, int id, const std::string& dateText) {
    SYSTEMTIME date = {};
    GetLocalTime(&date);
    int year = 0, month = 0, day = 0;
    if (sscanf(dateText.c_str(), "%d-%d-%d", &year, &month, &day) == 3) {
        date.wYear = (WORD)year;
        date.wMonth = (WORD)month;
        date.wDay = (WORD)day;
    }
    DateTime_SetSystemtime(GetDlgItem(panel, id), GDT_VALID, &date);
}

// Adds one item to a combo box and stores a number (for example a database id) with it.
void addComboItem(HWND combo, const std::string& text, int data) {
    std::wstring wide = toWide(text);
    int index = (int)SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)wide.c_str());
    SendMessageW(combo, CB_SETITEMDATA, index, (LPARAM)data);
}

// Adds a list of fixed text items (ENUM values) to a combo box and selects the first one.
void addComboItems(HWND combo, const std::vector<std::string>& items) {
    for (size_t i = 0; i < items.size(); i++) {
        addComboItem(combo, items[i], (int)i);
    }
    SendMessageW(combo, CB_SETCURSEL, 0, 0);
}

// Returns the number stored with the selected combo item, or -1 when nothing is selected.
int getComboData(HWND combo) {
    int index = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (index == CB_ERR) {
        return -1;
    }
    return (int)SendMessageW(combo, CB_GETITEMDATA, index, 0);
}

// Returns the text of the selected combo item ("" when nothing is selected).
std::string getComboText(HWND combo) {
    int index = (int)SendMessageW(combo, CB_GETCURSEL, 0, 0);
    if (index == CB_ERR) {
        return "";
    }
    int length = (int)SendMessageW(combo, CB_GETLBTEXTLEN, index, 0);
    std::wstring buffer(length + 1, L'\0');
    SendMessageW(combo, CB_GETLBTEXT, index, (LPARAM)&buffer[0]);
    buffer.resize(length);
    return toNarrow(buffer);
}

// Selects the combo item with exactly this text.
void selectComboByText(HWND combo, const std::string& text) {
    std::wstring wide = toWide(text);
    int index = (int)SendMessageW(combo, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)wide.c_str());
    SendMessageW(combo, CB_SETCURSEL, index, 0);
}

// Selects the combo item whose stored number equals data.
void selectComboByData(HWND combo, int data) {
    int count = (int)SendMessageW(combo, CB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        if ((int)SendMessageW(combo, CB_GETITEMDATA, i, 0) == data) {
            SendMessageW(combo, CB_SETCURSEL, i, 0);
            return;
        }
    }
}

// Adds a column to a ListView. index: column number, title: header text, width: pixels.
void addListColumn(HWND list, int index, const std::string& title, int width) {
    std::wstring wide = toWide(title);
    LVCOLUMNW column = {};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    column.pszText = &wide[0];
    column.cx = width;
    column.iSubItem = index;
    ListView_InsertColumn(list, index, &column);
}

// Adds a row at the end of a ListView. cells: one text per column,
// rowData: a hidden number stored with the row (usually the database id).
// Returns the new row index.
int addListRow(HWND list, const std::vector<std::string>& cells, LPARAM rowData) {
    std::wstring firstCell = toWide(cells.empty() ? "" : cells[0]);
    LVITEMW item = {};
    item.mask = LVIF_TEXT | LVIF_PARAM;
    item.iItem = ListView_GetItemCount(list);
    item.pszText = &firstCell[0];
    item.lParam = rowData;
    int row = ListView_InsertItem(list, &item);
    // Columns 1, 2, 3 ... are "sub items" of the row.
    for (size_t column = 1; column < cells.size(); column++) {
        std::wstring text = toWide(cells[column]);
        ListView_SetItemText(list, row, (int)column, &text[0]);
    }
    return row;
}

// Returns the text in one cell of a ListView.
std::string getListCell(HWND list, int row, int column) {
    wchar_t buffer[1024] = {};
    ListView_GetItemText(list, row, column, buffer, 1024);
    return toNarrow(buffer);
}

// Returns the index of the selected row, or -1 when no row is selected.
int getSelectedRow(HWND list) {
    return ListView_GetNextItem(list, -1, LVNI_SELECTED);
}

// Returns the hidden id stored with the selected row, or 0 when no row is selected.
int getSelectedId(HWND list) {
    int row = getSelectedRow(list);
    if (row < 0) {
        return 0;
    }
    LVITEMW item = {};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    ListView_GetItem(list, &item);
    return (int)item.lParam;
}
