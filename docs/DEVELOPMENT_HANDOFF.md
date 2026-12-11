# Development handoff - 11 December 2026

Documentation now matches the onboarding and reporting flow. The user and
technical manuals were refreshed, and MonitorEveryPart_Presentation_Flow.pdf
provides a four-page demonstration script, Roman Urdu speaking cue, flow
diagrams, deterministic manual-reading demo and viva answers. Editable HTML
and shared print CSS remain in docs/manual. make_pdfs.bat supports installed
Edge or Chrome and generates all three PDFs with page numbers. Both build
scripts include the documentation when available. This documentation update
does not change the application executable.

## Current build: three-step initial setup

The user requested a proper onboarding flow and a way to run initial setup again.
`ui_onboarding.cpp` now hosts Database, Administrator and Ready in one window,
with progress labels, Back / Continue / Cancel and a final Go to Login button.
First-run connection problems open this wizard; Login has an Initial Setup button.
The existing standalone Database Settings window remains available.

Step one reuses the existing connection form. Step two supports a custom first
administrator or an explicit demo-admin button on an empty database. Existing
active accounts are preserved; databases with accounts but no active admin are
blocked from account creation through onboarding. Passwords are cleared when
the account page is refreshed. Step three shows a non-sensitive summary.
Completed database/account changes stay saved if the wizard is cancelled.

`initial_setup.cpp` contains the shared first-account checks and transactional
creation with its activity log. The integration suite also checks input
validation, custom login, rollback if logging fails, and protection of existing
and inactive accounts. Release build and database integration checks passed.
Visual layout, Back / Cancel and keyboard interactions still need manual checking;
the Computer Use runtime was unavailable. No database schema change was needed.

The refreshed dist/MonitorEveryPart-latest.zip includes this flow, reports, the
optional external seeder and all DLLs, and excludes config.ini. First-run users
can complete the demo account setup entirely inside the wizard.

## Previous build: admin seeder and reporting

The user subsequently authorized an admin seeder and completing Reports.
The earlier "Reports unfinished" notes below describe the previous build only.

- `seed_admin.bat` runs the packaged EXE with `--seed-admin`. After Database
  Connection is configured, this creates the requested active `admin@gmail.com`
  Admin. The existing salted SHA-256 format is used; application source stores
  only the salt and hash. Repeating the seed preserves existing passwords and
  refuses to promote or activate an existing conflicting account.
- First-admin registration remains available on an empty database. Additional
  users are managed by an Admin in Users. No public registration was added.
- Reports & Export is now visible in the sidebar. It has all 11 existing query
  definitions, inclusive dates, a 1,000-row preview, and CSV / printable HTML
  exports of the entire result. Readings and log reports retain their existing
  50,000-row query limits. Changing filters invalidates the previous snapshot.
- Exports use native Save As dialogs, preserve Unicode, quote CSV fields,
  neutralize spreadsheet formula prefixes and escape HTML text.
- No database schema change was necessary. Existing staged edits were preserved.

Validation: the Release build passed without warnings. The optional
MonitorEveryPartChecks target passed against a disposable MariaDB 10.4.32
database, which it removed afterward. It verified admin login and JWT role,
repeat seeding, changed-password preservation, refusal to promote an existing
account, all 11 queries, inclusive date boundaries, summary calculations,
empty results, and CSV / HTML escaping. The current app database was untouched.
Native Save As interactions, layout and opening exports in Excel/browser still
need a manual check because the Computer Use runtime was unavailable.

Build with `build_mingw.bat`; run the EXE inside `dist/MonitorEveryPart` with all
its DLLs. The refreshed `dist/MonitorEveryPart-latest.zip` excludes config.ini.
After configuring the database, close the app, run seed_admin.bat once, reopen
the EXE and log in with the requested demo credentials.

## Previous build handoff

The incoming working tree contained uncommitted database connection settings,
embedded SQL migrations and partial Reports data queries. CLAUDE.md and README.md
were the available project instructions; no separate Claude session handoff was found.

This continuation adds no new application feature. It registers the existing
database_setup.cpp, ui_settings.cpp and reports_data.cpp in CMake, hides the blank
sidebar entry for the unfinished Reports module, and includes the SQL migration
and sample files required by the existing developer setup script in both build packages.
The MinGW script uses two compiler jobs because an unrestricted build exhausted memory.
README.md now describes the existing in-app database setup flow.

Validation:

- build_mingw.bat completed successfully in Release mode with no compiler warnings.
- The credential-free package started and reached input idle with MSYS2 removed
  from PATH, then the test process was stopped. This is a basic startup check only.
- Direct import inspection of the executable and every bundled DLL resolved
  all non-API-set imports to package files or Windows system files. Recursive
  ntldd inspection also lists optional Windows internals as missing; that
  recursive output is not treated as a package failure.
- git diff --check passed.
- Full UI and live database workflows were not tested. The Computer Use runtime
  (node_repl) was unavailable in this session.

Deliverable: dist/MonitorEveryPart-latest.zip. Extract it before launching
MonitorEveryPart.exe. Start MySQL/XAMPP first, then use Database Connection.
No config.ini or local credentials are included in this ZIP. The existing local
dist/MonitorEveryPart/config.ini is preserved.

Reports remains unfinished: reports_data.cpp and declarations exist, but
module_reports.cpp and report_export.cpp do not. No Reports screen or exports
were implemented in this continuation, in accordance with the user's scope.
All incoming uncommitted work is preserved; no commit was created.
