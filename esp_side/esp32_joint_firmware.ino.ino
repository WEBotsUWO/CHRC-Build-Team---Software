#include <Arduino.h>
#include <math.h>

// ============================================================
// ESP32 Joint Firmware Skeleton
// Fixed-rate loop built around readJoint(id).
// readJoint() returns FAKE angles for now. Replace its body
// with real sensor reads later; nothing else needs to change.
//
// Serial protocol (115200 baud, one record per line):
//   # <text>                               info / human-readable
//   H,<name0>,<name1>,...                  joint names (sent at boot)
//   D,<seq>,<t_us>,<a0>,...,<a5>           joint angles, every loop tick
//   S,<loops>,<avg_us>,<min_us>,<max_us>,<overruns>   stats, once a second
// ============================================================

const unsigned long LOOP_RATE_HZ       = 50;
const unsigned long LOOP_INTERVAL_US   = 1000000UL / LOOP_RATE_HZ;
const unsigned long REPORT_INTERVAL_MS = 1000;

const int NUM_JOINTS = 6;

enum JointID {
    THUMB         = 0,
    INDEX_FINGER  = 1,
    MIDDLE_FINGER = 2,
    RING_FINGER   = 3,
    LITTLE_FINGER = 4,
    WRIST         = 5
};

const char* JOINT_NAMES[NUM_JOINTS] = {
    "Thumb", "Index", "Middle", "Ring", "Little", "Wrist"
};

// ---------------- Fake sensor model ----------------
// true  = angles move slowly (sine wave) so you can see data changing
// false = constant angles, same as the original skeleton
const bool FAKE_MOTION = true;

const float FAKE_CENTER_DEG[NUM_JOINTS]    = { 30.0, 45.0, 60.0, 40.0, 25.0,  0.0 };
const float FAKE_AMPLITUDE_DEG[NUM_JOINTS] = { 10.0, 20.0, 20.0, 20.0, 15.0, 30.0 };
const float FAKE_FREQ_HZ[NUM_JOINTS]       = { 0.20, 0.30, 0.25, 0.35, 0.40, 0.15 };

float readJoint(int id) {
    if (id < 0 || id >= NUM_JOINTS) {
        return NAN;
    }

    if (!FAKE_MOTION) {
        return FAKE_CENTER_DEG[id];
    }

    float t = micros() / 1000000.0f;
    return FAKE_CENTER_DEG[id] +
           FAKE_AMPLITUDE_DEG[id] * sinf(2.0f * PI * FAKE_FREQ_HZ[id] * t);
}

// ---------------- Loop timing state ----------------
unsigned long nextLoopTime   = 0;
unsigned long seq            = 0;   // total ticks since boot (never reset)
unsigned long loopCount      = 0;   // ticks in the current report window
unsigned long overrunCount   = 0;   // ticks that missed their deadline
unsigned long totalLoopTimeUs = 0;
unsigned long maxLoopTimeUs  = 0;
unsigned long minLoopTimeUs  = 0;
unsigned long lastReportTime = 0;

void sendAngles(unsigned long timestampUs, const float* angles) {
    Serial.print("D,");
    Serial.print(seq);
    Serial.print(',');
    Serial.print(timestampUs);
    for (int id = 0; id < NUM_JOINTS; id++) {
        Serial.print(',');
        Serial.print(angles[id], 2);
    }
    Serial.println();
}

void sendStats() {
    float avgUs = loopCount ? (float)totalLoopTimeUs / loopCount : 0.0f;

    Serial.print("S,");
    Serial.print(loopCount);
    Serial.print(',');
    Serial.print(avgUs, 2);
    Serial.print(',');
    Serial.print(minLoopTimeUs);
    Serial.print(',');
    Serial.print(maxLoopTimeUs);
    Serial.print(',');
    Serial.println(overrunCount);
}

void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("# ==================================");
    Serial.println("# ESP32 Joint Firmware Skeleton");
    Serial.println(FAKE_MOTION ? "# Mode: FAKE SENSOR DATA (moving)"
                               : "# Mode: FAKE SENSOR DATA (constant)");
    Serial.print("# Joint count: ");
    Serial.println(NUM_JOINTS);
    Serial.print("# Target loop rate: ");
    Serial.print(LOOP_RATE_HZ);
    Serial.println(" Hz");
    Serial.println("# ==================================");

    Serial.print("H");
    for (int id = 0; id < NUM_JOINTS; id++) {
        Serial.print(',');
        Serial.print(JOINT_NAMES[id]);
    }
    Serial.println();

    nextLoopTime   = micros();
    lastReportTime = millis();
}

void loop() {
    // Wait for the next tick
    while ((long)(micros() - nextLoopTime) < 0) {
        delayMicroseconds(50);
    }

    unsigned long loopStartUs = micros();
    nextLoopTime += LOOP_INTERVAL_US;

    // ---- Work for this tick ----
    float angles[NUM_JOINTS];
    for (int id = 0; id < NUM_JOINTS; id++) {
        angles[id] = readJoint(id);
    }
    sendAngles(loopStartUs, angles);
    seq++;
    // ----------------------------

    unsigned long executionTimeUs = micros() - loopStartUs;

    loopCount++;
    totalLoopTimeUs += executionTimeUs;
    if (loopCount == 1 || executionTimeUs < minLoopTimeUs) {
        minLoopTimeUs = executionTimeUs;
    }
    if (executionTimeUs > maxLoopTimeUs) {
        maxLoopTimeUs = executionTimeUs;
    }

    // If we're already past the next deadline, we overran.
    // Resync instead of firing a burst of catch-up ticks.
    if ((long)(micros() - nextLoopTime) > 0) {
        overrunCount++;
        nextLoopTime = micros() + LOOP_INTERVAL_US;
    }

    if (millis() - lastReportTime >= REPORT_INTERVAL_MS) {
        sendStats();

        loopCount       = 0;
        totalLoopTimeUs = 0;
        maxLoopTimeUs   = 0;
        minLoopTimeUs   = 0;
        overrunCount    = 0;
        lastReportTime  = millis();
    }
}