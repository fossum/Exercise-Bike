#ifdef ARDUINO
#include <Arduino.h>
#endif
#include <cstring>
#include <string>
#include <vector>
#include <unity.h>

#include "ble_server_manager.h"
#include "fitness_ble.h"

namespace {

uint16_t readLE16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

int16_t readLE16S(const uint8_t* p) {
    return static_cast<int16_t>(readLE16(p));
}

uint32_t readLE32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

struct SessionHarness {
    FitnessSession session;
    std::vector<std::vector<uint8_t>> cpResponses;
    std::vector<std::vector<uint8_t>> ftmsStatus;
    std::vector<std::vector<uint8_t>> indoorBike;
    std::vector<std::vector<uint8_t>> cps;
    std::vector<std::vector<uint8_t>> csc;
    std::vector<std::string> logs;
    int lastLevel = -1;
    int levelCallbacks = 0;

    SessionHarness() {
        FitnessSession::Transports t;
        t.indicateControlPoint = [this](const uint8_t* d, size_t n) {
            cpResponses.emplace_back(d, d + n);
        };
        t.notifyFtmsStatus = [this](const uint8_t* d, size_t n) {
            ftmsStatus.emplace_back(d, d + n);
        };
        t.notifyIndoorBikeData = [this](const uint8_t* d, size_t n) {
            indoorBike.emplace_back(d, d + n);
        };
        t.notifyCpsMeasurement = [this](const uint8_t* d, size_t n) {
            cps.emplace_back(d, d + n);
        };
        t.notifyCscMeasurement = [this](const uint8_t* d, size_t n) {
            csc.emplace_back(d, d + n);
        };
        t.logLine = [this](const char* msg) {
            logs.emplace_back(msg);
        };
        session.setTransports(t);
        session.onTargetResistanceChanged([this](int lvl) {
            lastLevel = lvl;
            levelCallbacks++;
        });
    }
};

} // namespace

void setUp(void) {}
void tearDown(void) {}

void test_ble_adv_builder_pdu_budgets_and_uuids(void) {
    uint8_t adv[BleAdvBuilder::kMaxLegacyAdvPduBytes] = {};
    size_t advLen = BleAdvBuilder::buildPrimaryAdvPayload(adv);
    TEST_ASSERT_EQUAL_UINT(29, advLen);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(31, advLen);

    // Flags: 0x02 0x01 0x06
    TEST_ASSERT_EQUAL_UINT8(0x02, adv[0]);
    TEST_ASSERT_EQUAL_UINT8(0x01, adv[1]);
    TEST_ASSERT_EQUAL_UINT8(0x06, adv[2]);

    // 128-bit UUID AD header: len=17, type=0x07
    TEST_ASSERT_EQUAL_UINT8(0x11, adv[3]);
    TEST_ASSERT_EQUAL_UINT8(0x07, adv[4]);
    // Last 4 bytes of LE UUID correspond to leading 0bf669f0
    TEST_ASSERT_EQUAL_UINT8(0xf0, adv[17]);
    TEST_ASSERT_EQUAL_UINT8(0x69, adv[18]);
    TEST_ASSERT_EQUAL_UINT8(0xf6, adv[19]);
    TEST_ASSERT_EQUAL_UINT8(0x0b, adv[20]);

    // 16-bit UUIDs: len=7, type=0x03, 0x1826, 0x1818, 0x1816
    TEST_ASSERT_EQUAL_UINT8(0x07, adv[21]);
    TEST_ASSERT_EQUAL_UINT8(0x03, adv[22]);
    TEST_ASSERT_EQUAL_UINT16(0x1826, readLE16(&adv[23]));
    TEST_ASSERT_EQUAL_UINT16(0x1818, readLE16(&adv[25]));
    TEST_ASSERT_EQUAL_UINT16(0x1816, readLE16(&adv[27]));

    // Scan response with default Echelon name (15 chars) => 7 + 17 = 24 bytes
    uint8_t scan[BleAdvBuilder::kMaxLegacyAdvPduBytes] = {};
    size_t scanLen = BleAdvBuilder::buildScanResponsePayload("ECHEX-5s-109843", scan);
    TEST_ASSERT_EQUAL_UINT(24, scanLen);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(31, scanLen);
    // FTMS Service Data: len=6, type=0x16, UUID=0x1826, flags=0x01, type=0x0020
    TEST_ASSERT_EQUAL_UINT8(0x06, scan[0]);
    TEST_ASSERT_EQUAL_UINT8(0x16, scan[1]);
    TEST_ASSERT_EQUAL_UINT16(0x1826, readLE16(&scan[2]));
    TEST_ASSERT_EQUAL_UINT8(0x01, scan[4]);
    TEST_ASSERT_EQUAL_UINT16(0x0020, readLE16(&scan[5]));
    // Complete Local Name
    TEST_ASSERT_EQUAL_UINT8(16, scan[7]);
    TEST_ASSERT_EQUAL_UINT8(0x09, scan[8]);

    // Oversized name truncates cleanly to Shortened Local Name (0x08) and stays <= 31 B
    uint8_t longScan[BleAdvBuilder::kMaxLegacyAdvPduBytes] = {};
    size_t longLen = BleAdvBuilder::buildScanResponsePayload(
        "THIS-IS-A-VERY-LONG-EXERCISE-BIKE-NAME", longScan);
    TEST_ASSERT_EQUAL_UINT(31, longLen);
    TEST_ASSERT_EQUAL_UINT8(0x08, longScan[8]);
}

