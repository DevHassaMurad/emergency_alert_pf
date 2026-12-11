-- =====================================================================
-- Sample data: 6 areas, 10 sensors, 7 units, 10 staff members and one
-- quiet starting reading per sensor (so the dashboard chart is not empty).
--
-- Built into MonitorEveryPart.exe. The Database Connection window runs it
-- only when "Add sample data" is ticked AND the areas, sensors, units and
-- staff tables are all empty. It never creates user accounts.
--
-- Foreign keys are looked up by name/code (not by id 1, 2, 3...), so this
-- also works on a database whose AUTO_INCREMENT counters are not at 1.
-- Same rules as the migration files: ";" at the end of a line, "--" comments.
-- =====================================================================

INSERT INTO areas (name, area_type, day_limit_db, night_limit_db, description) VALUES
('North Residential',  'Residential',  55, 45, 'Family homes north of the river'),
('Hospital Quarter',   'Silence Zone', 50, 45, 'City hospital and clinics'),
('East Industrial',    'Industrial',   75, 65, 'Factories and warehouses'),
('Downtown Market',    'Commercial',   65, 55, 'Shops, market stalls and offices'),
('University Campus',  'Silence Zone', 50, 45, 'Lecture halls and libraries'),
('Riverside Housing',  'Residential',  55, 45, 'Apartment blocks along the river');

INSERT INTO sensors (code, area_id, status, installed_on) VALUES
('SN-001', (SELECT id FROM areas WHERE name = 'North Residential'), 'Online',      '2025-01-15'),
('SN-002', (SELECT id FROM areas WHERE name = 'North Residential'), 'Online',      '2025-01-15'),
('SN-003', (SELECT id FROM areas WHERE name = 'Hospital Quarter'),  'Online',      '2025-02-01'),
('SN-004', (SELECT id FROM areas WHERE name = 'Hospital Quarter'),  'Online',      '2025-02-01'),
('SN-005', (SELECT id FROM areas WHERE name = 'East Industrial'),   'Online',      '2025-03-10'),
('SN-006', (SELECT id FROM areas WHERE name = 'East Industrial'),   'Online',      '2025-03-10'),
('SN-007', (SELECT id FROM areas WHERE name = 'Downtown Market'),   'Online',      '2025-04-05'),
('SN-008', (SELECT id FROM areas WHERE name = 'Downtown Market'),   'Online',      '2025-04-05'),
('SN-009', (SELECT id FROM areas WHERE name = 'University Campus'), 'Maintenance', '2025-05-20'),
('SN-010', (SELECT id FROM areas WHERE name = 'Riverside Housing'), 'Online',      '2025-06-12');

INSERT INTO units (unit_code, unit_type, base_area_id, vehicle_no, status) VALUES
('AMB-01',  'Ambulance', (SELECT id FROM areas WHERE name = 'Hospital Quarter'),  'AMB-4471', 'Available'),
('AMB-02',  'Ambulance', (SELECT id FROM areas WHERE name = 'North Residential'), 'AMB-4472', 'Available'),
('FIRE-01', 'Fire',      (SELECT id FROM areas WHERE name = 'East Industrial'),   'FTR-2210', 'Available'),
('FIRE-02', 'Fire',      (SELECT id FROM areas WHERE name = 'Downtown Market'),   'FTR-2211', 'Available'),
('POL-01',  'Police',    (SELECT id FROM areas WHERE name = 'Downtown Market'),   'POL-7801', 'Available'),
('POL-02',  'Police',    (SELECT id FROM areas WHERE name = 'Riverside Housing'), 'POL-7802', 'Available'),
('POL-03',  'Police',    (SELECT id FROM areas WHERE name = 'University Campus'), 'POL-7803', 'Available');

INSERT INTO staff (full_name, phone, staff_role, unit_id, is_on_duty) VALUES
('Daniel Brooks', '0711000001', 'Driver',         (SELECT id FROM units WHERE unit_code = 'AMB-01'),  1),
('Maria Lopez',   '0711000002', 'Paramedic',      (SELECT id FROM units WHERE unit_code = 'AMB-01'),  1),
('Ahmed Khan',    '0711000003', 'Paramedic',      (SELECT id FROM units WHERE unit_code = 'AMB-02'),  0),
('Grace Chen',    '0711000004', 'Firefighter',    (SELECT id FROM units WHERE unit_code = 'FIRE-01'), 1),
('Samuel Okoye',  '0711000005', 'Firefighter',    (SELECT id FROM units WHERE unit_code = 'FIRE-02'), 0),
('Priya Nair',    '0711000006', 'Police Officer', (SELECT id FROM units WHERE unit_code = 'POL-01'),  1),
('Lucas Martin',  '0711000007', 'Police Officer', (SELECT id FROM units WHERE unit_code = 'POL-02'),  1),
('Emma Wilson',   '0711000008', 'Police Officer', (SELECT id FROM units WHERE unit_code = 'POL-03'),  0),
('Ravi Kumar',    '0711000009', 'Dispatcher',     NULL, 1),
('Sofia Rossi',   '0711000010', 'Dispatcher',     NULL, 0);

-- One quiet starting reading per sensor, ten minutes ago
INSERT INTO noise_readings (sensor_id, level_db, recorded_at, is_violation)
SELECT id,
       CASE code WHEN 'SN-001' THEN 42.5 WHEN 'SN-002' THEN 44.0 WHEN 'SN-003' THEN 40.2
                 WHEN 'SN-004' THEN 41.8 WHEN 'SN-005' THEN 61.0 WHEN 'SN-006' THEN 58.4
                 WHEN 'SN-007' THEN 52.3 WHEN 'SN-008' THEN 50.9 WHEN 'SN-009' THEN 39.5
                 ELSE 43.1 END,
       NOW() - INTERVAL 10 MINUTE, 0
FROM sensors;
