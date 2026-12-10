# PROJECT: MonitorEveryPart
Smart Emergency Response & Noise Monitoring System — Windows desktop app in C++

## 1. Your role and the goal
You are an experienced C++ teacher. Build a COMPLETE, WORKING Windows desktop application called "MonitorEveryPart".
It lets a city control room:
- monitor noise levels in city areas,
- receive and manage emergency requests,
- dispatch response units (Ambulance, Fire, Police) and their staff.

The code must look like a strong FIRST-SEMESTER student wrote it. It must be easy to read and explain in a viva, but still complete and working.

## 2. Technology (use exactly this, nothing else)
- Language: C++17. Compiler: Visual Studio 2022 (MSVC). Platform: x64.
- GUI: plain Win32 API + Common Controls (ListView, ComboBox, Edit, Button). Do NOT use Qt, MFC, wxWidgets or .NET.
- Database: MySQL 8 through MySQL Connector/C, which is the C API (mysql_real_connect, mysql_stmt_prepare, mysql_stmt_bind_param, …).
- JWT: the header-only "jwt-cpp" library with OpenSSL, algorithm HS256.
- Password hashing: SHA-256 with a random 16-byte salt per user, using OpenSSL. Add a comment explaining that real production systems use bcrypt or Argon2.
- Dependencies: install through vcpkg in manifest mode (vcpkg.json): libmysql, openssl, jwt-cpp.
- Build system: CMake (CMakeLists.txt) plus a build.bat script.

## 3. Code style rules (VERY IMPORTANT)
- Keep it simple. Use structs and normal functions. At most one small class (Database).
- Do NOT use: templates you write yourself, inheritance, operator overloading, smart-pointer tricks, or advanced lambdas.
- Start every file with a comment block that explains what the file is for.
- Put a comment above every function covering: what it does, its parameters, and what it returns.
- Explain any tricky line with a short comment written in simple English.
- Use clear names, e.g. loadUnitsIntoList(), saveStaffMember(), isPasswordStrong().
- Use std::string and std::vector. Write ONE helper toWide() / toNarrow() for the Win32 "W" functions.
- Keep all shared data in ONE struct called AppState: the DB connection, the JWT token, the current user name and role, and the window handles.
- EVERY SQL query that takes user input must use a prepared statement. Add a comment explaining that this prevents SQL injection.
- Never crash on errors. Show a friendly MessageBox and return.
- Keep each .cpp file under about 400 lines. Split a module if it gets bigger.
- No hard-coded passwords or secrets anywhere in the code.

## 4. Folder structure
MonitorEveryPart/
  CMakeLists.txt
  vcpkg.json
  build.bat
  config.ini.example
  app.manifest            (enables Common Controls v6 visual styles)
  resources/app.rc
  database/schema.sql
  README.md
  src/
    main.cpp              (WinMain, window class, message loop)
    app_state.h           (AppState struct)
    helpers.h / helpers.cpp   (string conversion, config.ini reader, date/time, control-creation helpers, fonts and colours)
    database.h / database.cpp (connect, run queries, prepared statements, transactions)
    auth.h / auth.cpp         (hashing, login, JWT create/verify, role checks, activity logging)
    ui_setup.cpp          (first-run "Create Admin" window)
    ui_login.cpp
    ui_main.cpp           (header bar, sidebar, switching modules)
    modules.h
    module_dashboard.cpp
    module_requests.cpp
    module_noise.cpp
    module_areas.cpp
    module_sensors.cpp
    module_units.cpp
    module_staff.cpp
    module_users.cpp
    module_logs.cpp

## 5. Database (generate database/schema.sql exactly like this)
CREATE DATABASE monitor_every_part, then these tables (InnoDB, utf8mb4, with foreign keys):
- users(id PK AI, full_name, username UNIQUE, password_hash CHAR(64), salt CHAR(32), role ENUM('Admin','Operator','Viewer'), is_active TINYINT, created_at DATETIME)
- areas(id, name UNIQUE, area_type ENUM('Residential','Commercial','Industrial','Silence Zone'), day_limit_db INT, night_limit_db INT, description)
- sensors(id, code UNIQUE, area_id FK, status ENUM('Online','Offline','Maintenance'), installed_on DATE)
- noise_readings(id, sensor_id FK, level_db DECIMAL(5,1), recorded_at DATETIME, is_violation TINYINT)
- units(id, unit_code UNIQUE (e.g. AMB-01), unit_type ENUM('Ambulance','Fire','Police'), base_area_id FK, vehicle_no, status ENUM('Available','Dispatched','On Scene','Out of Service'))
- staff(id, full_name, phone, staff_role ENUM('Driver','Paramedic','Firefighter','Police Officer','Dispatcher'), unit_id FK NULL, is_on_duty TINYINT)
- requests(id, request_no UNIQUE (e.g. REQ-0001), request_type ENUM('Gunshot','Explosion','Vehicle Collision','Glass Break','Scream / Distress','Fire Alarm','Noise Violation','Medical','Other'), severity ENUM('Low','Medium','High','Critical'), area_id FK, caller_name, caller_phone, description TEXT, source ENUM('Phone Call','Walk-in','Sensor'), status ENUM('New','Dispatched','On Scene','Resolved','False Alarm'), assigned_unit_id FK NULL, created_by FK users NULL, created_at, dispatched_at NULL, arrived_at NULL, resolved_at NULL)
- activity_log(id, user_id FK NULL, action, details, created_at)

