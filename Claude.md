# CLAUDE.md — MonitorEveryPart

These are the standing instructions for any AI assistant working in this repository. Read this file fully before writing or changing code.

## What this project is

**MonitorEveryPart** is a Windows desktop application in C++ for a city control room. It covers three jobs:

- **Noise monitoring:** sensors in city areas record dB levels, compared against each area's day and night limits.
- **Emergency requests:** create, dispatch, track and close incidents such as gunshot, fire alarm, collision or noise violation.
- **Resources:** manage response Units (Ambulance, Fire, Police), Staff, Areas, Sensors and system Users.

It is a **first-semester university project**. The code must stay simple enough that the student can explain every line in a viva. When you have to choose between clever and clear, always choose clear.

## Tech stack (do not change without asking)

| Part | Choice |
|---|---|
| Language | C++17, MSVC (Visual Studio 2022), x64 |
| GUI | Plain Win32 API + Common Controls v6 (no Qt, MFC, wxWidgets, .NET) |
| Database | MySQL 8 via MySQL Connector/C (C API, `mysql_stmt_*` prepared statements) |
| Auth | JWT HS256 with header-only `jwt-cpp` + OpenSSL |
| Passwords | SHA-256 + random 16-byte salt per user (OpenSSL) |
| Dependencies | vcpkg manifest mode (`vcpkg.json`): `libmysql`, `openssl`, `jwt-cpp` |
| Build | CMake + `build.bat` (MSVC + vcpkg), or `build_mingw.bat` (GCC + MSYS2, uses MariaDB Connector/C; same source) |

## Commands

```bat
:: one-time: VCPKG_ROOT must point to your vcpkg folder
set VCPKG_ROOT=C:\vcpkg

:: build everything and produce the exe + DLLs in dist\MonitorEveryPart\
build.bat

:: EASY build without Visual Studio / vcpkg (GCC from MSYS2, see README)
build_mingw.bat

:: one-click database + config.ini setup (also copied into dist\MonitorEveryPart\)
setup.bat

:: manual build (same as build.bat does)
cmake -B build -S . -G "Visual Studio 17 2022" -A x64 -DCMAKE_TOOLCHAIN_FILE=%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake
cmake --build build --config Release

:: create / reset the database
mysql -u root -p < database\schema.sql
```

The app reads `config.ini`, which sits next to the exe. Copy it from `config.ini.example`. **Never commit `config.ini`.**

## Folder layout

```
MonitorEveryPart/
  CLAUDE.md  README.md  CMakeLists.txt  vcpkg.json  build.bat  build_mingw.bat  setup.bat
  config.ini.example  app.manifest  .gitignore
  resources/app.rc  resource.h  manifest.rc  app.ico  make_logo.ps1
  database/schema.sql
  docs/manual/        HTML sources of the PDF manuals, screenshots, make_pdfs.bat
  docs/logo/          logo PNGs (made by resources/make_logo.ps1)
  src/
    main.cpp            WinMain, window class, message loop
    app_state.h         the single AppState struct
    helpers.h/.cpp      toWide/toNarrow, config reader, dates, fonts, colours, control helpers
    database.h/.cpp     Database class: connect, prepared statements, transactions
    auth.h/.cpp         hashing, login, JWT create/verify, requireRole, logActivity
    ui_setup.cpp        first-run "Create First Admin"
    ui_login.cpp        login window
    ui_main.cpp         header bar, sidebar, panel switching
    ui_toast.cpp        toast messages (showInfo shows a toast inside the main window)
    modules.h           declarations for all module functions
    module_dashboard.cpp  module_requests.cpp  module_noise.cpp
    module_areas.cpp      module_sensors.cpp   module_units.cpp
    module_staff.cpp      module_users.cpp     module_logs.cpp
```

Add a new module as `src/module_<name>.cpp`, declare it in `modules.h`, add a sidebar button in `ui_main.cpp` and register the file in `CMakeLists.txt`.

