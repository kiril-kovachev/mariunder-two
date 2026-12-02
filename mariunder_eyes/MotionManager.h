#ifndef MOTION_MANAGER_H
#define MOTION_MANAGER_H

#include <Arduino.h>
#include "I2Cdev.h"
#include "MPU6050_6Axis_MotionApps612.h"
#include "Kalman.h"
#include "Common.h"

#if I2CDEV_IMPLEMENTATION == I2CDEV_ARDUINO_WIRE
    #include "Wire.h"
#endif

// Manages MPU6050 motion sensor using Kalman filter fusion
class MotionManager {
public:
    // Tap detection types
    enum TapType {
        NONE = 0,
        SINGLE_TAP = 1,
        DOUBLE_TAP = 2
    };

    MotionManager() :
        _lastMotionTime(0),
        _isInitialized(false),
        _dmpReady(false),
        _shakeThreshold(0.8f),  // delta g above baseline for shake
        _motionThreshold(0.12f),     // deviation in g from the gravity baseline counted as motion
        _gyroMotionThreshold(15.0f), // deg/s of rotation counted as motion
        _accumulatedRotation(0.0f),
        _lastRotationUpdateTime(0),
        _lastLoggedRotation(0.0f),
        _kalAngleX(0.0f),
        _kalAngleY(0.0f),
        _lastAngleForRotate(0.0f),
        _lastGyroX(0.0f),
        _lastGyroY(0.0f),
        _lastGyroZ(0.0f),
        _gyroOffsetX(0.0f),
        _gyroOffsetY(0.0f),
        _gyroOffsetZ(0.0f),
        _gyroCalibrated(false),
        _lastTap(NONE),
        _packetSize(0),
        _fifoCount(0),
        _lastAccelMagnitude(0.0f),
        _smoothedAccel(0.0f),
        _lastYaw(0.0f),
        _lastRotationYaw(0.0f),
        _lastUpdateTime(0),
        _peakSpike(0.0f)
    {}

    bool begin() {
        // Initialize I2C
        #if I2CDEV_IMPLEMENTATION == I2CDEV_ARDUINO_WIRE
            Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
            Wire.setClock(400000); // 400kHz I2C clock
        #endif

        // Initialize MPU6050
        Serial.println(F("Initializing MPU6050..."));
        // Full chip reset first: the MPU6050 keeps its registers through ESP32 deep sleep,
        // so the low-power settings used for wake-on-motion (gyros in standby, latched
        // interrupt) would otherwise still be active after waking
        _mpu.reset();
        delay(100);
        _mpu.initialize();
        
        // Verify connection
        Serial.println(F("Testing MPU6050 connection..."));
        if (!_mpu.testConnection()) {
            Serial.println(F("MPU6050 connection failed!"));
            return false;
        }
        Serial.println(F("MPU6050 connection successful"));

        // No DMP usage here; we work directly with raw data + Kalman filter

        // Gyro bias calibration. The device must be still; when it is not (e.g. it was just
        // woken by a shake) the window is retried so a moving sample doesn't bake a permanent
        // drift into the eyes. Up to 4 windows of 750ms each.
        Serial.println(F("Starting gyro calibration (keep device still)..."));
        _gyroOffsetX = _gyroOffsetY = _gyroOffsetZ = 0.0f;
        _gyroCalibrated = false;

        int16_t ax, ay, az, gx, gy, gz;
        for (int attempt = 0; attempt < 4; attempt++) {
            float sumX = 0, sumY = 0, sumZ = 0;
            float mn[3] = {1e6f, 1e6f, 1e6f}, mx[3] = {-1e6f, -1e6f, -1e6f};
            uint32_t samples = 0;
            uint32_t calibStart = millis();
            while (millis() - calibStart < 750) {
                _mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);
                float rx = gx / 131.0f, ry = gy / 131.0f, rz = gz / 131.0f;
                sumX += rx; sumY += ry; sumZ += rz;
                float r[3] = {rx, ry, rz};
                for (int a = 0; a < 3; a++) {
                    if (r[a] < mn[a]) mn[a] = r[a];
                    if (r[a] > mx[a]) mx[a] = r[a];
                }
                samples++;
                delay(3);
            }
            if (samples == 0) continue;
            _gyroOffsetX = sumX / samples;
            _gyroOffsetY = sumY / samples;
            _gyroOffsetZ = sumZ / samples;
            // A per-axis spread under ~8 deg/s means the device was effectively still
            float spread = max(mx[0] - mn[0], max(mx[1] - mn[1], mx[2] - mn[2]));
            if (spread < 8.0f) break;
            Serial.println(F("  Device moving during calibration - retrying"));
        }
        _gyroCalibrated = true;
        Serial.println(F("Gyro calibration complete."));

