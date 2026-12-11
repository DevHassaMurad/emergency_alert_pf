// resource.h
// IDs of the resources inside the exe (shared by app.rc and the C++ code).
#pragma once

// The MonitorEveryPart logo (resources\app.ico, made by resources\make_logo.ps1)
#define IDI_APP_ICON 101

// SQL files built into the exe (RCDATA = raw bytes), run by database_setup.cpp.
// Migrations: one id per file, in order. Never reuse or change an old one.
#define IDR_MIGRATION_001 201
// Optional sample areas, sensors, units and staff
#define IDR_SAMPLE_DATA   290