void test_fitness_estimator_power_speed_erg_and_simulation(void) {
    FitnessEstimator est;

    // 0 RPM always produces 0 W and 0.00 km/h across all levels
    for (int lvl = 1; lvl <= 32; lvl++) {
        TEST_ASSERT_EQUAL_UINT16(0, est.estimatePowerW(lvl, 0));
    }
    TEST_ASSERT_EQUAL_UINT16(0, est.estimateSpeedCentiKmh(200, 0));
    TEST_ASSERT_EQUAL_UINT16(0, est.estimateSpeedCentiKmh(0, 80));

    // Monotonic increase with resistance at fixed cadence
    uint16_t prevW = 0;
    for (int lvl = 1; lvl <= 32; lvl++) {
        uint16_t w = est.estimatePowerW(lvl, 80);
        TEST_ASSERT_GREATER_THAN_UINT16(prevW, w);
        TEST_ASSERT_LESS_OR_EQUAL_UINT16(est.getConfig().maxPowerW, w);
        prevW = w;
    }

    // Monotonic increase with cadence at fixed resistance
    prevW = 0;
    for (uint16_t rpm = 40; rpm <= 120; rpm += 10) {
        uint16_t w = est.estimatePowerW(16, rpm);
        TEST_ASSERT_GREATER_THAN_UINT16(prevW, w);
        prevW = w;
    }

    // Speed increases with power
    uint16_t speedLow = est.estimateSpeedCentiKmh(100, 80);
    uint16_t speedHigh = est.estimateSpeedCentiKmh(300, 80);
    TEST_ASSERT_GREATER_THAN_UINT16(speedLow, speedHigh);

    // ERG solver holds current level when cadence is 0 RPM
    TEST_ASSERT_EQUAL_INT(14, est.solveErgLevel(200, 0, 14));

    // ERG solver increases resistance when cadence drops at same target power
    int lvlAt90 = est.solveErgLevel(200, 90, 1);
    int lvlAt70 = est.solveErgLevel(200, 70, lvlAt90);
    TEST_ASSERT_GREATER_THAN_INT(lvlAt90, lvlAt70);

    // Simulation grade mapping is monotonic and bounded 1..32
    int simDown = est.mapSimulationToLevel(0, -500, 40, 51);  // -5.00%
    int simFlat = est.mapSimulationToLevel(0, 0, 40, 51);     //  0.00%
    int simHill = est.mapSimulationToLevel(0, 600, 40, 51);   // +6.00%
    int simMax  = est.mapSimulationToLevel(0, 1500, 40, 51);  // +15.00%
    TEST_ASSERT_EQUAL_INT(1, simDown);
    TEST_ASSERT_GREATER_THAN_INT(simDown, simFlat);
    TEST_ASSERT_GREATER_THAN_INT(simFlat, simHill);
    TEST_ASSERT_EQUAL_INT(32, simMax);
}

