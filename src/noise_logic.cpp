// =====================================================================
// noise_logic.cpp
// The "business rules" of the Noise Monitor (no window code here):
//   - save a reading and decide if it is a violation (day or night limit)
//   - after 3 violations in a row from one sensor, create a
//     "Noise Violation" request automatically (if the area has none open)
//   - one tick of the simulation: a random reading for every Online sensor
// =====================================================================
#include "app_state.h"
#include "auth.h"
#include "modules.h"

#include <cstdlib>

// Checks the last 3 readings of a sensor. If all 3 are violations and the
// area has no open Noise Violation request yet, creates one.
// sensorId/areaId: where the reading came from, sensorCode: for the text,
// levelDb/limitDb: the last reading and limit, autoRequestNo: receives the new
// request number ("" if none was created). Returns false on a database error.
static bool checkRepeatedViolations(const std::string& sensorId, int areaId, const std::string& sensorCode,
                                    double levelDb, int limitDb, std::string& autoRequestNo) {
    std::vector<DbRow> rows;
    // Prepared statements prevent SQL injection.
    if (!appState.db.query("SELECT is_violation FROM noise_readings WHERE sensor_id = ? ORDER BY id DESC LIMIT 3",
                           {sensorId}, rows)) {
        return false;
    }
    if (rows.size() < 3) {
        return true;
    }
    for (const DbRow& row : rows) {
        if (row[0] != "1") {
            return true;  // not 3 in a row
        }
    }
    std::string openCount;
    if (!appState.db.queryValue(
            "SELECT COUNT(*) FROM requests WHERE area_id = ? AND request_type = 'Noise Violation' "
            "AND status IN ('New','Dispatched','On Scene')", {std::to_string(areaId)}, openCount)) {
        return false;
    }
    if (openCount != "0") {
        return true;  // the area already has an open Noise Violation request
    }
    RequestInput input;
    input.requestType = "Noise Violation";
    input.severity = "Low";
    input.areaId = areaId;
    input.callerName = "Sensor " + sensorCode;
    input.callerPhone = "";
    input.source = "Sensor";
    input.description = "Automatic request: sensor " + sensorCode + " recorded 3 violations in a row. "
                        "Last reading " + formatDecimal(levelDb, 1) + " dB, limit " + std::to_string(limitDb) + " dB.";
    if (!insertRequest(input, autoRequestNo)) {
        return false;
    }
    logActivity(appState, "Create Request", autoRequestNo + " created automatically by sensor " + sensorCode);
    return true;
}

// Saves one noise reading and checks it against the area's current limit.
// Night limits apply from 22:00 to 06:00.
// sensorId: the sensor, levelDb: the measured level,
// autoRequestNo: receives a request number if one was created automatically.
// Returns false on a database error.
bool saveNoiseReading(int sensorId, double levelDb, std::string& autoRequestNo) {
    autoRequestNo.clear();
    std::string sensor = std::to_string(sensorId);
    std::vector<DbRow> rows;
    // Prepared statement prevents SQL injection.
    if (!appState.db.query("SELECT s.area_id, a.day_limit_db, a.night_limit_db, s.code "
                           "FROM sensors s JOIN areas a ON a.id = s.area_id WHERE s.id = ?", {sensor}, rows) ||
        rows.empty()) {
        return false;
    }
    int areaId = std::atoi(rows[0][0].c_str());
    int limitDb = std::atoi((isNightTime() ? rows[0][2] : rows[0][1]).c_str());
    bool isViolation = levelDb > limitDb;

    if (!appState.db.execute("INSERT INTO noise_readings (sensor_id, level_db, recorded_at, is_violation) "
                             "VALUES (?, ?, NOW(), ?)",
                             {sensor, formatDecimal(levelDb, 1), isViolation ? "1" : "0"})) {
        return false;
    }
    if (isViolation) {
        return checkRepeatedViolations(sensor, areaId, rows[0][3], levelDb, limitDb, autoRequestNo);
    }
    return true;
}

// Returns the normal noise level of an area type, used by the simulation.
static double getBaseLevel(const std::string& areaType) {
    if (areaType == "Commercial") return 62.0;
    if (areaType == "Industrial") return 70.0;
    if (areaType == "Silence Zone") return 46.0;
    return 50.0;  // Residential
}

// Makes a random reading: base level plus or minus 8 dB, with an occasional loud spike.
static double makeRandomLevel(const std::string& areaType) {
    double level = getBaseLevel(areaType);
    level += (rand() % 161 - 80) / 10.0;  // a random number from -8.0 to +8.0
    if (rand() % 12 == 0) {
        level += 15 + rand() % 16;        // about 1 in 12 readings is a loud spike (+15..+30 dB)
    }
    if (level < 20.0) level = 20.0;
    if (level > 140.0) level = 140.0;
    return level;
}

// One simulation step (called every 3 seconds by the timer): inserts a
// random reading for every Online sensor.
// autoRequestsText: receives the numbers of requests that were created automatically.
// Returns false on a database error.
bool runSimulationTick(std::string& autoRequestsText) {
    autoRequestsText.clear();
    std::vector<DbRow> sensors;
    if (!appState.db.query("SELECT s.id, a.area_type FROM sensors s JOIN areas a ON a.id = s.area_id "
                           "WHERE s.status = 'Online'", {}, sensors)) {
        return false;
    }
    for (const DbRow& sensor : sensors) {
        std::string newRequestNo;
        double level = makeRandomLevel(sensor[1]);
        if (!saveNoiseReading(std::atoi(sensor[0].c_str()), level, newRequestNo)) {
            return false;
        }
        if (!newRequestNo.empty()) {
            autoRequestsText += (autoRequestsText.empty() ? "" : ", ") + newRequestNo;
        }
    }
    return true;
}