Seed data:
- 6 areas:
  - North Residential: Residential, 55 day / 45 night
  - Hospital Quarter: Silence Zone, 50 / 45
  - East Industrial: Industrial, 75 / 65
  - Downtown Market: Commercial, 65 / 55
  - University Campus: Silence Zone, 50 / 45
  - Riverside Housing: Residential, 55 / 45
- 10 sensors spread across the areas.
- 7 units: AMB-01, AMB-02, FIRE-01, FIRE-02, POL-01, POL-02, POL-03.
- 10 staff members.
- NO seeded users. The first admin is created on first run.

## 6. Authentication with JWT
1. On start, read config.ini with these keys: db_host, db_port, db_user, db_password, db_name, jwt_secret, token_minutes (default 60). If jwt_secret is missing or shorter than 32 characters, show an error and exit.
2. Connect to MySQL. If it fails, show a clear message (check that MySQL is running and config.ini is correct) and exit.
3. If the users table is empty, show the "Create First Admin" window instead of login.
4. Login window: username + password (password field masked).
   - Fetch salt + hash with a prepared statement, hash the typed password with that salt, then compare.
   - On a wrong username or password, always show the same message: "Invalid username or password".
   - After 5 failed attempts, disable the Login button for 30 seconds (use a timer).
   - Inactive users cannot log in.
5. On success, create a JWT (HS256) signed with jwt_secret. Claims: iss = "MonitorEveryPart", sub = user id, name, role, iat, exp = now + token_minutes. Keep the token ONLY in memory (AppState).
6. Write a function requireRole(AppState&, allowedRoles). Call it before EVERY protected action (opening a module, save, update, delete, dispatch). It must:
   - verify the token signature and expiry,
   - read the role claim.
   If the token is expired, show "Session expired, please log in again" and return to the login window.
7. Permissions:
   - Admin: everything, including Users.
   - Operator: Requests and Noise Monitor fully; Areas, Sensors, Units and Staff view-only; no deleting; no Users module.
   - Viewer: Dashboard and lists, read-only.
   Hide or disable buttons the current role is not allowed to use.
8. The Logout button clears the token and returns to login.
9. In auth.cpp, add a beginner-friendly comment block explaining:
   - what a JWT is,
   - its three parts (header.payload.signature),
   - why the signature stops tampering,
   - that in a client/server version the server would issue and check the token.

## 7. Window layout — WHITE THEME
- Main window: title "MonitorEveryPart", 1280×760, minimum size 1100×680, centred on screen.
- Colours: background #FFFFFF, sidebar #F4F6F8, borders #E2E6EA, text #1F2933, muted text #6B7680, accent/emergency red #D93025, green #1E8E3E, amber #E37400, blue #1A73E8.
- Font: Segoe UI 10 pt for normal text, Segoe UI Semibold 16 pt for titles. Create the fonts once and reuse them.
- Include app.manifest so controls use modern visual styles. Handle WM_CTLCOLORSTATIC, WM_CTLCOLOREDIT, WM_CTLCOLORBTN and WM_ERASEBKGND so the whole app stays white and clean.
- Header bar (top): "MonitorEveryPart" in bold, the logged-in user's name and role, a live clock (updated every second by a timer), and a Logout button.
- Sidebar (left): buttons for Dashboard, Requests, Noise Monitor, Areas, Sensors, Units, Staff, Users (Admin only) and Activity Log. Highlight the active button.
- Content area (right): each module lives in its own child "panel" window. Switching modules hides the other panels and shows the chosen one. Use this simple approach, nothing fancier.
- Lists: ListView in report mode with full-row select and gridlines.
- Forms: put a label above each input. Put Save / Update / Delete / Clear buttons under the form. Clicking a row in the list fills the form for editing.