## Coding rules (beginner-friendly — strictly follow)

**Keep it simple**
- Use structs + normal functions. The only class allowed is `Database`.
- Do NOT write your own templates, inheritance, operator overloading, `std::shared_ptr`/`unique_ptr` tricks, `auto` for non-obvious types, or complex lambdas.
- Use `std::string`, `std::vector`, `int`, `double`, `bool`. Convert to wide strings only at Win32 calls, through `toWide()` / `toNarrow()`.
- Keep every `.cpp` file under about **400 lines**, and every function under about **60 lines**. Split if larger.
- All shared data lives in **one** `AppState` struct (DB connection, JWT token, current user and role, window handles). No other globals except control-ID constants.

**Comment like a teacher**
- Start each file with a header comment saying what it is for.
- Above every function, say what it does, describe its parameters, and say what it returns.
- Explain non-obvious lines in plain English (Win32 messages, SQL binding, JWT steps).
- Do not comment obvious things (`i++ // increase i`).

**Naming**
- Functions: `camelCase` verbs, e.g. `loadUnitsIntoList()`, `saveStaffMember()`, `isPasswordStrong()`.
- Control IDs: `#define IDC_UNITS_SAVE 3101`. Each module gets its own ID range: Dashboard 1000s, Requests 2000s, Units 3000s, Staff 4000s, Areas 5000s, Sensors 6000s, Noise 7000s, Users 8000s, Logs 9000s.
- Structs: `PascalCase` (`UnitRecord`, `AppState`).

**Database**
- EVERY query that includes user input must use a prepared statement. Never build SQL by joining strings with user text. Leave a one-line comment saying why (SQL injection).
- Any action that changes two tables (request + unit) must use `START TRANSACTION` / `COMMIT` / `ROLLBACK`.
- Check every MySQL call. On failure, show a friendly `MessageBox`, log the technical error with `OutputDebugStringA`, and return. Never crash.

**Security**
- No passwords, secrets or connection strings in source code. Everything comes from `config.ini`.
- Never display or log password hashes, salts or the JWT secret.
- Login failure always shows the same text: "Invalid username or password".
- Before every protected action, call `requireRole(appState, {...})`. Rules for it are below.

## Authentication rules

1. On start, read `config.ini` (`db_host, db_port, db_user, db_password, db_name, jwt_secret, token_minutes`). If `jwt_secret` is shorter than 32 characters, show an error and exit.
2. On first run, show the three-step **Initial Setup** (Database, Administrator, Ready).
   If the database is already configured but the users table is empty, open Administrator.
   Login has an Initial Setup button to reopen the wizard. Existing accounts cannot be
   modified through onboarding. Normal startup never creates default accounts.
   User-authorized exception: `seed_admin.bat` / `MonitorEveryPart.exe --seed-admin` explicitly
   creates the requested `admin@gmail.com` demo Admin from a stored salted hash. Existing
   accounts and passwords are preserved. The wizard also offers an explicit demo seed button
   only on an empty database. Do not run the seed automatically at normal startup.
3. Login: verify the salted SHA-256 hash and block inactive users. After 5 failed attempts, disable Login for 30 s.
4. On success, create a JWT (HS256): `iss="MonitorEveryPart"`, `sub=<user id>`, `name`, `role`, `iat`, `exp=now+token_minutes`. Keep it in memory only.
5. `requireRole()` verifies the signature and expiry and reads the `role` claim. If the token has expired, show "Session expired, please log in again" and return to login.
6. Every login, failed login, logout, create, update, delete, dispatch and status change writes a row to `activity_log`.

| Role | Can do |
|---|---|
| Admin | Everything, including Users |
| Operator | Requests + Noise Monitor fully; view Areas, Sensors, Units and Staff; no delete; no Users |
| Viewer | Dashboard and lists, read-only |

Hide or disable controls the current role cannot use.

