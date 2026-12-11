-- =====================================================================
-- MonitorEveryPart - FULL RESET of the database (for developers).
--
-- Normal users never need this file: the app creates and updates its
-- database itself (login window > Database Settings > Create / Update
-- Database), using the same migration files, which are built into the exe.
--
-- Run it from the PROJECT folder (the SOURCE paths are relative to it):
--     mysql -u root -p < database\schema.sql
-- WARNING: this DROPS the database monitor_every_part (all data is lost).
-- There are NO user accounts: the app asks for the first Admin on start.
--
-- When you add a migration (database\migrations\00N_name.sql), add one
-- SOURCE line and one INSERT row below, and register it in
-- src\database_setup.cpp and resources\app.rc.
-- =====================================================================

DROP DATABASE IF EXISTS monitor_every_part;
CREATE DATABASE monitor_every_part CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE monitor_every_part;

-- Which migrations this database already has (same table the app creates)
CREATE TABLE schema_migrations (
    version    INT PRIMARY KEY,
    name       VARCHAR(100) NOT NULL,
    applied_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

SOURCE database/migrations/001_create_tables.sql;
INSERT INTO schema_migrations (version, name) VALUES (1, 'Create tables');

-- Sample areas, sensors, units and staff
SOURCE database/sample_data.sql;
