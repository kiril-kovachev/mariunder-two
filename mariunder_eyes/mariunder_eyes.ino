/*
 * Mariunder Eyes - ESP32-C6 Animated Eyes Project
 *
 * Hardware:
 * - ESP32-C6 Supermini
 * - GME 12865-50 (SSD1306 128x64 OLED) - I2C (SDA=GPIO1, SCL=GPIO0)
 * - MPU6050 Motion Sensor - I2C (SDA=GPIO1, SCL=GPIO0)
 * - TTP223 Touch Sensor - Digital (GPIO3)
 * - MP3-TF-16P Audio Module - Serial (RX=GPIO6, TX=GPIO7)
 *
 * Features:
 * - 18 different eye emotions with smooth transitions
 * - Random emotion changes every 15 seconds
 * - Inertia eye effect based on device rotation (gyroscope)
 * - Shake detection triggers angry emotions
 * - Single tap / long press (2s) detection via TTP223 touch sensor
 * - Synchronized MP3 playback for each emotion
 * - Power management: 30s idle -> sleepy, 60s -> deep sleep
 * - Wake-on-motion from deep sleep
 */

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>

// Project headers
#include "Common.h"
#include "Face.h"
#include "MotionManager.h"
#include "TouchSensorManager.h"
#include "AudioManager.h"
#include "PowerManager.h"
#include "EmotionScheduler.h"

// ==================== Hardware Configuration ====================

// U8G2 display instance for ESP32-C6
// Using hardware I2C with custom pins
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2_instance(U8G2_R0, /* reset=*/ U8X8_PIN_NONE, /* scl=*/ I2C_SCL_PIN, /* sda=*/ I2C_SDA_PIN);

// Hardware serial for MP3 module (UART1)
HardwareSerial mp3Serial(1);

// ==================== Component Instances ====================

Face* face = nullptr;
MotionManager motionManager;
TouchSensorManager touchSensor;
AudioManager audioManager;
PowerManager powerManager;
EmotionScheduler scheduler;

// ==================== Setup ====================

