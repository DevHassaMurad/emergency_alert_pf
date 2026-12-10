// =====================================================================
// module_dashboard_draw.cpp
// GDI drawing for the dashboard: the title, six KPI cards and the
// "Latest noise level by area" bar chart with red limit lines.
//
// We draw into an off-screen bitmap first ("double buffering") and then
// copy it to the screen in one step, so the dashboard does not flicker
// when it refreshes every 10 seconds.
// =====================================================================
#include "app_state.h"
#include "modules.h"

#define CARD_Y       64
#define CARD_HEIGHT  84
#define CHART_Y      164
#define CHART_HEIGHT 232
#define LIST_TITLE_Y 410

// Draws text at a position with a font and colour.
// hdc: where to draw, text: what, x/y: top-left corner, font, color.
static void drawTextAt(HDC hdc, const std::string& text, int x, int y, HFONT font, COLORREF color) {
    std::wstring wide = toWide(text);
    HGDIOBJ oldFont = SelectObject(hdc, font);
    SetTextColor(hdc, color);
    TextOutW(hdc, x, y, wide.c_str(), (int)wide.size());
    SelectObject(hdc, oldFont);
}

// Draws a white rounded rectangle with a light grey border. box: where.
static void drawRoundedBox(HDC hdc, RECT box) {
    HPEN borderPen = CreatePen(PS_SOLID, 1, COLOR_BORDER);
    HGDIOBJ oldPen = SelectObject(hdc, borderPen);
    HGDIOBJ oldBrush = SelectObject(hdc, appState.brushBackground);
    RoundRect(hdc, box.left, box.top, box.right, box.bottom, 12, 12);  // 12 = corner roundness
    SelectObject(hdc, oldPen);
    SelectObject(hdc, oldBrush);
    DeleteObject(borderPen);
}

// Draws one KPI card. box: card rectangle, title: small grey caption,
// value: the big number, valueColor: colour of the number.
static void drawKpiCard(HDC hdc, RECT box, const std::string& title, const std::string& value, COLORREF valueColor) {
    drawRoundedBox(hdc, box);
    drawTextAt(hdc, title, box.left + 12, box.top + 10, appState.fontBody, COLOR_MUTED);
    drawTextAt(hdc, value.empty() ? "-" : value, box.left + 12, box.top + 36, appState.fontBig, valueColor);
}

// Draws the six KPI cards in one row. width: panel width.
static void drawKpiCards(HDC hdc, int width) {
    DashboardData& data = appState.dashboard;
    int gap = 12;
    int cardWidth = (width - 2 * LAYOUT_MARGIN - 5 * gap) / 6;
    std::string titles[6] = {"Open Requests", "Critical Open", "Units Available",
                             "Staff On Duty", "Areas Over Limit", "Avg Response"};
    std::string values[6] = {data.openRequests, data.criticalOpen, data.unitsAvailable,
                             data.staffOnDuty, data.areasOverLimit, data.avgResponse};
    COLORREF colors[6] = {COLOR_BLUE,
                          data.criticalCount > 0 ? COLOR_RED : COLOR_TEXT,
                          COLOR_GREEN,
                          COLOR_TEXT,
                          data.overLimitCount > 0 ? COLOR_RED : COLOR_GREEN,
                          COLOR_TEXT};
    for (int i = 0; i < 6; i++) {
        int left = LAYOUT_MARGIN + i * (cardWidth + gap);
        RECT box = {left, CARD_Y, left + cardWidth, CARD_Y + CARD_HEIGHT};
        drawKpiCard(hdc, box, titles[i], values[i], colors[i]);
    }
}

// Picks the bar colour: red over the limit, amber within 5 dB of it, green otherwise.
static COLORREF getBarColor(double levelDb, int limitDb) {
    if (levelDb > limitDb) return COLOR_RED;
    if (levelDb >= limitDb - 5) return COLOR_AMBER;
    return COLOR_GREEN;
}

// Draws the horizontal grid lines and dB labels of the chart.
// plot: the drawing area of the bars, scaleMax: the dB value at the top.
static void drawChartGrid(HDC hdc, RECT plot, int scaleMax) {
    HPEN gridPen = CreatePen(PS_SOLID, 1, COLOR_BORDER);
    HGDIOBJ oldPen = SelectObject(hdc, gridPen);
    int plotHeight = plot.bottom - plot.top;
    for (int db = 0; db <= scaleMax; db += 20) {
        int y = plot.bottom - db * plotHeight / scaleMax;
        MoveToEx(hdc, plot.left, y, nullptr);
        LineTo(hdc, plot.right, y);
        drawTextAt(hdc, std::to_string(db), plot.left - 34, y - 8, appState.fontBody, COLOR_MUTED);
    }
    SelectObject(hdc, oldPen);
    DeleteObject(gridPen);
}

