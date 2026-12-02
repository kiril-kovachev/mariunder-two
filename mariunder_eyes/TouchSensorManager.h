#ifndef TOUCH_SENSOR_MANAGER_H
#define TOUCH_SENSOR_MANAGER_H

#include <Arduino.h>
#include "Common.h"

// Manages TTP223 capacitive touch sensor for tap detection
class TouchSensorManager {
public:
    // Tap detection types (same as MotionManager for compatibility)
    enum TapType {
        NONE = 0,
        SINGLE_TAP = 1,
        LONG_PRESS = 2,
        VERY_LONG_PRESS = 3,     // 4s continuous press → manual deep sleep
        PAT = 4                  // released after 0.6–2s → "pat on the head"
    };

    TouchSensorManager() :
        _isInitialized(false),
        _tapEvent(NONE),
        _lastTouchState(false),
        _touchStartTime(0),
        _pressStartTime(0),
        _longPressTriggered(false),
        _veryLongPressTriggered(false),
        _touchDebounceTime(50),          // 50ms debounce
        _patThreshold(600),              // 0.6s press → pat (on release)
        _longPressThreshold(2000),       // 2s press → long press (on release)
        _veryLongPressThreshold(4000)    // 4s press → very long press (while held)
    {}

    bool begin() {
        // Initialize touch sensor pin
        pinMode(TOUCH_SENSOR_PIN, INPUT);
        
        _isInitialized = true;
        _lastTouchState = digitalRead(TOUCH_SENSOR_PIN);
        
        Serial.print("TTP223 touch sensor initialized on GPIO");
        Serial.println(TOUCH_SENSOR_PIN);
        return true;
    }

    void update() {
        if (!_isInitialized) return;

        uint32_t now = millis();
        bool currentState = digitalRead(TOUCH_SENSOR_PIN);

        // Detect state change (with debounce)
        if (currentState != _lastTouchState) {
            if ((now - _touchStartTime) > _touchDebounceTime) {
                if (currentState == HIGH) {
                    // Press started - record start time
                    _pressStartTime = now;
                    _longPressTriggered = false;
                    _veryLongPressTriggered = false;
                } else {
                    // Press released
                    if (_pressStartTime > 0 && !_veryLongPressTriggered) {
                        uint32_t pressDuration = now - _pressStartTime;
                        if (pressDuration >= _longPressThreshold) {
                            // Released after 2s but before 4s threshold → long press
                            _tapEvent = LONG_PRESS;
                            _longPressTriggered = true;
                            Serial.println("Long press detected!");
                        } else if (!_longPressTriggered && pressDuration >= _patThreshold) {
                            // Released between 0.6s and 2s → pat
                            _tapEvent = PAT;
                            Serial.println("Pat detected!");
                        } else if (!_longPressTriggered) {
                            // Released before 0.6s → single tap
                            _tapEvent = SINGLE_TAP;
                            Serial.println("Single tap detected!");
                        }
                    }
                    _pressStartTime = 0;
                }
                _lastTouchState = currentState;
                _touchStartTime = now;
            }
        }

        // Check for very long press (4s) while key is still held - fires immediately
        if (_pressStartTime > 0 && !_veryLongPressTriggered) {
            if ((now - _pressStartTime) >= _veryLongPressThreshold) {
                _tapEvent = VERY_LONG_PRESS;
                _veryLongPressTriggered = true;
                _longPressTriggered = true;  // Suppress LONG_PRESS on release
                Serial.println("Very long press detected (4s) - triggering sleep!");
            }
        }
    }

    TapType getTapEvent() {
        TapType event = _tapEvent;
        _tapEvent = NONE;  // Clear event after reading
        return event;
    }

    bool isTouched() {
        if (!_isInitialized) return false;
        return digitalRead(TOUCH_SENSOR_PIN) == HIGH;
    }

    // Debounced "finger is on the pad" state and how long it has been held (ms).
    // Used for on-screen feedback while holding (squint, 2s cue, 4s sleep hint).
    bool isPressed() const {
        return _isInitialized && _pressStartTime > 0;
    }

    uint32_t getPressDuration() const {
        return isPressed() ? millis() - _pressStartTime : 0;
    }

private:
    bool _isInitialized;
    TapType _tapEvent;
    bool _lastTouchState;
    uint32_t _touchStartTime;           // Last debounce edge time
    uint32_t _pressStartTime;           // When the current press started (0 = not pressed)
    bool _longPressTriggered;           // True if long press threshold passed for this press
    bool _veryLongPressTriggered;       // True if very long press (4s) already fired
    uint32_t _touchDebounceTime;
    uint32_t _patThreshold;             // Min duration for a pat (600ms), fires on release
    uint32_t _longPressThreshold;       // Duration for long press (2000ms), fires on release
    uint32_t _veryLongPressThreshold;   // Duration for very long press (4000ms), fires while held
};

#endif // TOUCH_SENSOR_MANAGER_H