void test_fitness_protocol_encoders_and_crank_event_time(void) {
    // FTMS Feature (0x2ACC)
    uint8_t ftmsFeat[8];
    TEST_ASSERT_EQUAL_UINT(8, FitnessProtocol::buildFtmsFeature(ftmsFeat));
    TEST_ASSERT_EQUAL_HEX32(0x00004082UL, readLE32(&ftmsFeat[0]));
    TEST_ASSERT_EQUAL_HEX32(0x0000200CUL, readLE32(&ftmsFeat[4]));

    // Supported Resistance Range (0x2AD6): 10..320 step 10 (0.1 resolution)
    uint8_t resRange[6];
    TEST_ASSERT_EQUAL_UINT(6, FitnessProtocol::buildSupportedResistanceRange(resRange));
    TEST_ASSERT_EQUAL_INT16(10, readLE16S(&resRange[0]));
    TEST_ASSERT_EQUAL_INT16(320, readLE16S(&resRange[2]));
    TEST_ASSERT_EQUAL_UINT16(10, readLE16(&resRange[4]));

    // Supported Power Range (0x2AD8): 0..1000 step 1
    uint8_t pwrRange[6];
    TEST_ASSERT_EQUAL_UINT(6, FitnessProtocol::buildSupportedPowerRange(1000, pwrRange));
    TEST_ASSERT_EQUAL_INT16(0, readLE16S(&pwrRange[0]));
    TEST_ASSERT_EQUAL_INT16(1000, readLE16S(&pwrRange[2]));
    TEST_ASSERT_EQUAL_UINT16(1, readLE16(&pwrRange[4]));

    // Indoor Bike Data (0x2AD2): level 16, 80 RPM, 180 W, 28.50 km/h
    uint8_t ibd[10];
    TEST_ASSERT_EQUAL_UINT(10, FitnessProtocol::buildIndoorBikeData(2850, 80, 16, 180, ibd));
    TEST_ASSERT_EQUAL_HEX16(0x0064, readLE16(&ibd[0]));
    TEST_ASSERT_EQUAL_UINT16(2850, readLE16(&ibd[2]));
    TEST_ASSERT_EQUAL_UINT16(160, readLE16(&ibd[4]));
    TEST_ASSERT_EQUAL_INT16(16, readLE16S(&ibd[6]));
    TEST_ASSERT_EQUAL_INT16(180, readLE16S(&ibd[8]));

    // CPS Measurement (0x2A63): 150 W, 42 revs, t = 5000 ms => 5120 ticks
    uint8_t cpsBuf[8];
    TEST_ASSERT_EQUAL_UINT(8, FitnessProtocol::buildCpsMeasurement(150, 42, 5000, cpsBuf));
    TEST_ASSERT_EQUAL_HEX16(0x0020, readLE16(&cpsBuf[0]));
    TEST_ASSERT_EQUAL_INT16(150, readLE16S(&cpsBuf[2]));
    TEST_ASSERT_EQUAL_UINT16(42, readLE16(&cpsBuf[4]));
    TEST_ASSERT_EQUAL_UINT16(5120, readLE16(&cpsBuf[6]));

    // CSC Measurement (0x2A5B): 100 revs, t = 10000 ms => 10240 ticks; uint16 wraparound check
    uint8_t cscBuf[5];
    TEST_ASSERT_EQUAL_UINT(5, FitnessProtocol::buildCscMeasurement(100, 10000, cscBuf));
    TEST_ASSERT_EQUAL_HEX8(0x02, cscBuf[0]);
    TEST_ASSERT_EQUAL_UINT16(100, readLE16(&cscBuf[1]));
    TEST_ASSERT_EQUAL_UINT16(10240, readLE16(&cscBuf[3]));

    // Wraparound: 65537 revs => 1, 64000 ms => (64000 * 1024 / 1000) & 0xFFFF == 0
    TEST_ASSERT_EQUAL_UINT(5, FitnessProtocol::buildCscMeasurement(65537, 64000, cscBuf));
    TEST_ASSERT_EQUAL_UINT16(1, readLE16(&cscBuf[1]));
    TEST_ASSERT_EQUAL_UINT16(0, readLE16(&cscBuf[3]));

    // Feature & location characteristics
    uint8_t cpsFeat[4], cscFeat[2], loc[1];
    TEST_ASSERT_EQUAL_UINT(4, FitnessProtocol::buildCpsFeature(cpsFeat));
    TEST_ASSERT_EQUAL_HEX32(0x00000008UL, readLE32(cpsFeat));
    TEST_ASSERT_EQUAL_UINT(2, FitnessProtocol::buildCscFeature(cscFeat));
    TEST_ASSERT_EQUAL_HEX16(0x0002, readLE16(cscFeat));
    TEST_ASSERT_EQUAL_UINT(1, FitnessProtocol::buildSensorLocation(loc));
    TEST_ASSERT_EQUAL_HEX8(0x05, loc[0]);
}