// Draws one area's bar, its value, its red limit line and its name.
// slot: the column of the chart for this area, plot: the whole plot area.
static void drawOneBar(HDC hdc, const AreaNoiseBar& bar, RECT slot, RECT plot, int scaleMax) {
    int plotHeight = plot.bottom - plot.top;
    int slotWidth = slot.right - slot.left;
    int barLeft = slot.left + slotWidth / 4;
    int barRight = slot.right - slotWidth / 4;

    if (bar.hasReading) {
        int barTop = plot.bottom - (int)(bar.latestDb * plotHeight / scaleMax);
        RECT barBox = {barLeft, barTop, barRight, plot.bottom};
        HBRUSH fill = CreateSolidBrush(getBarColor(bar.latestDb, bar.limitDb));
        FillRect(hdc, &barBox, fill);
        DeleteObject(fill);
        drawTextAt(hdc, formatDecimal(bar.latestDb, 1), barLeft, barTop - 20, appState.fontSemibold, COLOR_TEXT);
    } else {
        drawTextAt(hdc, "no data", barLeft, plot.bottom - 22, appState.fontBody, COLOR_MUTED);
    }

    // Red line at the area's current limit.
    int limitY = plot.bottom - bar.limitDb * plotHeight / scaleMax;
    HPEN redPen = CreatePen(PS_SOLID, 2, COLOR_RED);
    HGDIOBJ oldPen = SelectObject(hdc, redPen);
    MoveToEx(hdc, slot.left + 6, limitY, nullptr);
    LineTo(hdc, slot.right - 6, limitY);
    SelectObject(hdc, oldPen);
    DeleteObject(redPen);

    // Area name under the bar, centred; "..." if it is too long.
    RECT nameBox = {slot.left, plot.bottom + 6, slot.right, plot.bottom + 26};
    std::wstring name = toWide(bar.areaName);
    HGDIOBJ oldFont = SelectObject(hdc, appState.fontBody);
    SetTextColor(hdc, COLOR_TEXT);
    DrawTextW(hdc, name.c_str(), -1, &nameBox, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(hdc, oldFont);
}

// Draws the "Latest noise level by area" chart. width: panel width.
static void drawNoiseChart(HDC hdc, int width) {
    RECT box = {LAYOUT_MARGIN, CHART_Y, width - LAYOUT_MARGIN, CHART_Y + CHART_HEIGHT};
    drawRoundedBox(hdc, box);
    std::string title = std::string("Latest noise level by area (dB)   -   red line = current ") +
                        (isNightTime() ? "night" : "day") + " limit";
    drawTextAt(hdc, title, box.left + 14, box.top + 10, appState.fontSemibold, COLOR_TEXT);

    std::vector<AreaNoiseBar>& bars = appState.dashboard.bars;
    RECT plot = {box.left + 50, box.top + 48, box.right - 16, box.bottom - 34};
    // The scale goes to 120 dB, or higher if a reading is louder than that.
    int scaleMax = 120;
    for (const AreaNoiseBar& bar : bars) {
        while (bar.latestDb > scaleMax) scaleMax += 20;
    }
    drawChartGrid(hdc, plot, scaleMax);
    if (bars.empty()) {
        drawTextAt(hdc, "No areas yet.", plot.left + 10, plot.top + 10, appState.fontBody, COLOR_MUTED);
        return;
    }
    int slotWidth = (plot.right - plot.left) / (int)bars.size();
    for (size_t i = 0; i < bars.size(); i++) {
        int left = plot.left + (int)i * slotWidth;
        RECT slot = {left, plot.top, left + slotWidth, plot.bottom};
        drawOneBar(hdc, bars[i], slot, plot, scaleMax);
    }
}

// Paints the whole dashboard panel (called from WM_PAINT).
// panel: the dashboard panel, hdc: the screen device context from BeginPaint.
void paintDashboard(HWND panel, HDC hdc) {
    RECT client;
    GetClientRect(panel, &client);
    int width = client.right;
    int height = client.bottom;

    // Double buffering: draw on a memory bitmap, then copy it to the screen once.
    HDC memoryDc = CreateCompatibleDC(hdc);
    HBITMAP bitmap = CreateCompatibleBitmap(hdc, width, height);
    HGDIOBJ oldBitmap = SelectObject(memoryDc, bitmap);

    FillRect(memoryDc, &client, appState.brushBackground);
    SetBkMode(memoryDc, TRANSPARENT);
    drawTextAt(memoryDc, "Dashboard", LAYOUT_MARGIN, LAYOUT_TITLE_Y - 2, appState.fontTitle, COLOR_TEXT);
    drawKpiCards(memoryDc, width);
    drawNoiseChart(memoryDc, width);
    drawTextAt(memoryDc, "Latest 10 requests", LAYOUT_MARGIN, LIST_TITLE_Y, appState.fontSemibold, COLOR_TEXT);

    BitBlt(hdc, 0, 0, width, height, memoryDc, 0, 0, SRCCOPY);  // copy the finished picture
    SelectObject(memoryDc, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memoryDc);
}