## 8. Modules (all must work)
1. DASHBOARD
   - KPI cards drawn with GDI (white rounded rectangle with a light border): Open Requests, Critical Open, Units Available (x / total), Staff On Duty, Areas Over Noise Limit, Average Response Time in minutes (created_at → arrived_at).
   - Bar chart drawn with GDI: "Latest noise level by area". Bar colour is green when under the limit, amber when within 5 dB of it, red when over it. Draw a red line at each area's current limit.
   - A list of the latest 10 requests.
   - A Refresh button, plus auto-refresh every 10 seconds.

2. REQUESTS (create and manage emergency requests)
   - Create form: Type (ComboBox), Severity, Area, Caller Name, Caller Phone (digits only, 7–15), Source, Description (multiline). Request number is auto-generated: REQ-0001, REQ-0002, …
   - List with a status filter ComboBox and a search box (by request no or area).
   - Buttons for the selected request: Dispatch Unit, Mark On Scene, Resolve, False Alarm.
   - Dispatch opens a small dialog that lists ONLY Available units and pre-selects the recommended type:
     - Gunshot / Glass Break / Scream / Noise Violation → Police
     - Fire Alarm / Explosion → Fire
     - Vehicle Collision / Medical → Ambulance
   - Status changes also update the unit:
     - dispatched → unit "Dispatched",
     - on scene → unit "On Scene",
     - resolved / false alarm → unit "Available".
   - Save the matching timestamps (dispatched_at, arrived_at, resolved_at).
   - Do each request + unit update inside a MySQL transaction, with a comment explaining why.

3. NOISE MONITOR
   - Manual entry: choose a sensor, type a dB value (20–140), Save.
   - A "Start / Stop Simulation" button toggles a WM_TIMER every 3 seconds. On each tick, insert a random reading for every Online sensor: a base level by area type (Residential 50, Commercial 62, Industrial 70, Silence Zone 46) ± 8, with an occasional loud spike.
   - Compare each reading with its area's limit. Night limits apply from 22:00 to 06:00. Set is_violation.
   - If a sensor has 3 violations in a row AND its area has no open Noise Violation request, automatically create one (severity Low, source Sensor).
   - Show the latest 50 readings. Highlight violation rows in light red using NM_CUSTOMDRAW.

4. AREAS — Create, view, update and delete areas: name, type, day limit, night limit, description. Limits must be between 30 and 120, and the night limit must be ≤ the day limit. An area cannot be deleted while sensors or units use it (show a clear message).
5. SENSORS — Create, view, update and delete sensors: code, area (ComboBox), status, install date.
6. UNITS — Create, view, update and delete units: unit code, type, base area, vehicle no, status. A unit that is Dispatched or On Scene cannot be deleted.
7. STAFF — Create, view, update and delete staff: full name, phone, role, assigned unit (ComboBox including "None"), On Duty checkbox. The list shows the unit code, not the id.
8. USERS (Admin only) — the User Creation form:
   - Fields: full name, username (4–20 characters: letters, digits, _), password + confirm password (at least 8 characters, with at least one letter and one number), role, Active checkbox.
   - The list shows users WITHOUT hashes.
   - Admin can edit role and active status, and reset a password.
   - An admin cannot deactivate or delete their own account.
9. ACTIVITY LOG — Every login, failed login, logout, create, update, delete, dispatch and status change writes a row. The module shows the latest 200 rows, with a filter by user.

## 9. Validation and messages
- Validate every form before saving. Show one clear message saying which field is wrong, and put focus on that field.
- Ask for confirmation (MessageBox Yes/No) before any delete.
- After a successful save, show a short success message, clear the form and reload the list.

## 10. What you must output
1. A short architecture overview: a text diagram showing how main.cpp, ui_main, the modules, auth and database connect.
2. EVERY file in full: no "...", no "rest of the code here", nothing skipped. Order: config.ini.example, schema.sql, vcpkg.json, CMakeLists.txt, app.manifest, app.rc, headers, then .cpp files.
3. README.md with beginner step-by-step instructions:
   - install Visual Studio 2022 with "Desktop development with C++",
   - install MySQL 8 Server + Workbench and run schema.sql,
   - install vcpkg and set VCPKG_ROOT,
   - copy config.ini.example to config.ini and fill it in (with a note on how to generate a long random jwt_secret),
   - build and run.
4. A "How the code works" section written for a first-semester student, explaining:
   - WinMain and the message loop,
   - how a button click reaches WndProc (WM_COMMAND),
   - how a ListView is filled,
   - how a prepared statement works,
   - how the JWT is created and verified,
   - how the simulation timer works.
5. 10 likely viva questions about this project, each with a short answer.
If your answer is too long for one reply, split it into numbered parts, stop only at the end of a file, and