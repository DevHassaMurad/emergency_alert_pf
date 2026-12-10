-- =====================================================================
-- MonitorEveryPart - database schema and seed data
--
-- Run with:  mysql -u root -p < database\schema.sql
-- WARNING: this DROPS and re-creates the database (all data is lost).
--
-- There are NO seeded users. The first Admin account is created by the
-- app itself on first run ("Create First Admin" window).
-- =====================================================================

DROP DATABASE IF EXISTS monitor_every_part;
CREATE DATABASE monitor_every_part CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci;
USE monitor_every_part;

-- ---------------------------------------------------------------------
-- System users who can log in to the app
-- password_hash = SHA-256 of (salt + password) as 64 hex characters
-- salt          = 16 random bytes as 32 hex characters
-- ---------------------------------------------------------------------
CREATE TABLE users (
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
CREATE TABLE areas (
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
CREATE TABLE sensors (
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
CREATE TABLE noise_readings (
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
CREATE TABLE units (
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
CREATE TABLE staff (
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
CREATE TABLE requests (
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
CREATE TABLE activity_log (
    id         INT AUTO_INCREMENT PRIMARY KEY,
    user_id    INT NULL,
    action     VARCHAR(50)  NOT NULL,
    details    VARCHAR(255) NULL,
    created_at DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CONSTRAINT fk_log_user FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE SET NULL
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;

-- =====================================================================
-- Seed data
-- =====================================================================

INSERT INTO areas (name, area_type, day_limit_db, night_limit_db, description) VALUES
('North Residential',  'Residential',  55, 45, 'Family homes north of the river'),
('Hospital Quarter',   'Silence Zone', 50, 45, 'City hospital and clinics'),
('East Industrial',    'Industrial',   75, 65, 'Factories and warehouses'),
('Downtown Market',    'Commercial',   65, 55, 'Shops, market stalls and offices'),
('University Campus',  'Silence Zone', 50, 45, 'Lecture halls and libraries'),
('Riverside Housing',  'Residential',  55, 45, 'Apartment blocks along the river');

INSERT INTO sensors (code, area_id, status, installed_on) VALUES
('SN-001', 1, 'Online',      '2025-01-15'),
('SN-002', 1, 'Online',      '2025-01-15'),
('SN-003', 2, 'Online',      '2025-02-01'),
('SN-004', 2, 'Online',      '2025-02-01'),
('SN-005', 3, 'Online',      '2025-03-10'),
('SN-006', 3, 'Online',      '2025-03-10'),
('SN-007', 4, 'Online',      '2025-04-05'),
('SN-008', 4, 'Online',      '2025-04-05'),
('SN-009', 5, 'Maintenance', '2025-05-20'),
('SN-010', 6, 'Online',      '2025-06-12');

INSERT INTO units (unit_code, unit_type, base_area_id, vehicle_no, status) VALUES
('AMB-01',  'Ambulance', 2, 'AMB-4471', 'Available'),
('AMB-02',  'Ambulance', 1, 'AMB-4472', 'Available'),
('FIRE-01', 'Fire',      3, 'FTR-2210', 'Available'),
('FIRE-02', 'Fire',      4, 'FTR-2211', 'Available'),
('POL-01',  'Police',    4, 'POL-7801', 'Available'),
('POL-02',  'Police',    6, 'POL-7802', 'Available'),
('POL-03',  'Police',    5, 'POL-7803', 'Available');

INSERT INTO staff (full_name, phone, staff_role, unit_id, is_on_duty) VALUES
('Daniel Brooks',  '0711000001', 'Driver',         1, 1),
('Maria Lopez',    '0711000002', 'Paramedic',      1, 1),
('Ahmed Khan',     '0711000003', 'Paramedic',      2, 0),
('Grace Chen',     '0711000004', 'Firefighter',    3, 1),
('Samuel Okoye',   '0711000005', 'Firefighter',    4, 0),
('Priya Nair',     '0711000006', 'Police Officer', 5, 1),
('Lucas Martin',   '0711000007', 'Police Officer', 6, 1),
('Emma Wilson',    '0711000008', 'Police Officer', 7, 0),
('Ravi Kumar',     '0711000009', 'Dispatcher',     NULL, 1),
('Sofia Rossi',    '0711000010', 'Dispatcher',     NULL, 0);

-- One quiet starting reading per sensor so the dashboard chart is not empty
INSERT INTO noise_readings (sensor_id, level_db, recorded_at, is_violation) VALUES
(1, 42.5, NOW() - INTERVAL 10 MINUTE, 0),
(2, 44.0, NOW() - INTERVAL 10 MINUTE, 0),
(3, 40.2, NOW() - INTERVAL 10 MINUTE, 0),
(4, 41.8, NOW() - INTERVAL 10 MINUTE, 0),
(5, 61.0, NOW() - INTERVAL 10 MINUTE, 0),
(6, 58.4, NOW() - INTERVAL 10 MINUTE, 0),
(7, 52.3, NOW() - INTERVAL 10 MINUTE, 0),
(8, 50.9, NOW() - INTERVAL 10 MINUTE, 0),
(9, 39.5, NOW() - INTERVAL 10 MINUTE, 0),
(10, 43.1, NOW() - INTERVAL 10 MINUTE, 0);