void test_fitness_control_point_modes_and_error_handling(void) {
    SessionHarness h;

    // 1. Target Resistance before Request Control -> Control Not Permitted (0x05)
    uint8_t setRes20[3] = {FitnessProtocol::kOpSetTargetResistance, 200, 0}; // 20.0
    h.session.handleControlPointWrite(setRes20, sizeof(setRes20), 1, 1000, 10, 80);
    TEST_ASSERT_EQUAL_UINT(1, h.cpResponses.size());
    TEST_ASSERT_EQUAL_HEX8(0x80, h.cpResponses[0][0]);
    TEST_ASSERT_EQUAL_HEX8(0x04, h.cpResponses[0][1]);
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResControlNotPermitted, h.cpResponses[0][2]);
    TEST_ASSERT_EQUAL_INT(0, h.levelCallbacks);

    // 2. Request Control (0x00) -> Success (0x01)
    uint8_t reqCtrl[1] = {FitnessProtocol::kOpRequestControl};
    h.session.handleControlPointWrite(reqCtrl, sizeof(reqCtrl), 1, 1100, 10, 80);
    TEST_ASSERT_TRUE(h.session.hasControl());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResSuccess, h.cpResponses.back()[2]);

    // 3. Set Target Resistance Level (0x04) to 20.0 -> level 20 + Status 0x07
    h.session.handleControlPointWrite(setRes20, sizeof(setRes20), 1, 1200, 10, 80);
    TEST_ASSERT_EQUAL_INT(20, h.lastLevel);
    TEST_ASSERT_EQUAL_INT(1, h.levelCallbacks);
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResSuccess, h.cpResponses.back()[2]);
    TEST_ASSERT_EQUAL_UINT(1, h.ftmsStatus.size());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kStatusTargetResistanceChanged, h.ftmsStatus.back()[0]);
    TEST_ASSERT_EQUAL_INT16(200, readLE16S(&h.ftmsStatus.back()[1]));

    // 4. Set Target Power (0x05, ERG) to 200 W at 90 RPM, then cadence drops to 70 RPM
    uint8_t setErg200[3] = {FitnessProtocol::kOpSetTargetPower, 200, 0};
    h.session.handleControlPointWrite(setErg200, sizeof(setErg200), 1, 2000, 20, 90);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ErgPower),
                          static_cast<int>(h.session.getControlMode()));
    TEST_ASSERT_EQUAL_UINT16(200, h.session.getErgTargetPowerW());
    int levelAt90 = h.lastLevel;

    FitnessSession::Subscriptions subs;
    subs.indoorBikeData = true;
    subs.cpsMeasurement = true;
    subs.cscMeasurement = true;
    h.session.tick(3000, subs, levelAt90, 70, 50, 2900);
    TEST_ASSERT_GREATER_THAN_INT(levelAt90, h.lastLevel);

    // External override (e.g., physical rotary knob) cancels ERG mode
    h.session.onExternalResistanceOverride();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ManualLevel),
                          static_cast<int>(h.session.getControlMode()));

    // 5. Indoor Bike Simulation (0x11) with +6.00% grade (600 = 0x0258 LE)
    uint8_t simHill[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 0x58, 0x02, 40, 51};
    h.session.handleControlPointWrite(simHill, sizeof(simHill), 1, 4000, 10, 80);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::Simulation),
                          static_cast<int>(h.session.getControlMode()));
    TEST_ASSERT_GREATER_THAN_INT(10, h.lastLevel);
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kStatusSimParamsChanged, h.ftmsStatus.back()[0]);

    // 6. Unsupported opcode (0x13) and truncated payload (0x11 len 3)
    uint8_t unsupported[1] = {0x13};
    h.session.handleControlPointWrite(unsupported, sizeof(unsupported), 1, 4100, 15, 80);
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResOpCodeNotSupported, h.cpResponses.back()[2]);

    uint8_t truncatedSim[3] = {FitnessProtocol::kOpSetIndoorBikeSim, 0, 0};
    h.session.handleControlPointWrite(truncatedSim, sizeof(truncatedSim), 1, 4200, 15, 80);
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResInvalidParameter, h.cpResponses.back()[2]);

    // 7. Non-owner client disconnect (connId=2, remaining=1) preserves FTMS control
    h.session.onClientDisconnect(2, 1);
    TEST_ASSERT_TRUE(h.session.hasControl());

    // Owner client disconnect (connId=1, remaining=1) releases FTMS control
    h.session.onClientDisconnect(1, 1);
    TEST_ASSERT_FALSE(h.session.hasControl());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ManualLevel),
                          static_cast<int>(h.session.getControlMode()));
}