void setup() {
    // Initialize serial for debugging
    Serial.begin(115200);
    // Give USB CDC a moment so the boot log isn't lost - but don't hold up a wake from
    // deep sleep, where the user is waiting to see the eyes
    delay(esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED ? 800 : 50);

    Serial.println("\n\n=================================");
    Serial.println("  Mariunder Two - Starting Up");
    Serial.println("=================================\n");

    // Check if waking from deep sleep
    esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
    if (wakeup_reason == ESP_SLEEP_WAKEUP_EXT1) {
        Serial.println("Woke up from deep sleep!");
        Serial.print("Wake caused by GPIO: ");
        uint64_t wakeup_pin = esp_sleep_get_ext1_wakeup_status();
        if (wakeup_pin & (1ULL << MPU_INT_PIN)) {
            Serial.println("MPU6050 (motion/shake)");
        }
        if (wakeup_pin & (1ULL << TOUCH_SENSOR_PIN)) {
            Serial.println("TTP223 (touch sensor)");
        }
    }

    // ===== I2C Initialization =====
    Serial.println("Initializing I2C bus...");
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(100000);  // 100kHz for the bus scan (most tolerant)

    // Scan I2C bus
    Serial.println("Scanning I2C bus:");
    int devicesFound = 0;
    for (byte addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            Serial.print("  Device found at 0x");
            if (addr < 16) Serial.print("0");
            Serial.println(addr, HEX);
            devicesFound++;
        }
    }
    Serial.print("Total devices found: ");
    Serial.println(devicesFound);
    Serial.println();

    // ===== Display Initialization =====
    Serial.println("Initializing OLED display...");
    // 400kHz: a full 1KB frame takes ~25ms instead of ~100ms at 100kHz, which is what
    // makes the eyes feel responsive. Both the SSD1306 and MPU6050 support fast mode.
    u8g2_instance.setBusClock(400000);
    u8g2_instance.begin();
    u8g2_instance.setPowerSave(0);  // Ensure display is on after wake from sleep
    u8g2_instance.setContrast(128);
    u8g2_instance.clearBuffer();
    u8g2_instance.setFont(u8g2_font_ncenB08_tr);
    u8g2_instance.drawStr(0, 20, "Mariunder Two");
    u8g2_instance.sendBuffer();
    Serial.println("Display OK");

    // ===== Motion Sensor Initialization =====
    Serial.println("Initializing MPU6050 (gyroscope/accelerometer)...");
    if (!motionManager.begin()) {
        Serial.println("ERROR: MPU6050 initialization failed!");
        u8g2_instance.clearBuffer();
        u8g2_instance.drawStr(0, 20, "ERROR:");
        u8g2_instance.drawStr(0, 35, "MPU6050 Failed");
        u8g2_instance.sendBuffer();
        while (1) delay(1000);  // Halt
    }
    Serial.println("MPU6050 OK");

    // ===== Touch Sensor Initialization =====
    Serial.println("Initializing TTP223 touch sensor...");
    if (!touchSensor.begin()) {
        Serial.println("WARNING: Touch sensor initialization failed!");
        // Don't halt - continue without touch
    } else {
        Serial.println("TTP223 touch sensor OK");
    }

    // ===== Audio Module Initialization =====
    Serial.println("Initializing MP3 player...");
    if (!audioManager.begin(&mp3Serial)) {
        Serial.println("WARNING: MP3 player initialization failed!");
        Serial.println("Audio features will not work.");
        // Don't halt - continue without audio
    } else {
        Serial.println("MP3 player OK");
    }

    // ===== Face Initialization =====
    Serial.println("Initializing face system...");
    face = new Face(&u8g2_instance);
    face->Expression.SetTransitionTime(400);  // emotion morph time (ms)
    face->RandomBehavior = true;
    face->RandomBlink = true;
    face->RandomLook = true;

    // Blink timing (random interval between blinks)
    face->Blink.MinBlinkInterval = 2000;  // Minimum time between blinks (ms)
    face->Blink.MaxBlinkInterval = 5000;  // Maximum time between blinks (ms)
    face->Blink.DoubleBlinkChance = 20;   // % of blinks that are a cute double blink

    // Look timing (random interval between gaze changes)
    face->Look.MinLookInterval = 1000;  // Minimum time before look change (ms)
    face->Look.MaxLookInterval = 4000;  // Maximum time before look change (ms)

    face->Sparkle = true;  // little highlight in each eye

    // Display brightness (contrast): normal, and dimmed while drowsy
    face->NormalBrightness = 128;
    face->SleepyBrightness = 8;

    // Configure inertia effect (stronger and more visible)
    face->Inertia.SetMotionManager(&motionManager);
    face->Inertia.Enabled = true;           // Enable inertia effect
    face->Inertia.Sensitivity = 2.5f;       // Higher sensitivity for clearer movement
    face->Inertia.Damping = 0.8f;           // Damping for smooth lag
    face->Inertia.MaxDisplacement = 10.0f;  // Allow a bit more movement
    face->Inertia.ReturnSpeed = 0.04f;      // Speed of return to center
    face->Inertia.TiltGain = 0.25f;         // Eyes drift to the low side when tilted (px/deg, negative flips)
    face->Inertia.MaxTilt = 6.0f;           // Max tilt drift (px)

    Serial.println("Face system OK");

    // ===== Power Manager Initialization =====
    Serial.println("Initializing power manager...");
    powerManager.begin(&motionManager);
    Serial.println("Power manager OK");

    // ===== Emotion Scheduler Initialization =====
    Serial.println("Initializing emotion scheduler...");
    scheduler.begin(face, &audioManager, &powerManager, &motionManager);
    Serial.println("Emotion scheduler OK");

    // ===== Set Initial Emotion =====
    // Start with the eyes nearly closed and let them open, like waking up
    Serial.println("Opening eyes (NORMAL)");
    face->OpenEyes(900);

    Serial.println("\n=================================");
    Serial.println("  Initialization Complete!");
    Serial.println("=================================\n");
    Serial.println("Controls:");
    Serial.println("  - Rotate device: Inertia eye movement");
    Serial.println("  - Shake: Trigger angry emotion (hard shake: dizzy eyes first)");
    Serial.println("  - Tilt: eyes drift to the low side");
    Serial.println("  - Hold the touch sensor: eyes squint happily (being petted)");
    Serial.println("  - Pat (release after 0.6-2s): happy reaction, improves mood");
    Serial.println("  - Single tap (<0.6s, touch sensor): Enter rotate mode 1");
    Serial.println("    - In rotate mode 1: rotate 15 degrees to play/change MP3 file from folder 02");
    Serial.println("    - Single tap again to exit rotate mode");
    Serial.println("    - Auto-exit after 45s of no rotation");
    Serial.println("  - Long press 2s (touch sensor, eyes blink at 2s): Enter rotate mode 2");
    Serial.println("    - In rotate mode 2: rotate 7 degrees right=volume up, left=volume down");
    Serial.println("    - Single tap to exit rotate mode");
    Serial.println("    - Auto-exit after 45s of no rotation");
    Serial.println("  - Long press 4s (touch sensor, screen dims from 3s): Manual deep sleep");
    Serial.println("    - Eyes switch to sleepy, plays sleep sound, then enters deep sleep");
    Serial.println("    - Wake: shake device (MPU6050) or tap sensor (TTP223)");
    Serial.println("  - Shake during rotate mode: Exit rotate mode");
    Serial.println("  - 30s idle: Enter sleepy mode");
    Serial.println("  - 60s idle: Deep sleep (wake on motion)");
    Serial.println("\nInertia Configuration:");
    Serial.print("  - Enabled: "); Serial.println(face->Inertia.Enabled ? "Yes" : "No");
    Serial.print("  - Sensitivity: "); Serial.println(face->Inertia.Sensitivity);
    Serial.print("  - Damping: "); Serial.println(face->Inertia.Damping);
    Serial.print("  - MaxDisplacement: "); Serial.println(face->Inertia.MaxDisplacement);
    Serial.print("  - ReturnSpeed: "); Serial.println(face->Inertia.ReturnSpeed);
    Serial.println("\nTouch Sensor: GPIO3 (TTP223)");
    Serial.println("Motion Sensor: MPU6050 (rotation & shake only)");
    Serial.println("\nStarting main loop...\n");
}

