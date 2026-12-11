-- =====================================================================
-- Migration 001 - create all tables of MonitorEveryPart.
--
-- This file is built into MonitorEveryPart.exe (resources\app.rc) and is
-- run by the "Create / Update Database" button in the Database Connection
-- window. "IF NOT EXISTS" makes it safe on a database that already has
-- the tables: nothing is deleted or changed then.
--
-- Rules for migration files (the app splits them into statements):
--   - every statement ends with ";" at the end of a line
--   - comment lines start with "--"
--   - never change an old migration: add a new numbered file instead
-- =====================================================================

-- ---------------------------------------------------------------------
-- System users who can log in to the app
-- password_hash = SHA-256 of (salt + password) as 64 hex characters
-- salt          = 16 random bytes as 32 hex characters
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS users (
    id            INT AUTO_INCREMENT PRIMARY KEY,
    full_name     VARCHAR(100) NOT NULL,
    username      VARCHAR(20)  NOT NULL UNIQUE,
    password_hash CHAR(64)     NOT NULL,
    salt          CHAR(32)     NOT NULL,
    role          ENUM('Admin','Operator','Viewer') NOT NULL DEFAULT 'Viewer',
    is_active     TINYINT      NOT NULL DEFAULT 1,
    created_at    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- City areas with their day and night noise limits (dB)
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS areas (
    id             INT AUTO_INCREMENT PRIMARY KEY,
    name           VARCHAR(80) NOT NULL UNIQUE,
    area_type      ENUM('Residential','Commercial','Industrial','Silence Zone') NOT NULL,
    day_limit_db   INT NOT NULL,
    night_limit_db INT NOT NULL,
    description    VARCHAR(255) NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- Noise sensors installed in areas
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS sensors (
    id           INT AUTO_INCREMENT PRIMARY KEY,
    code         VARCHAR(20) NOT NULL UNIQUE,
    area_id      INT NOT NULL,
    status       ENUM('Online','Offline','Maintenance') NOT NULL DEFAULT 'Online',
    installed_on DATE NOT NULL,
    CONSTRAINT fk_sensors_area FOREIGN KEY (area_id) REFERENCES areas(id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- Noise readings. Deleting a sensor also deletes its readings (CASCADE).
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS noise_readings (
    id           INT AUTO_INCREMENT PRIMARY KEY,
    sensor_id    INT NOT NULL,
    level_db     DECIMAL(5,1) NOT NULL,
    recorded_at  DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    is_violation TINYINT NOT NULL DEFAULT 0,
    INDEX idx_readings_sensor (sensor_id, id),
    CONSTRAINT fk_readings_sensor FOREIGN KEY (sensor_id) REFERENCES sensors(id) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- Response units (vehicles)
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS units (
    id           INT AUTO_INCREMENT PRIMARY KEY,
    unit_code    VARCHAR(20) NOT NULL UNIQUE,
    unit_type    ENUM('Ambulance','Fire','Police') NOT NULL,
    base_area_id INT NOT NULL,
    vehicle_no   VARCHAR(20) NOT NULL,
    status       ENUM('Available','Dispatched','On Scene','Out of Service') NOT NULL DEFAULT 'Available',
    CONSTRAINT fk_units_area FOREIGN KEY (base_area_id) REFERENCES areas(id)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- Staff members. unit_id is NULL when the person is not in a unit.
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS staff (
    id         INT AUTO_INCREMENT PRIMARY KEY,
    full_name  VARCHAR(100) NOT NULL,
    phone      VARCHAR(15)  NOT NULL,
    staff_role ENUM('Driver','Paramedic','Firefighter','Police Officer','Dispatcher') NOT NULL,
    unit_id    INT NULL,
    is_on_duty TINYINT NOT NULL DEFAULT 0,
    CONSTRAINT fk_staff_unit FOREIGN KEY (unit_id) REFERENCES units(id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- Emergency requests. request_no (REQ-0001 ...) is filled in by the app
-- right after the insert, inside the same transaction.
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS requests (
    id               INT AUTO_INCREMENT PRIMARY KEY,
    request_no       VARCHAR(12) NULL UNIQUE,
    request_type     ENUM('Gunshot','Explosion','Vehicle Collision','Glass Break','Scream / Distress',
                          'Fire Alarm','Noise Violation','Medical','Other') NOT NULL,
    severity         ENUM('Low','Medium','High','Critical') NOT NULL,
    area_id          INT NOT NULL,
    caller_name      VARCHAR(100) NULL,
    caller_phone     VARCHAR(15)  NULL,
    description      TEXT NULL,
    source           ENUM('Phone Call','Walk-in','Sensor') NOT NULL,
    status           ENUM('New','Dispatched','On Scene','Resolved','False Alarm') NOT NULL DEFAULT 'New',
    assigned_unit_id INT NULL,
    created_by       INT NULL,
    created_at       DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    dispatched_at    DATETIME NULL,
    arrived_at       DATETIME NULL,
    resolved_at      DATETIME NULL,
    CONSTRAINT fk_requests_area FOREIGN KEY (area_id) REFERENCES areas(id),
    CONSTRAINT fk_requests_unit FOREIGN KEY (assigned_unit_id) REFERENCES units(id) ON DELETE SET NULL,
    CONSTRAINT fk_requests_user FOREIGN KEY (created_by) REFERENCES users(id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- ---------------------------------------------------------------------
-- Activity log: who did what and when
-- ---------------------------------------------------------------------
CREATE TABLE IF NOT EXISTS activity_log (
    id         INT AUTO_INCREMENT PRIMARY KEY,
    user_id    INT NULL,
    action     VARCHAR(50)  NOT NULL,
    details    VARCHAR(255) NULL,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_log_user FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