        // Initialize Kalman filter angles from accelerometer so they start aligned
        _mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);
        float accX = ax / 16384.0f;
        float accY = ay / 16384.0f;
        float accZ = az / 16384.0f;

        float accAngleX = atan2(accY, accZ) * RAD_TO_DEG;
        float accAngleY = atan(-accX / sqrt(accY * accY + accZ * accZ)) * RAD_TO_DEG;

        _kalAngleX = accAngleX;
        _kalAngleY = accAngleY;
        _kalmanX.setAngle(_kalAngleX);
        _kalmanY.setAngle(_kalAngleY);
        _lastAngleForRotate = _kalAngleX;

        // Seed the gravity baseline so the first frames aren't seen as a 1g shake spike
        _smoothedAccel = sqrt(accX * accX + accY * accY + accZ * accZ);
        _lastAccelMagnitude = _smoothedAccel;

        _lastMotionTime = millis();
        _lastUpdateTime = millis();
        _isInitialized = true;

        Serial.println(F("MotionManager initialized with Kalman filter."));
        return true;
    }

    void update() {
        if (!_isInitialized || !_gyroCalibrated) return;

        _lastTap = NONE; // Reset tap detection

        int16_t ax, ay, az, gx, gy, gz;
        _mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

        uint32_t now = millis();
        float dt = (now - _lastUpdateTime) / 1000.0f;
        if (dt <= 0.0f || dt > 0.1f) {
            dt = 0.01f;
        }
        _lastUpdateTime = now;

        // Convert accelerometer to g and compute magnitude
        float accX = ax / 16384.0f;
        float accY = ay / 16384.0f;
        float accZ = az / 16384.0f;

        float accelMagnitude = sqrt(accX * accX + accY * accY + accZ * accZ);
        _lastAccelMagnitude = accelMagnitude;

        // Convert gyro to deg/s, apply calibration and deadband
        float rawGyroX = gx / 131.0f - _gyroOffsetX;
        float rawGyroY = gy / 131.0f - _gyroOffsetY;
        float rawGyroZ = gz / 131.0f - _gyroOffsetZ;

        // Detect general motion. At rest the accelerometer magnitude is ~1g (gravity), so
        // motion is a *deviation* from the smoothed baseline, or a noticeable rotation rate.
        // (Comparing the raw magnitude against a threshold would report motion forever.)
        float accelDeviation = fabs(accelMagnitude - _smoothedAccel);
        float gyroMag = fabs(rawGyroX) + fabs(rawGyroY) + fabs(rawGyroZ);
        if (accelDeviation > _motionThreshold || gyroMag > _gyroMotionThreshold) {
            _lastMotionTime = now;
        }
        // Track how hard the device is being shaken: largest recent spike above the
        // baseline, decaying over ~0.5s
        float spike = accelMagnitude - _smoothedAccel;
        _peakSpike *= 0.92f;
        if (spike > _peakSpike) _peakSpike = spike;

        // Update baseline after the comparison so a spike is measured against the past
        _smoothedAccel = 0.9f * _smoothedAccel + 0.1f * accelMagnitude;

        _lastGyroX = (fabs(rawGyroX) < 0.5f) ? 0.0f : rawGyroX;
        _lastGyroY = (fabs(rawGyroY) < 0.5f) ? 0.0f : rawGyroY;
        _lastGyroZ = (fabs(rawGyroZ) < 0.5f) ? 0.0f : rawGyroZ;

        // Compute accelerometer-only angles (degrees)
        float accAngleX = atan2(accY, accZ) * RAD_TO_DEG;
        float accAngleY = atan(-accX / sqrt(accY * accY + accZ * accZ)) * RAD_TO_DEG;

        // Kalman filter fusion (TKJElectronics pattern)
        float gyroXrate = _lastGyroX; // deg/s
        float gyroYrate = _lastGyroY;

        _kalAngleX = _kalmanX.getAngle(accAngleX, gyroXrate, dt);
        _kalAngleY = _kalmanY.getAngle(accAngleY, gyroYrate, dt);
    }

    bool isShaking() {
        if (!_isInitialized || !_gyroCalibrated) return false;

        // Require general motion as well to avoid false shakes when stationary
        if (!isMoving()) return false;

        // Use a high-pass style check: spike above smoothed baseline
        float delta = _lastAccelMagnitude - _smoothedAccel;

        // Ignore very small overall accelerations
        if (_lastAccelMagnitude < 0.6f) {
            return false;
        }

        return delta > _shakeThreshold;
    }

    bool isMoving() {
        if (!_isInitialized || !_gyroCalibrated) return false;

        // Check if any motion detected recently (within last 500ms)
        return (millis() - _lastMotionTime) < 500;
    }

    uint32_t getLastMotionTime() {
        return _lastMotionTime;
    }

    // Rotation tracking for rotate modes (based on Kalman X angle)
    float getRotationZ() {
        if (!_isInitialized || !_gyroCalibrated) return 0.0f;
        return _lastGyroZ;
    }

    // Latest gyro readings (degrees/second) for inertia
    float getGyroX() const { return _lastGyroX; }
    float getGyroY() const { return _lastGyroY; }
    float getGyroZ() const { return _lastGyroZ; }

    // Tilt angles from the Kalman filter (degrees): X = roll, Y = pitch
    float getAngleX() const { return _kalAngleX; }
    float getAngleY() const { return _kalAngleY; }

    // Largest recent acceleration spike above the gravity baseline (g), decays over ~0.5s.
    // Used to tell a light shake from a hard one.
    float getPeakSpike() const { return _peakSpike; }

    // Get accumulated rotation angle (integrated over time)
    float getAccumulatedRotation() {
        return _accumulatedRotation;
    }

    void resetAccumulatedRotation() {
        _accumulatedRotation = 0.0f;
        _lastRotationUpdateTime = millis();
        _lastLoggedRotation = 0.0f;
        _lastAngleForRotate = _kalAngleX;
    }

    void updateRotation() {
        if (!_isInitialized || !_gyroCalibrated) return;

        // Only react to rotation when accelerometer-based motion is detected
        if (!isMoving()) {
            // When not moving, slowly decay accumulated rotation back to zero
            _accumulatedRotation *= 0.95f;
            return;
        }

        uint32_t now = millis();
        if (_lastRotationUpdateTime == 0) {
            _lastRotationUpdateTime = now;
            _lastAngleForRotate = _kalAngleX;
            return;
        }

        float deltaTime = (now - _lastRotationUpdateTime) / 1000.0f;
        _lastRotationUpdateTime = now;
        if (deltaTime > 0.2f) return; // Skip large time jumps

        // Use change in Kalman X angle (roll) as rotation measure
        float currentAngle = _kalAngleX; // degrees
        float deltaDeg = currentAngle - _lastAngleForRotate;

        // Ignore very small changes to avoid drift
        if (fabs(deltaDeg) < 1.0f) {
            return;
        }

        _lastAngleForRotate = currentAngle;
        _accumulatedRotation += deltaDeg * DEG_TO_RAD; // store in radians

        // Debug log only when rotation changes significantly (every 5 degrees)
        float degrees = _accumulatedRotation * RAD_TO_DEG;
        if (fabs(degrees - _lastLoggedRotation) >= 5.0f) {
            Serial.print("Rotation accumulated (Kalman): ");
            Serial.print(degrees);
            Serial.println(" degrees");
            _lastLoggedRotation = degrees;
        }
    }

    void enableWakeInterrupt() {
        // Configure the MPU6050 motion interrupt so a shake raises INT (GPIO2) and wakes the ESP32.
        if (!_isInitialized) return;

        _mpu.setInterruptMode(false);           // INT active HIGH (matches ESP_EXT1_WAKEUP_ANY_HIGH)
        _mpu.setInterruptDrive(false);          // push-pull
        _mpu.setInterruptLatch(true);           // hold INT high until the chip is re-initialized
        _mpu.setDHPFMode(MPU6050_DHPF_5);       // high-pass so gravity doesn't count as motion
        _mpu.setMotionDetectionThreshold(20);   // 20 * 2mg = ~40mg
        _mpu.setMotionDetectionDuration(2);     // 2ms above threshold
        _mpu.setIntEnabled(0x40);               // motion interrupt only

        // Low power while asleep: the motion interrupt only needs the accelerometer, so put
        // the gyros (most of the chip's ~3.9mA) and temperature sensor in standby. The
        // clock must move off the X-gyro PLL first. Undone by reset() in begin() on wake.
        _mpu.setClockSource(MPU6050_CLOCK_INTERNAL);
        _mpu.setStandbyXGyroEnabled(true);
        _mpu.setStandbyYGyroEnabled(true);
        _mpu.setStandbyZGyroEnabled(true);
        _mpu.setTempSensorEnabled(false);
        delay(50);                              // let the high-pass filter settle
        _mpu.getIntStatus();                    // clear anything latched while settling
    }

    bool isWakeInterruptActive() {
        return digitalRead(MPU_INT_PIN) == HIGH;
    }

    // Get tap event (for compatibility with TouchSensorManager interface)
    TapType getTapEvent() {
        TapType result = _lastTap;
        _lastTap = NONE; // Clear after reading
        return result;
    }

    // Public access to MPU6050 for advanced features (like inertia)
    MPU6050 _mpu;

