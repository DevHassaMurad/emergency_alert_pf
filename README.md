# MonitorEveryPart

**Smart Emergency Response & Noise Monitoring System**: a Windows desktop app in C++ for a city control room.

- **Noise monitoring:** sensors in city areas record dB levels, which are compared with each area's day and night limits.
- **Emergency requests:** create, dispatch, track and close incidents such as gunshot, fire alarm, collision or noise violation.
- **Resources:** manage response Units (Ambulance, Fire, Police), Staff, Areas, Sensors and system Users.

Tech: C++17 · Win32 API + Common Controls v6 · MySQL 8 (Connector/C prepared statements) · JWT HS256 (jwt-cpp + OpenSSL) · SHA-256 + salt · CMake + vcpkg.

---

## 0. Quick start (no compiler needed)

If you have a ready-made `MonitorEveryPart` folder (or ZIP), you do **not** need Visual Studio, CMake or vcpkg:

1. Install **XAMPP** (https://www.apachefriends.org) and click **Start** next to *MySQL* in the XAMPP Control Panel.
   (MySQL Server 8 works too.)
2. Extract the ZIP and double-click **`MonitorEveryPart.exe`**. On a fresh installation it opens
   the three-step **Initial Setup** window.
3. **Database:** enter your MySQL settings (fresh XAMPP: `127.0.0.1`, `3306`, `root`, empty password).
   Test the connection and click **Continue**. If needed, confirm database creation / update;
   sample data is optional. The app saves your connection settings.
4. **Administrator:** create your own first admin or click **Use demo admin (admin@gmail.com)**.
   If an active administrator already exists, Continue keeps that account and its password.
5. **Ready:** review the database and account summary, then click **Go to Login**.

You can reopen the wizard using **Initial Setup** on the login screen. **Back** returns to
the previous step and keeps connection input. Completed database/account changes remain
saved if you cancel; reopening setup checks what already exists. **Database Settings**
also remains available for changing the connection directly.

Database updates keep existing data. The optional developer `setup.bat` / `database/schema.sql`
route resets the database when requested; normal users can use the window above instead.

### Requested demo administrator

The wizard's **Use demo admin** button applies the seed on an empty database, so no external
script is needed for first setup. As an alternative, after saving your database settings,
close the app and double-click **`seed_admin.bat`**
(available in the project and packaged app folders). It creates an active Admin named
`admin@gmail.com` with the demo password requested for this project. Password storage uses
the existing salted SHA-256 hash; the executable contains only the seed hash and salt.
It never resets an existing password or promotes an existing non-admin account.
You can also run `MonitorEveryPart.exe --seed-admin` from the packaged folder.

Normal startup offers the administrator setup step when there are no users. After login,
an Admin can create additional accounts in **Users**; there is no public registration screen.

### Reports and exports

Open **Reports & Export** in the sidebar. Choose one of the 11 reports, select From and To
dates when enabled, then click **Run Report**. Both dates are inclusive. The preview shows
up to 1,000 rows; **Export CSV** and **Export HTML** save every row returned by the report.
Noise and activity-log reports each return at most 50,000 rows; use a narrower date range
for larger histories. All three existing roles can view and export reports.

Reports include requests by type or area, noise violations by area, unit activity, and
data lists for requests, readings, activity logs, units, staff, areas and sensors.
CSV opens in Excel and preserves Unicode, commas, quotes and line breaks. Spreadsheet
formula-like values are saved as text. HTML is a standalone printable table: open it in
a browser and print or save as PDF. Changing the report or dates clears the preview and
disables export until you run the report again. Empty reports can still export headings.

### Building it yourself, the easy way

No Visual Studio or vcpkg needed: install MSYS2 (https://www.msys2.org), open *MSYS2 UCRT64* and run

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja \
    mingw-w64-ucrt-x86_64-openssl mingw-w64-ucrt-x86_64-libmariadbclient mingw-w64-ucrt-x86_64-ntldd
```

then double-click **`build_mingw.bat`** (it finds MSYS2 in `C:\msys64` or `D:\msys64`, or set `MSYS2_ROOT`).
It builds in about a minute and fills `dist\MonitorEveryPart\` with the exe and every DLL it needs.
The Visual Studio route in section 1 still works too.

### Logo

`resources/app.ico` and `docs/logo/*.png` are drawn by `resources/make_logo.ps1`
(`powershell -ExecutionPolicy Bypass -File resources\make_logo.ps1`).

### Documentation (PDF)

| File | For |
|---|---|
| `docs/MonitorEveryPart_Presentation_Flow.pdf` | Demo order, simple speaking cues, flow diagrams and viva reminders |
| `docs/MonitorEveryPart_User_Manual.pdf` | Operators and admins: installing, logging in, every module, troubleshooting |
| `docs/MonitorEveryPart_Technical_Documentation.pdf` | Developers and the viva: architecture, database, security, logic, build, tests |

The PDFs are made from the HTML in `docs/manual/`. After editing them, run `docs\manual\make_pdfs.bat`
(it uses installed Microsoft Edge or Google Chrome; set `PDF_BROWSER` to choose one).

---

## 1. Setup, step by step (building from source)

### 1.1 Install Visual Studio 2022
1. Download **Visual Studio 2022 Community** (or the free **Build Tools for Visual Studio 2022**).
2. In the installer, tick the workload **"Desktop development with C++"**. Make sure the "C++ CMake tools for Windows" and a **Windows 11 (or 10) SDK** component are included. Without the SDK, `windows.h` is missing and nothing compiles. Plan for about 10 GB of free space on the install drive.
3. Install **CMake** if it is not already on your PATH (https://cmake.org/download/, "Add CMake to the system PATH").

### 1.2 Install MySQL 8 and create the database
1. Install **MySQL Server 8** and **MySQL Workbench** (https://dev.mysql.com/downloads/installer/).
2. During setup, choose a password for the `root` user and remember it.
3. Create the database. Either:
   - in Workbench: *File > Open SQL Script* > `database\schema.sql` > click the lightning icon (Execute), or
   - in a terminal: `mysql -u root -p < database\schema.sql`

   This creates the database `monitor_every_part` with 6 areas, 10 sensors, 7 units and 10 staff members.
   **No user accounts are created.** You create the first admin when the app starts for the first time.
   Running the script again **deletes all data** and starts fresh.

### 1.3 Install vcpkg and set VCPKG_ROOT
```bat
git clone https://github.com/microsoft/vcpkg C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
setx VCPKG_ROOT C:\vcpkg
```
Close and reopen the terminal so `VCPKG_ROOT` is set. vcpkg reads `vcpkg.json` and installs
`libmysql`, `openssl` and `jwt-cpp` automatically during the first build.

### 1.4 Create config.ini
Copy `config.ini.example` to `config.ini`, in the project folder **and/or** next to the exe
(`build.bat` copies your project-folder `config.ini` into `dist\MonitorEveryPart\`). Fill in:

| Key | Meaning |
|---|---|
| `db_host`, `db_port` | MySQL server, usually `127.0.0.1` and `3306` |
| `db_user`, `db_password` | MySQL login, for example `root` and your password |
| `db_name` | `monitor_every_part` |
| `jwt_secret` | secret key that signs login tokens: **at least 32 characters** |
| `token_minutes` | how long a login is valid (default 60) |

To generate a long random `jwt_secret`, run this in PowerShell and paste the result:
```powershell
-join ((48..57) + (65..90) + (97..122) | Get-Random -Count 48 | ForEach-Object {[char]$_})
```
**Never commit `config.ini`.** It is listed in `.gitignore`.

### 1.5 Build and run
```bat
build.bat
```
The first build downloads and compiles the libraries, which can take 20 to 60 minutes. Later builds take seconds.
The result is in `dist\MonitorEveryPart\`: `MonitorEveryPart.exe` plus the DLLs it needs.
Make sure `config.ini` is in that folder, then double-click `MonitorEveryPart.exe`.

On the first start, complete **Initial Setup**: Database, Administrator, Ready, then log in.

---

## 2. Architecture

```text
main.cpp: prepare UI, read config.ini and check database / migrations
  Missing settings or database problem -> Initial Setup: Database
  Ready database with no users         -> Initial Setup: Administrator
  Ready database with users            -> Login

Initial Setup: Database -> Administrator -> Ready -> Login
  ui_onboarding.cpp controls the three panels and navigation.
  ui_settings.cpp + database_setup.cpp save settings / apply migrations.
  ui_setup.cpp + initial_setup.cpp handle the first administrator.

Login -> auth.cpp password check + JWT -> ui_main.cpp -> Dashboard
  Sidebar: Requests, Noise, Areas, Sensors, Units, Staff, Users, Logs, Reports
  Protected actions -> requireRole -> prepared queries -> MySQL / MariaDB
  Reports -> ReportResult snapshot -> CSV / printable HTML

Shared state: app_state.h. Shared UI helpers: helpers*.cpp.
```

### Files

| File | What it does |
|---|---|
| `src/main.cpp` | `wWinMain`, start-up checks, message loop |
| `src/app_state.h` | the single `AppState` struct |
| `src/helpers.h/.cpp` | string conversion, config.ini, message boxes, colours, fonts, panel helpers |
| `src/helpers_controls.cpp` | create and read controls (labels, edits, combos, lists, date pickers) |
| `src/database.h/.cpp` | `Database` class (the only class): connect, `execute`, `query`, transactions |
| `src/auth.h/.cpp` | SHA-256 + salt, login, JWT create/verify, `requireRole`, `logActivity` |
| `src/ui_onboarding.cpp`, `src/ui_setup.cpp`, `src/initial_setup.cpp` | three-step initial setup, account form and bootstrap rules |
| `src/ui_login.cpp` | login window with a 5-attempt / 30-second lock |
| `src/ui_main.cpp` | main window: header, clock, sidebar, panel switching, logout |
| `src/ui_toast.cpp` | toast messages that fade in and out (success / info / warning) |
| `src/module_dashboard.cpp` | KPI and chart data, latest 10 requests, 10-second refresh |
| `src/module_dashboard_draw.cpp` | GDI drawing of KPI cards and the bar chart |
| `src/module_requests.cpp` | request form, list, filter, search, action buttons |
| `src/module_requests_dispatch.cpp` | dispatch window and status changes (transactions) |
| `src/module_noise.cpp` | manual reading, simulation timer, readings list with red rows |
| `src/noise_logic.cpp` | limits, violations, auto-request after 3 violations, random readings |
| `src/module_areas.cpp`, `module_sensors.cpp`, `module_units.cpp`, `module_staff.cpp` | CRUD modules |
| `src/module_users.cpp` | user management (Admin only) |
| `src/module_logs.cpp` | activity log viewer |
| `src/admin_seed.cpp`, `seed_admin.bat` | explicit demo admin seeder, preserving existing accounts |
| `src/module_reports.cpp`, `src/reports_data.cpp` | report selection, date filters, queries and preview |
| `src/report_format.cpp`, `src/report_export.cpp` | escaped UTF-8 CSV / printable HTML and Save As dialogs |

### Roles

| Role | Can do |
|---|---|
| Admin | everything, including Users |
| Operator | Requests and Noise Monitor fully; view Areas, Sensors, Units, Staff; no delete; no Users |
| Viewer | Dashboard and lists, read-only |

Buttons a role may not use are greyed out, and `requireRole()` checks again before every action.

---

## 3. How the code works (for a first-semester student)

### 3.1 WinMain and the message loop
A Windows program does not "run from top to bottom" like a console program. `wWinMain` (in `main.cpp`)
prepares everything (reads `config.ini`, connects to MySQL, creates the first window) and then enters the
**message loop**:

```cpp
while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
}
```
Windows puts every event (mouse click, key press, timer tick, "please repaint") into a queue as a
**message**. `GetMessageW` waits for the next one, and `DispatchMessageW` hands it to the **window procedure**
(WndProc) of the window it belongs to. The loop ends when `PostQuitMessage` is called, for example when the login window is
destroyed or first-run onboarding is cancelled with no login window open.

### 3.2 How a button click reaches WndProc (WM_COMMAND)
Every control is created with an ID, for example `#define IDC_UNITS_SAVE 3006`. When you click the button,
Windows sends **WM_COMMAND** to the button's parent (the panel). The low word of `wParam` is the control ID:

```cpp
case WM_COMMAND:
    switch (LOWORD(wParam)) {
    case IDC_UNITS_SAVE: saveUnit(panel); break;
    ...
```
Drop-downs work the same way. The high word (`HIWORD(wParam)`) says *what* happened, for example
`CBN_SELCHANGE` when a new item is chosen.

All buttons are **owner-drawn** (`BS_OWNERDRAW`): instead of painting them itself, Windows sends `WM_DRAWITEM`
to the parent, and `drawModernButton()` (in `helpers_controls.cpp`) paints a rounded button. It is blue for the
main action (Create, Save, Login, Dispatch, Start), red for Delete / False Alarm / Stop, and grey when disabled.
Clicks still arrive as `WM_COMMAND`, exactly as above.

Success messages (`showInfo`) appear as **toasts**: small layered pop-up windows (`ui_toast.cpp`) that fade in,
stay 3.5 seconds and fade out, without taking the keyboard focus. Errors and Yes/No questions stay message boxes.

### 3.3 How a ListView is filled
1. `makeListView()` creates a `WC_LISTVIEW` control with `LVS_REPORT` (table mode) plus full-row select and grid lines.
2. `addListColumn()` adds each column header with `ListView_InsertColumn`.
3. For each database row, `addListRow()` inserts the first cell with `ListView_InsertItem` and the other cells with
   `ListView_SetItemText`. It also stores the **database id** as the hidden `lParam` of the row.
4. When the user clicks a row, the ListView sends **WM_NOTIFY / LVN_ITEMCHANGED**. We read the cells back
   with `getListCell()` and copy them into the form. `getSelectedId()` returns the hidden id for Update / Delete.

### 3.4 How a prepared statement works
```cpp
db.execute("UPDATE units SET status = ? WHERE id = ?", {"Available", "7"});
```
1. `mysql_stmt_prepare` sends the SQL **with `?` placeholders** to MySQL, which parses it.
2. `mysql_stmt_bind_param` sends the values **separately**, one per `?`.
3. `mysql_stmt_execute` runs it.

Because the values never become part of the SQL text, typing something like `' OR 1=1 --` into a form is just
stored as text. It cannot change the query. This prevents **SQL injection**. For SELECTs, `mysql_stmt_bind_result`
gives MySQL a text buffer per column and `mysql_stmt_fetch` fills them row by row (see `Database::query`).

Changes to two tables at once (request + unit) use a **transaction**: `START TRANSACTION`, both UPDATEs,
then `COMMIT`. If anything fails we call `ROLLBACK`, so the database never has half a change.

### 3.5 How the JWT is created and verified
After the password is checked (`SHA-256(salt + typed password)` must equal the stored hash), `createToken()` builds
a JWT with jwt-cpp:

- claims `iss="MonitorEveryPart"`, `sub=<user id>`, `name`, `role`, `iat` (now), `exp` (now + token_minutes)
- signed with **HS256** (HMAC-SHA256) using `jwt_secret` from config.ini

The token (`header.payload.signature`) is kept **only in memory** (`appState.token`).
Before every protected action, `requireRole(appState, {"Admin", "Operator"})`:
1. calls `jwt::verify()` to recalculate the signature with the secret and check the issuer and the expiry time,
2. reads the `role` claim and checks that it is in the allowed list.

If the token has expired, the user sees "Session expired, please log in again" and returns to the login window.

### 3.6 How the simulation timer works
Clicking **Start Simulation** calls `SetTimer(panel, 1, 3000, nullptr)`. From then on Windows puts a **WM_TIMER**
message in the queue every 3000 ms. The noise panel's WndProc handles it by calling `runSimulationTick()`, which:
1. loads every **Online** sensor,
2. makes a random level: area base (Residential 50, Commercial 62, Industrial 70, Silence Zone 46) ± 8 dB, plus a
   loud spike about 1 time in 12,
3. saves it with `saveNoiseReading()`, which compares it with the day or night limit (night is 22:00 to 06:00) and sets
   `is_violation`,
4. if the sensor's last 3 readings are all violations and the area has no open Noise Violation request, creates
   one automatically (severity Low, source Sensor).

**Stop Simulation** calls `KillTimer`. Violation rows are coloured light red through **NM_CUSTOMDRAW**.

---

## 4. Manual test checklist

For onboarding: start from an extracted folder without config.ini; check Database,
Administrator and Ready, including Back, Cancel and keyboard navigation. Try custom admin
creation and the demo option on separate empty databases. Reopen Initial Setup from Login
and confirm that existing accounts cannot be replaced. With a stopped database, verify
the connection error keeps the form available. Cancelling first-run setup should exit;
cancelling from Login should return to Login.

For the new reports workflow: run `seed_admin.bat` after configuring the database, log in
as `admin@gmail.com`, open **Reports & Export**, run a request summary, export CSV and HTML,
and open both files. Change the dates and confirm that export is disabled until rerun.
Check an empty date range, a reversed range, and a resource report (dates disabled).
The Save As dialog, window layout, and opening exports in Excel/browser require manual checks.

Optional database integration checks (MSYS2 tools must be on PATH):

```powershell
cmake -B build-checks -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DMONITOR_BUILD_TESTS=ON -DJWT_CPP_INCLUDE_DIR="$PWD\build-mingw\jwt-cpp-0.7.1\include"
cmake --build build-checks --target MonitorEveryPartChecks --parallel 2
$env:MONITOR_SEED_PASSWORD = Read-Host 'Requested demo seed password'
.\build-checks\MonitorEveryPartChecks.exe
Remove-Item Env:MONITOR_SEED_PASSWORD
```

Checks use a new `monitor_reports_test_<process id>` database and remove it afterward.
They never use the app's configured database. Override connection details with
`MONITOR_TEST_HOST`, `MONITOR_TEST_PORT`, `MONITOR_TEST_USER`, `MONITOR_TEST_PASSWORD`
when needed (defaults: `127.0.0.1:3306`, `root`, empty database password).
They verify first-admin field validation, creation and rollback on log failure,
existing/inactive account protection, seed idempotence, login and password preservation, every report query,
inclusive date boundaries, summary calculations, empty results and export text escaping.

1. Run `schema.sql`, start the app, then create the first admin (try a weak password first: it must be refused).
2. Log in with a wrong password 5 times: the Login button is disabled for 30 seconds.
3. Users: create `operator1` (Operator) and `viewer1` (Viewer). Try to deactivate yourself: it must be refused.
4. Requests: create a Fire Alarm request, which gets the number `REQ-0001`. Click **Dispatch Unit**: FIRE-01 or FIRE-02 is pre-selected.
   Dispatch it, then **Mark On Scene**, then **Resolve**. Units shows the unit as Available again.
5. Units: try to delete a unit while it is Dispatched: it must be refused.
6. Noise Monitor: Start Simulation, wait for red rows, and check that a Noise Violation request is created after 3 violations in a row.
7. Areas: try a night limit higher than the day limit: it must be refused. Try to delete an area with sensors: it must be refused.
8. Log in as `viewer1`: every Save, Update, Delete and Dispatch button is greyed out, and Users is hidden.
9. Activity Log: every step above is listed. Filter it by user.

---

## 5. Likely viva questions

1. **Why do you use prepared statements?**
   The values are sent to MySQL separately from the SQL text, so user input can never change the query. This prevents SQL injection.

2. **Why is a salt added to the password before hashing?**
   It makes the same password produce different hashes for different users, so precomputed "rainbow tables" do not work and equal passwords are not visible. Real systems would use bcrypt or Argon2, which are deliberately slow.

3. **What are the three parts of a JWT, and what stops a user from changing their role?**
   Header, payload and signature. The signature is an HMAC-SHA256 of header + payload made with the secret key. Changing the role breaks the signature, and nobody can make a new one without the secret.

4. **Where is the token stored, and why?**
   Only in memory (`appState.token`). It is never written to disk, so it disappears when the app closes or the user logs out.

5. **What happens when the user clicks a button?**
   Windows puts a message in the queue. The message loop dispatches it to the panel's WndProc as `WM_COMMAND`, and `LOWORD(wParam)` tells us which button was clicked.

6. **Why does dispatching use a transaction?**
   It changes two tables: the request becomes Dispatched and the unit becomes Dispatched. A transaction makes both changes happen, or neither, so the data is never half-updated.

7. **How does the app decide if a reading is a violation?**
   It takes the area's night limit between 22:00 and 06:00 and the day limit otherwise. If the level is above that limit, `is_violation` is 1.

8. **How do you stop the UI from going grey?**
   We handle `WM_CTLCOLORSTATIC`, `WM_CTLCOLOREDIT` and `WM_CTLCOLORBTN` and return a white brush, and `WM_ERASEBKGND` fills the background white.

9. **Why is there only one global variable?**
   WndProcs are called by Windows with fixed parameters, so shared data must be reachable from them. Keeping all of it in one `AppState` struct makes it clear what is shared and avoids scattered globals.

10. **What does `requireRole()` check, and when is it called?**
    It verifies the JWT signature, issuer and expiry, reads the role claim and compares it with the allowed roles. It is called before opening a module and before every save, update, delete, dispatch and status change. Buttons are also greyed out for roles that may not use them.

## 6. Presentation flow

Use [the presentation walkthrough](docs/MonitorEveryPart_Presentation_Flow.pdf) for a
short demo: purpose -> onboarding -> login -> dashboard -> resources -> noise alert ->
request dispatch and resolution -> report export -> activity log -> logout.
The editable walkthrough is [presentation_flow.html](docs/manual/presentation_flow.html).
It explains the distinction between MySQL credentials and app credentials, hashing and
encryption, simulated readings and hardware readings, and preview limits versus export limits.
The diagrams describe implemented behavior; older module screenshots are illustrative.