## UI rules — white theme

- Window title **"MonitorEveryPart"**, 1280×760, minimum 1100×680.
- Colours (keep them as constants in `helpers.h`):

| Token | Hex |
|---|---|
| Background | `#FFFFFF` |
| Sidebar | `#F4F6F8` |
| Border | `#E2E6EA` |
| Text | `#1F2933` |
| Muted | `#6B7680` |
| Accent red | `#D93025` |
| Green | `#1E8E3E` |
| Amber | `#E37400` |
| Blue | `#1A73E8` |

- Fonts: Segoe UI 10 pt for body, Segoe UI Semibold 16 pt for titles. Create them once and reuse them.
- Handle `WM_CTLCOLORSTATIC / WM_CTLCOLOREDIT / WM_CTLCOLORBTN / WM_ERASEBKGND` so nothing turns grey.
- Layout:
  - header bar: app name, user + role, live clock, Logout,
  - left sidebar of module buttons,
  - content area where each module is its own child panel, shown and hidden on switch.
- Lists: ListView `LVS_REPORT` with full-row select and gridlines.
- Forms: label above each input; Save / Update / Delete / Clear buttons below; clicking a row fills the form.
- Validate before saving. Show one clear message naming the field, then focus it. Confirm before every delete.

## Module checklist (definition of done)

- [ ] **Dashboard:** KPI cards (Open, Critical, Units available, Staff on duty, Areas over limit, Avg response time), GDI bar chart of noise by area with limit lines, latest 10 requests, auto-refresh every 10 s.
- [ ] **Requests:** create form; auto `REQ-0001` numbering; status filter + search; Dispatch (Available units only, recommended type pre-selected), On Scene, Resolve, False Alarm. Unit status and timestamps update in a transaction.
- [ ] **Noise Monitor:** manual reading; Start/Stop simulation timer (3 s); day/night limit check (night is 22:00–06:00); 3 violations in a row auto-create a Noise Violation request if none is open for that area; violation rows highlighted.
- [ ] **Areas:** add, view, update, delete; limits 30–120 and night ≤ day; block delete if in use.
- [ ] **Sensors:** add, view, update, delete with an area dropdown and status.
- [ ] **Units:** add, view, update, delete; cannot delete while Dispatched or On Scene.
- [ ] **Staff:** add, view, update, delete with a unit dropdown (including "None") and an On Duty checkbox.
- [ ] **Users (Admin):** create-user form with validation; edit role and active status; reset password; admin cannot deactivate self.
- [ ] **Activity Log:** latest 200 rows, filter by user.
- [x] **Reports & Export:** 11 reports, inclusive dates, table preview, CSV and printable HTML export.
- [ ] `build.bat` produces `dist\MonitorEveryPart\MonitorEveryPart.exe` plus all required DLLs, and it runs with a double-click (no console window).

## How to work in this repo

1. Before adding a feature, check this file and `README.md`. Keep the existing structure and naming.
2. Make small changes. After each change, run `build.bat` (or `build_mingw.bat`) and fix all warnings and errors before moving on.
3. Test the affected module by hand, and record the steps in the PR or commit message. For example: "Created unit POL-04, dispatched to REQ-0007, resolved, unit back to Available".
4. If you change the database, update `database/schema.sql` and mention it in the commit. Never change the schema silently.
5. Update `README.md` when setup steps or features change. Keep the "How the code works" and viva sections in sync with the code.
6. Never add a new library, framework or language feature that breaks the "first-semester" rule without asking first.
7. Write all user-facing text in clear, simple English.

## Do not

- Do not use placeholders like `// ... rest of code`. Always write complete files.
- Do not hard-code credentials or commit `config.ini`, `build/` or `dist/`.
- Do not switch to Qt, MFC or another GUI toolkit, or to an ORM.
- Do not put more than one module's UI code in the same file.
- Do not make the code "advanced" to look impressive. Readable and working wins.