void test_fitness_subscription_gating_and_queue_bounds(void) {
    SessionHarness h;
    FitnessSession::Subscriptions unsub;
    h.session.tick(1000, unsub, 12, 80, 10, 900);
    h.session.tick(2000, unsub, 12, 80, 12, 1900);
    TEST_ASSERT_EQUAL_UINT(0, h.indoorBike.size());
    TEST_ASSERT_EQUAL_UINT(0, h.cps.size());
    TEST_ASSERT_EQUAL_UINT(0, h.csc.size());

    // Subscribe to CSC only -> only CSC emits at 1 Hz
    FitnessSession::Subscriptions cscOnly;
    cscOnly.cscMeasurement = true;
    h.session.tick(3000, cscOnly, 12, 0, 100, 10000);
    h.session.tick(3500, cscOnly, 12, 0, 100, 10000); // < 1000ms -> no emit
    h.session.tick(4000, cscOnly, 12, 0, 100, 10000); // 1000ms -> emit
    TEST_ASSERT_EQUAL_UINT(0, h.indoorBike.size());
    TEST_ASSERT_EQUAL_UINT(0, h.cps.size());
    TEST_ASSERT_EQUAL_UINT(2, h.csc.size());
    // Stationary CSC packets report identical revolutions & event time
    TEST_ASSERT_EQUAL_UINT8_ARRAY(h.csc[0].data(), h.csc[1].data(), 5);

    // Queue bounds check
    FitnessControlQueue q;
    uint8_t ok[1] = {0x00};
    uint8_t tooBig[FitnessProtocol::kMaxControlFrameLen + 1] = {};
    TEST_ASSERT_FALSE(q.push(nullptr, 1, 0));
    TEST_ASSERT_FALSE(q.push(ok, 0, 0));
    TEST_ASSERT_FALSE(q.push(tooBig, sizeof(tooBig), 0));
    TEST_ASSERT_EQUAL_UINT32(3, q.takeDroppedCount());

    TEST_ASSERT_TRUE(q.push(ok, 1, 7));
    FitnessControlQueue::Command out;
    TEST_ASSERT_TRUE(q.pop(out));
    TEST_ASSERT_EQUAL_UINT16(7, out.connId);
    TEST_ASSERT_EQUAL_UINT(1, out.len);
}

void test_ftms_simulation_deduplicates_unchanged_level(void) {
    SessionHarness h;
    uint8_t reqCtrl[1] = {FitnessProtocol::kOpRequestControl};
    h.session.handleControlPointWrite(reqCtrl, sizeof(reqCtrl), 1, 100, 9, 0);
    h.cpResponses.clear();
    h.ftmsStatus.clear();
    h.logs.clear();

    // Grade +0.19% (19) and +0.18% (18) both map to Level 9
    uint8_t simGrade19[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 19, 0x00, 40, 51};
    uint8_t simGrade18[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 18, 0x00, 40, 51};
    // Grade +6.00% (600 = 0x0258 LE) maps to a higher level
    uint8_t simGrade600[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 0x58, 0x02, 40, 51};

    h.session.handleControlPointWrite(simGrade19, sizeof(simGrade19), 1, 200, 9, 80);
    TEST_ASSERT_EQUAL_INT(1, h.levelCallbacks);
    TEST_ASSERT_EQUAL_UINT(1, h.logs.size());
    TEST_ASSERT_EQUAL_UINT(1, h.cpResponses.size());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResSuccess, h.cpResponses.back()[2]);
    TEST_ASSERT_EQUAL_UINT(1, h.ftmsStatus.size());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kStatusSimParamsChanged, h.ftmsStatus.back()[0]);
    int firstSimLevel = h.lastLevel;

    // Repeated sim frame with same mapped level: sends BLE ack + status, skips callback & log
    h.session.handleControlPointWrite(simGrade18, sizeof(simGrade18), 1, 300, firstSimLevel, 80);
    TEST_ASSERT_EQUAL_INT(1, h.levelCallbacks);
    TEST_ASSERT_EQUAL_UINT(1, h.logs.size());
    TEST_ASSERT_EQUAL_UINT(2, h.cpResponses.size());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kResSuccess, h.cpResponses.back()[2]);
    TEST_ASSERT_EQUAL_UINT(2, h.ftmsStatus.size());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kStatusSimParamsChanged, h.ftmsStatus.back()[0]);

    // Sim frame that changes level invokes callback and logs again
    h.session.handleControlPointWrite(simGrade600, sizeof(simGrade600), 1, 400, firstSimLevel, 80);
    TEST_ASSERT_EQUAL_INT(2, h.levelCallbacks);
    TEST_ASSERT_GREATER_THAN_INT(firstSimLevel, h.lastLevel);
    TEST_ASSERT_EQUAL_UINT(2, h.logs.size());

    // After external override (e.g. Echelon BLE), re-entering Simulation invokes callback even for same level
    h.session.onExternalResistanceOverride();
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ManualLevel),
                          static_cast<int>(h.session.getControlMode()));
    h.session.handleControlPointWrite(simGrade18, sizeof(simGrade18), 1, 500, firstSimLevel, 80);
    TEST_ASSERT_EQUAL_INT(3, h.levelCallbacks);
    TEST_ASSERT_EQUAL_INT(firstSimLevel, h.lastLevel);
    TEST_ASSERT_EQUAL_UINT(3, h.logs.size());
}