private:
    uint32_t _lastMotionTime;
    bool _isInitialized;
    bool _dmpReady;
    float _shakeThreshold;    // delta in g above smoothed baseline required for shake
    float _motionThreshold;   // deviation from gravity baseline, in g
    float _gyroMotionThreshold; // summed |gyro| in deg/s

    // Rotation tracking
    float _accumulatedRotation;       // Accumulated rotation angle in radians
    uint32_t _lastRotationUpdateTime; // Last time rotation was updated
    float _lastLoggedRotation;        // Last logged rotation value to prevent spam

    // Kalman filters for tilt angles
    Kalman _kalmanX;
    Kalman _kalmanY;
    float _kalAngleX;          // degrees
    float _kalAngleY;          // degrees
    float _lastAngleForRotate; // degrees

    // Latest gyro readings (degrees/second) after calibration and deadband
    float _lastGyroX;
    float _lastGyroY;
    float _lastGyroZ;

    // Gyro calibration
    float _gyroOffsetX;
    float _gyroOffsetY;
    float _gyroOffsetZ;
    bool  _gyroCalibrated;

    // Tap detection
    TapType _lastTap;

    // DMP variables (no longer used for MotionManager logic, kept for compatibility)
    uint16_t _packetSize;    // Unused
    uint16_t _fifoCount;     // Unused

    // Latest acceleration magnitude (g) for shake detection
    float _lastAccelMagnitude;
    float _smoothedAccel;

    // Latest yaw angle from DMP (unused in Kalman-based logic, kept for compatibility)
    float _lastYaw;
    float _lastRotationYaw;

    // Timing
    uint32_t _lastUpdateTime;
    float _peakSpike;          // largest recent spike above baseline (g), decaying
};

#endif // MOTION_MANAGER_H