// ==================== Main Loop ====================

void loop() {
    uint32_t frameStart = millis();

    // Update all managers
    motionManager.update();
    touchSensor.update();
    audioManager.update();

    // A user track playing in MP3 mode counts as activity - don't fall asleep mid-song
    if (scheduler.getRotateMode() != EmotionScheduler::ROTATE_MODE_NONE && audioManager.isPlaying()) {
        powerManager.resetActivity();
    }
    powerManager.update();

    // Check if entering deep sleep
    static uint32_t deepSleepStartTime = 0;
    static bool displayTurnedOff = false;
    if (powerManager.getState() == POWER_DEEP_SLEEP) {
        // Check if sleepy eyes animation is visible (give it time to render)
        if (deepSleepStartTime == 0) {
            deepSleepStartTime = millis();
            displayTurnedOff = false;
        }

        uint32_t timeSinceSleepyStart = millis() - deepSleepStartTime;

        // Turn off display after 2.5 seconds (after the yawn and the eyes closing)
        if (timeSinceSleepyStart > 2500 && !displayTurnedOff) {
            Serial.println("Turning off display...");
            u8g2_instance.setPowerSave(1);  // Turn off display
            displayTurnedOff = true;
        }

        // Wait total of 7 seconds (2s eyes + 5s display off), then execute deep sleep.
        // Don't sleep while the touch pad is still held: ext1 wakes on HIGH, so the chip
        // would wake (and reboot) immediately.
        if (timeSinceSleepyStart > 7000 && !touchSensor.isTouched()) {
            audioManager.sleep();  // MP3 module to standby (woken by its reset on boot)
            powerManager.executeDeepSleep();
            // Will not return from executeDeepSleep()
        }
    } else {
        // Sleep was cancelled (motion/touch) - make sure the display comes back on
        if (displayTurnedOff) {
            Serial.println("Sleep cancelled - turning display back on");
            u8g2_instance.setPowerSave(0);
        }
        deepSleepStartTime = 0;
        displayTurnedOff = false;
    }

    // ===== Handle Shake Events =====
    if (motionManager.isShaking()) {
        if (scheduler.getRotateMode() != EmotionScheduler::ROTATE_MODE_NONE) {
            // Shake in rotate mode = stop audio (MP3 mode then fades out and exits)
            if (audioManager.isPlaying()) {
                Serial.println("Shake during rotate mode - stopping audio");
                audioManager.stopPlayback();
            }
        } else {
            // Normal shake = trigger angry emotion
            scheduler.handleShake();
        }

        // Reset power manager activity timer
        powerManager.resetActivity();
    }

    // ===== Handle Touch/Tap Events =====
    TouchSensorManager::TapType tap = touchSensor.getTapEvent();
    if (tap != TouchSensorManager::NONE) {
        scheduler.handleTap(tap);

        // Any tap is activity (it also cancels a pending sleep), except the 4s press that
        // just requested sleep
        if (tap != TouchSensorManager::VERY_LONG_PRESS) {
            powerManager.resetActivity();
        }
    }

    // Feedback while the touch pad is held (squint, 2s blink cue, dimming towards sleep)
    scheduler.updateTouchHold(touchSensor.isPressed(), touchSensor.getPressDuration());

    // Display is off while waiting to deep sleep - nothing to render
    if (displayTurnedOff) {
        delay(20);
        return;
    }

    // ===== Handle Rotation in Rotate Modes =====
    if (scheduler.getRotateMode() != EmotionScheduler::ROTATE_MODE_NONE) {
        scheduler.handleRotation(&motionManager);
    }

    // ===== Handle Motion After Idle =====
    // React when picked up / moved after 5s at rest
    scheduler.handleMotion(&motionManager);

    // ===== Update Emotion Scheduler =====
    scheduler.update();

    // ===== Update and Render Face =====
    face->Update();

    // Frame pacing: aim for ~40 fps. Rendering + I2C already takes most of the frame, so
    // only sleep for what's left (always at least 1ms so the idle task can run).
    const uint32_t FRAME_MS = 25;
    uint32_t elapsed = millis() - frameStart;
    delay(elapsed < FRAME_MS ? FRAME_MS - elapsed : 1);
}