void test_ftms_simulation_virtual_shifting_and_resets(void) {
    SessionHarness h;
    uint8_t reqCtrl[1] = {FitnessProtocol::kOpRequestControl};
    h.session.handleControlPointWrite(reqCtrl, sizeof(reqCtrl), 1, 100, 9, 0);
    h.cpResponses.clear();
    h.ftmsStatus.clear();
    h.logs.clear();

    // Flat grade (0.00%) maps to base level 9
    uint8_t simFlat[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 0x00, 0x00, 40, 51};
    // +6.00% grade (600 = 0x0258 LE)
    uint8_t simHill[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 0x58, 0x02, 40, 51};
    // +15.00% grade (1500 = 0x05DC LE) maps to base level 32
    uint8_t simMaxHill[7] = {FitnessProtocol::kOpSetIndoorBikeSim, 0x00, 0x00, 0xDC, 0x05, 40, 51};

    h.session.handleControlPointWrite(simFlat, sizeof(simFlat), 1, 200, 9, 80);
    int baseFlat = h.lastLevel;
    TEST_ASSERT_EQUAL_INT(9, baseFlat);
    TEST_ASSERT_EQUAL_INT(0, h.session.getSimLevelOffset());

    // 1. Shift up via physical encoder to 13 -> stays in Simulation, offset = +4, emits 0x2ADA status
    h.ftmsStatus.clear();
    h.session.onPhysicalResistanceChanged(13);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::Simulation),
                          static_cast<int>(h.session.getControlMode()));
    TEST_ASSERT_EQUAL_INT(4, h.session.getSimLevelOffset());
    TEST_ASSERT_EQUAL_UINT(1, h.ftmsStatus.size());
    TEST_ASSERT_EQUAL_HEX8(FitnessProtocol::kStatusTargetResistanceChanged, h.ftmsStatus.back()[0]);
    TEST_ASSERT_EQUAL_INT16(130, readLE16S(&h.ftmsStatus.back()[1]));

    // Next flat 0x11 frame stays at effective level 13 (no duplicate callback)
    h.session.handleControlPointWrite(simFlat, sizeof(simFlat), 1, 300, 13, 80);
    TEST_ASSERT_EQUAL_INT(1, h.levelCallbacks);

    // 2. Shifted level 13 flows into 0x2AD2 resistance/power and 0x2A63 power at 80 RPM
    FitnessSession::Subscriptions subs;
    subs.indoorBikeData = true;
    subs.cpsMeasurement = true;
    h.session.tick(1000, subs, 13, 80, 10, 900);
    TEST_ASSERT_EQUAL_UINT(1, h.indoorBike.size());
    TEST_ASSERT_EQUAL_UINT(1, h.cps.size());
    uint16_t expectedPower13 = h.session.getEstimator().estimatePowerW(13, 80);
    TEST_ASSERT_EQUAL_INT16(13, readLE16S(&h.indoorBike.back()[6]));
    TEST_ASSERT_EQUAL_INT16(static_cast<int16_t>(expectedPower13), readLE16S(&h.indoorBike.back()[8]));
    TEST_ASSERT_EQUAL_INT16(static_cast<int16_t>(expectedPower13), readLE16S(&h.cps.back()[2]));

    // 3. Hill (+6.00%) applies offset +4 on top of hill base level
    int expectedHillBase = h.session.getEstimator().mapSimulationToLevel(0, 600, 40, 51);
    h.session.handleControlPointWrite(simHill, sizeof(simHill), 1, 1500, 13, 80);
    TEST_ASSERT_EQUAL_INT(2, h.levelCallbacks);
    TEST_ASSERT_EQUAL_INT(FitnessProtocol::clampResistance(expectedHillBase + 4), h.lastLevel);

    // 4. Clamping at 32 avoids dead clicks: at +15.00% (base=32), clamped at 32, shifting down to 31 sets offset=-1
    h.session.handleControlPointWrite(simMaxHill, sizeof(simMaxHill), 1, 2000, h.lastLevel, 80);
    TEST_ASSERT_EQUAL_INT(32, h.lastLevel);
    h.session.onPhysicalResistanceChanged(31);
    TEST_ASSERT_EQUAL_INT(-1, h.session.getSimLevelOffset());
    h.session.handleControlPointWrite(simFlat, sizeof(simFlat), 1, 2500, 31, 80);
    TEST_ASSERT_EQUAL_INT(8, h.lastLevel);

    // 5. External override (Echelon/manual/OTA) exits Simulation and resets offset to 0
    h.session.onExternalResistanceOverride();
    TEST_ASSERT_EQUAL_INT(0, h.session.getSimLevelOffset());
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ManualLevel),
                          static_cast<int>(h.session.getControlMode()));

    // 6. Physical knob still cancels ERG mode and leaves offset at 0
    uint8_t setErg200[3] = {FitnessProtocol::kOpSetTargetPower, 200, 0};
    h.session.handleControlPointWrite(setErg200, sizeof(setErg200), 1, 3000, 15, 80);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ErgPower),
                          static_cast<int>(h.session.getControlMode()));
    h.session.onPhysicalResistanceChanged(12);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(FitnessSession::ControlMode::ManualLevel),
                          static_cast<int>(h.session.getControlMode()));
    TEST_ASSERT_EQUAL_INT(0, h.session.getSimLevelOffset());

    // 7. Reset / Stop / SetTargetResistance / Disconnect all reset virtual shift offset to 0
    h.session.handleControlPointWrite(simFlat, sizeof(simFlat), 1, 3500, 12, 80);
    h.session.onPhysicalResistanceChanged(14);
    TEST_ASSERT_EQUAL_INT(5, h.session.getSimLevelOffset());
    uint8_t stopCmd[1] = {FitnessProtocol::kOpStopOrPause};
    h.session.handleControlPointWrite(stopCmd, sizeof(stopCmd), 1, 3600, 14, 80);
    TEST_ASSERT_EQUAL_INT(0, h.session.getSimLevelOffset());

    h.session.handleControlPointWrite(simFlat, sizeof(simFlat), 1, 3700, 14, 80);
    h.session.onPhysicalResistanceChanged(14);
    TEST_ASSERT_EQUAL_INT(5, h.session.getSimLevelOffset());
    h.session.onClientDisconnect(1, 0);
    TEST_ASSERT_EQUAL_INT(0, h.session.getSimLevelOffset());
}

int runUnityTests(void) {
    UNITY_BEGIN();
    RUN_TEST(test_ble_adv_builder_pdu_budgets_and_uuids);
    RUN_TEST(test_fitness_estimator_power_speed_erg_and_simulation);
    RUN_TEST(test_fitness_protocol_encoders_and_crank_event_time);
    RUN_TEST(test_fitness_control_point_modes_and_error_handling);
    RUN_TEST(test_fitness_subscription_gating_and_queue_bounds);
    RUN_TEST(test_ftms_simulation_deduplicates_unchanged_level);
    RUN_TEST(test_ftms_simulation_virtual_shifting_and_resets);
    return UNITY_END();
}

#ifdef ARDUINO
void setup() {
    delay(2000);
    runUnityTests();
}
void loop() {}
#else
int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    return runUnityTests();
}
#endif
