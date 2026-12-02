#ifndef EMOTION_SCHEDULER_H
#define EMOTION_SCHEDULER_H

#include <Arduino.h>
#include "Face.h"
#include "AudioManager.h"
#include "PowerManager.h"
#include "AsyncTimer.h"
#include "Animations.h"
#include "FaceEmotions.hpp"
#include "MenuDrawer.h"

// Manages emotion changes and audio synchronization
class EmotionScheduler {
public:
    enum RotateMode {
        ROTATE_MODE_NONE = 0,
        ROTATE_MODE_1 = 1,     // Rotate changes MP3 file
        ROTATE_MODE_2 = 2      // Rotate changes volume
    };

    EmotionScheduler() :
        _face(nullptr),
        _audioManager(nullptr),
        _powerManager(nullptr),
        _currentEmotion(NORMAL),
        _inTapMode(false),
        _rotateMode(ROTATE_MODE_NONE),
        _randomChangeInterval(15000),  // 15 seconds
        _tapModeStartTime(0),
        _lastMotionTime(0),
        _motionIdleThreshold(5000),  // 5 seconds of no motion
        _readyForMotionTrigger(false),
        _wasMoving(false),
        _lastRotationCheck(0),
        _rotateModeStartTime(0),
        _lastRotationTime(0),
        _rotateModeTimeout(45000),   // 45 seconds timeout
        _enterRotateModeAnimation(200),  // 200ms animation
        _exitRotateModeAnimation(200),
        _lastShakeTime(0),
        _shakeCooldown(10000),       // 10s cooldown between shake reactions
        _isInShakenMode(false),
        _rotateMode1Playing(false),
        _wavePhase(0.0f),
        _waveformFading(false),
        _waveformFadeStartTime(0),
        _transitionBuzzActive(false),
        _transitionBuzzEndTime(0),
        _needRotationReset(false),
        _shownSleepy(false),
        _lastSleepWaitLog(0),
        _pickupPending(false),
        _pickupDueTime(0)
    {}

    void begin(Face* face, AudioManager* audio, PowerManager* power, MotionManager* motion = nullptr) {
        _face = face;
        _audioManager = audio;
        _powerManager = power;
        _motion = motion;
        _lastMoodDecay = millis();
        Serial.print("Mood (kept through deep sleep): ");
        Serial.println(s_mood);

        // Set singleton instance for static callbacks
        _instance = this;

        // Set up overlay callback
        _face->OverlayCallback = nullptr;  // Will be set when entering rotate modes

        // Start random emotion timer
        _randomChangeTimer.setInterval(_randomChangeInterval);
        _randomChangeTimer.start();

        // Initialize motion tracking
        _lastMotionTime = millis();
        _readyForMotionTrigger = false;
        _wasMoving = false;

        // Initialize ADC for audio waveform display (DAC_L from DFPlayer via AC-coupling)
        // analogReadResolution and default 11dB attenuation cover the full 0-3.3V range
        analogReadResolution(12);
        pinMode(AUDIO_ADC_PIN, INPUT);
        // Warm up ADC — first reads after power-on can be inaccurate
        for (int i = 0; i < 8; i++) { analogRead(AUDIO_ADC_PIN); }
        Serial.printf("Audio ADC initialized on GPIO%d\n", AUDIO_ADC_PIN);

        Serial.println("EmotionScheduler initialized");
    }

    void update() {
        if (_face == nullptr || _powerManager == nullptr) return;

        // Woken from sleepy (motion, shake, touch): undo the sleepy look
        if ((_shownSleepy || _yawning) && _powerManager->getState() == POWER_ACTIVE) {
            wakeFromSleepy();
        }

        // Mood slowly drifts back to neutral (1 step / 15s)
        if (millis() - _lastMoodDecay >= 15000) {
            _lastMoodDecay = millis();
            if (s_mood > 0) s_mood--;
            else if (s_mood < 0) s_mood++;
        }

        // Check rotate mode timeout (45 seconds of no rotation)
        if (_rotateMode != ROTATE_MODE_NONE) {
            // In rotate mode 1 playing state: check if playback has ended
            if (_rotateMode == ROTATE_MODE_1 && _rotateMode1Playing) {
                if (_waveformFading) {
                    // Fade-out in progress — exit once 600ms elapsed
                    if (millis() - _waveformFadeStartTime >= 600) {
                        _waveformFading = false;
                        Serial.println("Waveform fade-out complete - exiting to eyes");
                        exitRotateMode();
                    }
                } else if (!_audioManager->isPlaying()) {
                    // Track finished — start fade-out
                    Serial.println("Rotate mode 1 playback finished - fading out waveform");
                    _waveformFading = true;
                    _waveformFadeStartTime = millis();
                }
                return;  // Don't time out while playing or fading
            }
            // MP3 picker: play the chosen track once the countdown bar is full
            if (_rotateMode == ROTATE_MODE_1 && _selTrack > 0 && _countdownStart != 0 &&
                millis() - _countdownStart >= PLAY_DELAY_MS) {
                startSelectedTrack();
                return;
            }
            uint32_t now = millis();
            if ((now - _lastRotationTime) >= _rotateModeTimeout) {
                Serial.println("Rotate mode timeout (45s no rotation) - exiting");
                exitRotateMode();
            }
            return;  // Don't do other updates in rotate mode
        }

        // Clear brief transition buzz when its duration expires
        if (_transitionBuzzActive && !_isInShakenMode && millis() >= _transitionBuzzEndTime) {
            _face->RightEye.Variation2.Clear();
            _face->LeftEye.Variation2.Clear();
            _transitionBuzzActive = false;
        }

        // While in shaken mode: hold angry expression until MP3 finishes, then resume normal
        if (_isInShakenMode) {
            // A hard shake (big spike within the first 0.5s) makes the eyes dizzy for a bit
            uint32_t sinceShake = millis() - _lastShakeTime;
            if (!_dizzyChecked && sinceShake < 500 && _motion != nullptr &&
                _motion->getPeakSpike() > HARD_SHAKE_G) {
                _dizzyChecked = true;
                Serial.println("Hard shake - dizzy!");
                _face->SetSpecialEyes(Face::EYES_DIZZY);
                _dizzyUntil = millis() + DIZZY_MS;
                adjustMood(-10, "hard shake");
            }
            if (_face->SpecialEyes == Face::EYES_DIZZY && (int32_t)(millis() - _dizzyUntil) >= 0) {
                _face->SetSpecialEyes(Face::EYES_NORMAL);  // recover into the angry eyes
                _face->Squash(1.12f, 0.85f, 90);
            }

            if (!_audioManager->isPlaying()) {
                // Audio finished - clear buzz, exit shaken mode, return to normal
                _face->RightEye.Variation2.Clear();
                _face->LeftEye.Variation2.Clear();
                _face->SetSpecialEyes(Face::EYES_NORMAL);
                _isInShakenMode = false;
                Serial.println("Shaken mode ended - returning to normal");
                changeEmotionTo(NORMAL);
                _randomChangeTimer.restart();
            }
            return;  // Stay in angry, don't allow any other emotion changes
        }

        // Check power state - force SLEEPY emotion if in sleepy mode OR deep sleep mode
        // BUT only if audio playback has completed
        PowerState powerState = _powerManager->getState();
        if (powerState == POWER_SLEEPY || powerState == POWER_DEEP_SLEEP) {
            if (!_shownSleepy) {
                // Wait for any sound to finish before getting sleepy
                if (!_yawning && _audioManager != nullptr && _audioManager->isPlaying()) {
                    if (millis() - _lastSleepWaitLog > 1000) {
                        Serial.println("PowerManager wants sleepy mode, but audio is still playing - waiting...");
                        _lastSleepWaitLog = millis();
                    }
                    // Don't enter sleepy mode yet, but don't do random changes either
                    return;
                }

                uint32_t now = millis();
                if (!_yawning) {
                    // Big stretch first, like a yawn...
                    Serial.println("Getting sleepy - yawn");
                    _yawning = true;
                    _yawnStart = now;
                    _face->RandomLook = false;
                    _face->LookFront();
                    _face->Squash(0.88f, 1.2f, 450);
                    _audioManager->playSleepSound();
                } else if (now - _yawnStart >= 520) {
                    // ...then the eyelids slowly droop, the screen dims and the Zzz start
                    Serial.println("PowerManager in POWER_SLEEPY/POWER_DEEP_SLEEP state - sleepy eyes");
                    _yawning = false;
                    _shownSleepy = true;
                    changeEmotionTo(SLEEPY, 1400);
                    _face->SetBrightness(_face->SleepyBrightness);
                    if (_rotateMode == ROTATE_MODE_NONE) _face->OverlayCallback = staticDrawZzzOverlay;
                }
            }
            return;  // Don't do random changes in sleepy mode
        }

        // Don't do random changes in tap mode or rotate modes
        if (_inTapMode || _rotateMode != ROTATE_MODE_NONE) {
            return;
        }

        // Check for random emotion change
        if (_randomChangeTimer.isExpired()) {
            changeEmotionRandom();
            _randomChangeTimer.restart();
        }
    }

    void handleMotion(MotionManager* motionManager) {
        if (motionManager == nullptr) return;
        _motion = motionManager;

        uint32_t now = millis();
        bool isCurrentlyMoving = motionManager->isMoving();

        // Only react when nothing else owns the face/audio: not in MP3/volume mode (rotation
        // is motion there and would interrupt the user's track), not while shaken, not while
        // sleepy (the wake-up reaction handles that)
        bool canReact = _rotateMode == ROTATE_MODE_NONE && !_isInShakenMode &&
                        _powerManager != nullptr && _powerManager->getState() == POWER_ACTIVE;

        // Fire a queued pick-up reaction once its short wait is over - unless a shake
        // (handleShake() cancels it) or something else has taken over the face meanwhile
        if (_pickupPending && (int32_t)(now - _pickupDueTime) >= 0) {
            _pickupPending = false;
            if (canReact) {
                Serial.println("Picked up after 5s idle - reacting");
                changeEmotionPickedUp();
                _randomChangeTimer.restart();
            }
        }

        if (isCurrentlyMoving) {
            // Motion detected - check if we're ready to trigger emotion change
            if (_readyForMotionTrigger && !_wasMoving && canReact) {
                // Picked up after resting. The start of a shake looks exactly like this, so
                // wait briefly: if it turns into a shake, the shake reaction plays instead of
                // this one starting and immediately being cut off.
                _pickupPending = true;
                _pickupDueTime = now + PICKUP_REACTION_DELAY_MS;
            }
            if (!_wasMoving) _readyForMotionTrigger = false;  // wait for next 5s idle period
            // Update last motion time when motion is detected
            _lastMotionTime = now;
            _wasMoving = true;
        } else {
            // No motion - check if we've been idle for 5 seconds
            if (_wasMoving) {
                // Motion just stopped - reset idle timer
                _lastMotionTime = now;
            }
            
            uint32_t idleTime = now - _lastMotionTime;
            if (idleTime >= _motionIdleThreshold && !_readyForMotionTrigger) {
                Serial.println("5 seconds of no motion - ready to trigger emotion on next motion");
                _readyForMotionTrigger = true;
            }
            _wasMoving = false;
        }
    }

    void handleShake() {
        // A shake is never a gentle pick-up: drop any queued pick-up reaction
        _pickupPending = false;

        uint32_t now = millis();
        if (now - _lastShakeTime < _shakeCooldown) {
            return;
        }
        _lastShakeTime = now;

        Serial.println("Shake detected! Getting angry!");

        // Pick random angry emotion
        FaceEmotions shakeEmotions[] = {ANGRY, FURIOUS};
        FaceEmotions emotion = shakeEmotions[random(0, 2)];

        // Enter shaken mode first (hold angry and buzz until the MP3 finishes). Doing it
        // before changeEmotionTo() stops that from adding its random glitch buzz, and
        // clearing the glitch flag stops a leftover one from wiping the eyes' idle
        // variation once the shake is over.
        _isInShakenMode = true;
        _transitionBuzzActive = false;
        _dizzyChecked = false;
        _face->SquintTarget = 0.0f;
        adjustMood(-15, "shaken");

        changeEmotionTo(emotion);
        _audioManager->playFolderFile(3, 5);  // Dedicated shake sound (03/005.mp3), distinct from folder 01 emotion sounds

        // Apply rapid horizontal vibration via Variation2 (80ms period, ±2px)
        _face->RightEye.Variation2.Values.OffsetX = 2;
        _face->RightEye.Variation2.Animation.SetTriangle(80, 0);
        _face->RightEye.Variation2.Animation.Restart();
        _face->LeftEye.Variation2.Values.OffsetX = 2;
        _face->LeftEye.Variation2.Animation.SetTriangle(80, 0);
        _face->LeftEye.Variation2.Animation.Restart();

        // Reset random timer to prevent immediate change
        _randomChangeTimer.restart();
    }

    void handleTap(int tap) {
        // Accept tap as int for compatibility with both TouchSensorManager and MotionManager
        // 0 = NONE, 1 = SINGLE_TAP, 2 = LONG_PRESS, 3 = VERY_LONG_PRESS
        if (tap == 0) return;  // NONE

        if (tap == 3) {  // VERY_LONG_PRESS (4s) - manual deep sleep trigger
            Serial.println("Very long press (4s) - triggering sleep sequence");

            // Clear shaken mode if active
            if (_isInShakenMode) {
                _face->RightEye.Variation2.Clear();
                _face->LeftEye.Variation2.Clear();
                _isInShakenMode = false;
            }
            _face->SetSpecialEyes(Face::EYES_NORMAL);
            _face->SquintTarget = 0.0f;
            _face->Beat = 0.0f;

            // Exit any rotate mode cleanly
            if (_rotateMode != ROTATE_MODE_NONE) {
                _rotateMode = ROTATE_MODE_NONE;
                _face->HideEyes = false;
                _face->OverlayCallback = nullptr;
            }

            // Stop any playing audio
            if (_audioManager->isPlaying()) {
                _audioManager->stopPlayback();
            }

            // Request deep sleep - EmotionScheduler::update() will handle
            // the sleepy eyes + sleep sound before the main loop executes sleep
            _powerManager->requestSleep();
            return;
        }

        if (tap == 4) {  // PAT (released after 0.6-2s)
            if (_rotateMode != ROTATE_MODE_NONE) {
                tap = 1;  // in MP3/volume mode a slightly longer press still works as a tap
            } else {
                Serial.println("Pat on the head - happy!");
                adjustMood(8, "pat");
                if (!_isInShakenMode) {
                    changeEmotionTo(HAPPY);
                    _audioManager->playEmotion(HAPPY);
                }
                _face->Squash(1.1f, 0.88f, 100);
                _randomChangeTimer.restart();
                return;
            }
        }

        // Soft squash "boop" for any other tap
        _face->Squash(1.12f, 0.85f, 90);

        if (tap == 2) {  // LONG_PRESS
            // Long press: enter rotate mode 2 (volume control) OR stop playback if not in rotate mode
            if (_rotateMode == ROTATE_MODE_NONE) {
                // Not in rotate mode - stop any playing audio first, then enter rotate mode 2
                if (_audioManager->isPlaying()) {
                    Serial.println("Long press - stopping playback");
                    _audioManager->stopPlayback();
                }
                Serial.println("Long press - entering rotate mode 2 (volume control)");
                enterRotateMode2();
            } else {
                // Already in a rotate mode - ignore long press
                Serial.println("Long press ignored - already in rotate mode");
            }
            return;
        }

        // Single tap behavior depends on current state
        if (_rotateMode == ROTATE_MODE_NONE) {
            // Not in rotate mode - stop any playing audio first, then enter rotate mode 1
            if (_audioManager->isPlaying()) {
                Serial.println("Single tap - stopping playback");
                _audioManager->stopPlayback();
            }
            Serial.println("Single tap - entering rotate mode 1 (MP3 file change)");
            enterRotateMode1();
        } else if (_rotateMode == ROTATE_MODE_1 && _rotateMode1Playing) {
            // Single tap during playback: cancel track and return to selection state
            Serial.println("Single tap - cancelling playback, returning to MP3 selection");
            _audioManager->stopPlayback();
            _rotateMode1Playing = false;
            _waveformFading = false;
            _face->Beat = 0.0f;
            _face->HideEyes = true;
            _face->OverlayCallback = staticDrawRotateMode1Overlay;
            _lastRotationTime = millis();
            _countdownStart = 0;      // no auto-play until another track is picked
            _needRotationReset = true; // "level" = however it's held now
        } else {
            // In rotate mode (idle) - exit it
            Serial.println("Single tap - exiting rotate mode");
            exitRotateMode();
        }

        _randomChangeTimer.restart();
    }

    // Feedback while the touch pad is held: the eyes squint happily (being petted),
    // blink at 2s (let go now = volume mode) and the screen dims from 3s (keep holding
    // = sleep at 4s). Call every frame.
    void updateTouchHold(bool pressed, uint32_t heldMs) {
        if (_face == nullptr || _powerManager == nullptr) return;
        bool active = _powerManager->getState() == POWER_ACTIVE;
        bool canShow = pressed && active && _rotateMode == ROTATE_MODE_NONE && !_isInShakenMode;

        if (!canShow) {
            if (_holdActive) {
                _holdActive = false;
                _face->SquintTarget = 0.0f;
                if (active) _face->SetBrightness(_face->NormalBrightness);
            }
            if (!pressed) _holdCueGiven = false;
            return;
        }

        _holdActive = true;
        float s = heldMs < 150 ? 0.0f : (heldMs - 150) / 700.0f;
        _face->SquintTarget = s > 1.0f ? 1.0f : s;

        if (!_holdCueGiven && heldMs >= 2000) {
            _holdCueGiven = true;
            _face->DoBlink();
        }
        if (heldMs >= 3000) {
            float k = (heldMs - 3000) / 1000.0f;
            if (k > 1.0f) k = 1.0f;
            int b = _face->NormalBrightness - (int)((_face->NormalBrightness - _face->SleepyBrightness) * k);
            _face->SetBrightness((uint8_t)b);
        }
    }

    int8_t getMood() const { return s_mood; }

    void setTapMode(bool enabled) {
        _inTapMode = enabled;
        if (!enabled) {
            Serial.println("Exiting tap mode");
            _randomChangeTimer.restart();
        }
    }

    bool inTapMode() const {
        return _inTapMode;
    }

    RotateMode getRotateMode() const {
        return _rotateMode;
    }

    // Menus are driven like a joystick: tilt the device left/right from where it was held
    // when the menu opened. Tilting past TILT_STEP_DEG = one step; keep holding to repeat;
    // come back towards level to arm the next step. The tilt meter shows all of this.
    void handleRotation(MotionManager* motionManager) {
        if (_rotateMode == ROTATE_MODE_NONE || motionManager == nullptr) {
            return;
        }
        uint32_t now = millis();

        // Track playing: tilting does nothing (tap to go back to the picker)
        if (_rotateMode == ROTATE_MODE_1 && _rotateMode1Playing) {
            _lastRotationTime = now;  // don't time out mid-song
            return;
        }

        float angle = motionManager->getAngleX();
        if (_needRotationReset) {
            _tiltRef = angle;
            _tiltArmed = true;
            _needRotationReset = false;
        }
        float d = angle - _tiltRef;
        while (d > 180.0f) d -= 360.0f;
        while (d < -180.0f) d += 360.0f;
        // Near level, slowly follow the hand so a drifting grip doesn't creep towards a step
        if (fabsf(d) < TILT_REARM_DEG) _tiltRef += d * 0.01f;
        _tilt = d;
        if (fabsf(d) >= TILT_REARM_DEG) _lastRotationTime = now;  // being used: no timeout

        int step = 0;
        if (_tiltArmed) {
            if (d >= TILT_STEP_DEG) step = 1;
            else if (d <= -TILT_STEP_DEG) step = -1;
            if (step != 0) {
                _tiltArmed = false;
                _nextRepeatTime = now + TILT_FIRST_REPEAT_MS;
            }
        } else if (fabsf(d) < TILT_REARM_DEG) {
            _tiltArmed = true;  // back near level: ready for the next step
        } else if (fabsf(d) >= TILT_STEP_DEG && (int32_t)(now - _nextRepeatTime) >= 0) {
            step = d > 0 ? 1 : -1;  // held past the step point: auto-repeat
            _nextRepeatTime = now + (_rotateMode == ROTATE_MODE_2 ? VOLUME_REPEAT_MS : TRACK_REPEAT_MS);
        }

        if (step != 0) {
            _lastRotationTime = now;
            _stepFlashSide = step;
            _stepTime = now;
        }

        if (_rotateMode == ROTATE_MODE_1) {
            if (step != 0) {
                int count = _audioManager->getTrackCount();
                if (_selTrack == 0) {
                    _selTrack = step > 0 ? 1 : count;  // first tilt: right = first, left = last
                } else {
                    _selTrack += step;
                    if (_selTrack > count) _selTrack = 1;
                    if (_selTrack < 1) _selTrack = count;
                }
                _slideDir = step;
                _selectionMade = true;
                Serial.print("Track selected: 02/");
                Serial.println(_selTrack);
            }
            // Countdown to play runs while held level after picking a track
            if (_selectionMade && _selTrack > 0 && fabsf(d) < TILT_REARM_DEG && step == 0) {
                if (_countdownStart == 0) _countdownStart = now;
            } else {
                _countdownStart = 0;
            }
        } else if (_rotateMode == ROTATE_MODE_2 && step != 0) {
            int level = _audioManager->getCurrentVolume() / 2;
            int newLevel = level + step;
            if (newLevel < 0) newLevel = 0;
            if (newLevel > VOLUME_LEVELS) newLevel = VOLUME_LEVELS;
            if (newLevel != level) {
                _audioManager->setVolume(newLevel * 2);
                Serial.print(step > 0 ? "Volume up: " : "Volume down: ");
                Serial.println(newLevel);
            }
            // Bar to blink: the one just filled (up) or just emptied (down); at a limit,
            // blink the end bar so the "can't go further" is visible
            _volFlashBar = step > 0 ? newLevel - 1 : newLevel;
            if (newLevel == level) _volFlashBar = step > 0 ? VOLUME_LEVELS - 1 : 0;
            // Test tone at the new level so the user can judge it
            _audioManager->stopPlayback();
            _audioManager->playFolderFile(3, 4);
        }
    }

private:
    void startSelectedTrack() {
        _countdownStart = 0;
        _selectionMade = false;  // replaying needs a new pick
        _audioManager->stopPlayback();
        _audioManager->playFolderFile(2, _selTrack, AudioManager::LONG_TRACK_TIMEOUT);
        _rotateMode1Playing = true;
        _wavePhase = 0.0f;
        _face->HideEyes = false;
        _face->OverlayCallback = staticDrawPlaybackOverlay;
        _lastRotationTime = millis();
        Serial.print("Playing track 02/");
        Serial.println(_selTrack);
    }

    void enterRotateMode1() {
        _rotateMode = ROTATE_MODE_1;
        _selTrack = 0;                 // nothing chosen yet: first tilt right = track 1
        _selectionMade = false;
        _countdownStart = 0;
        _slideDir = 0;
        _stepFlashSide = 0;
        _tilt = 0.0f;
        _rotateModeStartTime = millis();
        _lastRotationTime = millis();  // Initialize rotation timer
        _rotateMode1Playing = false;   // Start in selection (idle) state
        _waveformFading = false;
        _wavePhase = 0.0f;
        _needRotationReset = true;
        _face->Beat = 0.0f;
        _face->SquintTarget = 0.0f;

        // Hide eyes and set overlay callback
        _face->HideEyes = true;
        _face->OverlayCallback = staticDrawRotateMode1Overlay;
        _enterRotateModeAnimation.Restart();
        _face->LookFront();

        // Play mode-entry sound from folder 03, file 002
        _audioManager->playFolderFile(3, 2);

        // Don't start playing MP3 yet - wait for rotation
        Serial.print("Entering MP3 mode - tilt 15 degrees to pick a track from folder 02 (");
        Serial.print(_audioManager->getTrackCount());
        Serial.println(" tracks), hold level to play");
        Serial.println("Rotate mode 1 active - will timeout after 45s of no rotation");
    }

    void enterRotateMode2() {
        _rotateMode = ROTATE_MODE_2;
        _rotateModeStartTime = millis();
        _lastRotationTime = millis();  // Initialize rotation timer
        _needRotationReset = true;
        _stepFlashSide = 0;
        _volFlashBar = -1;
        _tilt = 0.0f;

        // Hide eyes and set overlay callback
        _face->HideEyes = true;
        _face->OverlayCallback = staticDrawRotateMode2Overlay;
        _enterRotateModeAnimation.Restart();
        _face->LookFront();

        // Play mode-entry sound from folder 03, file 003
        _audioManager->playFolderFile(3, 3);

        Serial.print("Volume mode - tilt 15 degrees right/left to change volume (current level: ");
        Serial.print(_audioManager->getCurrentVolume() / 2);
        Serial.println(")");
        Serial.println("Will timeout after 45s of no rotation");
    }

    void exitRotateMode() {
        RotateMode previousMode = _rotateMode;
        _rotateMode = ROTATE_MODE_NONE;
        _rotateMode1Playing = false;
        _waveformFading = false;

        // Restore eyes and clear overlay callback
        _face->HideEyes = false;
        _face->OverlayCallback = nullptr;
        _face->Beat = 0.0f;
        if (_currentEmotion == SLEEPY) changeEmotionTo(NORMAL);  // left a mode we entered while drowsy

        // Play exit animation based on which mode we're exiting
        _exitRotateModeAnimation.Restart();

        // Exit animations are non-blocking: they play out over the next frames while the
        // loop keeps running (the old delay() versions froze the loop and never rendered)
        if (previousMode == ROTATE_MODE_1) {
            // Rotate mode 1 exit: quick double blink + a curious glance around
            _face->DoDoubleBlink();
            _face->GlanceLeftRight();
            Serial.println("Exiting rotate mode 1");
            _audioManager->playFolderFile(3, 6);
        } else if (previousMode == ROTATE_MODE_2) {
            // Rotate mode 2 exit: eyes roll around in a circle
            _face->LookAroundCircle();
            _audioManager->playFolderFile(3, 6);
        }
        _randomChangeTimer.restart();

        Serial.println("Rotate mode exited - normal behavior resumed");
    }
    void changeEmotionRandom() {
        // Exclude SLEEPY and strong negative emotions from random changes
        FaceEmotions exclude[] = {SLEEPY, ANGRY, FURIOUS};
        FaceEmotions newEmotion = _face->Behavior.GetRandomEmotionExcluding(exclude, 3, s_mood);

        // Don't repeat the same emotion
        if (newEmotion == _currentEmotion) {
            // Try one more time
            newEmotion = _face->Behavior.GetRandomEmotionExcluding(exclude, 3, s_mood);
        }

        changeEmotionTo(newEmotion);
        _audioManager->playEmotion(newEmotion);
    }

    // Reaction when picked up / moved after resting: always something cute and positive
    void changeEmotionPickedUp() {
        static const FaceEmotions reactions[] = {SURPRISED, HAPPY, CURIOUS, EXCITED};
        int idx = random(0, 4);
        if (reactions[idx] == _currentEmotion) idx = (idx + random(1, 4)) % 4;
        FaceEmotions e = reactions[idx];
        adjustMood(3, "picked up gently");
        changeEmotionTo(e);
        _face->DoBlink();
        _audioManager->playEmotion(e);
    }

    void changeEmotionTo(FaceEmotions emotion, uint16_t transitionMs = 400) {
        Serial.print("Changing emotion to: ");
        Serial.println(getEmotionName(emotion));

        _currentEmotion = emotion;
        _face->Expression.SetTransitionTime(transitionMs);
        
        // Use GoTo_* methods based on emotion
        switch(emotion) {
            case NORMAL: _face->Expression.GoTo_Normal(); break;
            case HAPPY: _face->Expression.GoTo_Happy(); break;
            case ANGRY: _face->Expression.GoTo_Angry(); break;
            case SAD: _face->Expression.GoTo_Sad(); break;
            case SURPRISED: _face->Expression.GoTo_Surprised(); break;
            case SLEEPY: _face->Expression.GoTo_Sleepy(); break;
            case SCARED: _face->Expression.GoTo_Scared(); break;
            case FURIOUS: _face->Expression.GoTo_Furious(); break;
            case EXCITED: _face->Expression.GoTo_Excited(); break;
            case DISAPPOINTED: _face->Expression.GoTo_Disappointed(); break;
            case CONFUSED: _face->Expression.GoTo_Confused(); break;
            case CURIOUS: _face->Expression.GoTo_Curious(); break;
            case BORED: _face->Expression.GoTo_Bored(); break;
            case WORRIED: _face->Expression.GoTo_Worried(); break;
            case ANNOYED: _face->Expression.GoTo_Annoyed(); break;
            case SUSPICIOUS: _face->Expression.GoTo_Suspicious(); break;
            case SKEPTICAL: _face->Expression.GoTo_Skeptical(); break;
            case FRUSTRATED: _face->Expression.GoTo_Frustrated(); break;
        }

        // Squash & stretch accents: startled emotions stretch tall, angry ones squash down
        switch (emotion) {
            case SURPRISED: case SCARED: case EXCITED:
                _face->Squash(0.9f, 1.15f, 120);
                break;
            case ANGRY: case FURIOUS:
                _face->Squash(1.1f, 0.88f, 120);
                break;
            default:
                break;
        }

        // Randomly fire a brief glitch buzz on emotion change (~25% chance)
        // Skip for SLEEPY and while shaken mode is managing Variation2
        if (emotion != SLEEPY && !_isInShakenMode && random(0, 4) == 0) {
            uint8_t period = 80 + (uint8_t)(random(0, 3)) * 25;  // 80, 105, or 130 ms period
            uint16_t duration = 100 + (uint16_t)(random(0, 4)) * 30;  // 100–190 ms total
            _face->RightEye.Variation2.Values.OffsetX = 2;
            _face->RightEye.Variation2.Animation.SetTriangle(period, 0);
            _face->RightEye.Variation2.Animation.Restart();
            _face->LeftEye.Variation2.Values.OffsetX = 2;
            _face->LeftEye.Variation2.Animation.SetTriangle(period, 0);
            _face->LeftEye.Variation2.Animation.Restart();
            _transitionBuzzActive = true;
            _transitionBuzzEndTime = millis() + duration;
        }
    }

    // Undo the sleepy look: brightness, Zzz, gaze; open the eyes unless something else
    // (a shake, MP3/volume mode) owns the face right now
    void wakeFromSleepy() {
        bool sleepyFace = _currentEmotion == SLEEPY || _yawning;
        Serial.println("Woke up from sleepy mode");
        _shownSleepy = false;
        _yawning = false;
        _face->RandomLook = true;
        _face->SetBrightness(_face->NormalBrightness);
        if (_face->OverlayCallback == staticDrawZzzOverlay) _face->OverlayCallback = nullptr;
        if (sleepyFace && !_isInShakenMode && _rotateMode == ROTATE_MODE_NONE) {
            changeEmotionTo(NORMAL, 700);
            _face->DoDoubleBlink();
        }
        _randomChangeTimer.restart();
    }

    void adjustMood(int delta, const char* why) {
        int m = (int)s_mood + delta;
        if (m > 100) m = 100;
        if (m < -100) m = -100;
        s_mood = (int8_t)m;
        Serial.print("Mood ");
        Serial.print(delta > 0 ? "+" : "");
        Serial.print(delta);
        Serial.print(" (");
        Serial.print(why);
        Serial.print(") -> ");
        Serial.println(s_mood);
    }

    Face* _face;
    AudioManager* _audioManager;
    PowerManager* _powerManager;
    MotionManager* _motion = nullptr;

    FaceEmotions _currentEmotion;
    bool _inTapMode;
    RotateMode _rotateMode;
    AsyncTimer _randomChangeTimer;
    uint32_t _randomChangeInterval;
    uint32_t _tapModeStartTime;
    uint32_t _lastMotionTime;
    uint32_t _motionIdleThreshold;
    bool _readyForMotionTrigger;
    bool _wasMoving;

    // Rotate mode state
    uint32_t _lastRotationCheck;
    uint32_t _rotateModeStartTime;      // When rotate mode was entered
    uint32_t _lastRotationTime;         // Last time rotation was detected
    uint32_t _rotateModeTimeout;        // Timeout for rotate mode (45s)
    RampAnimation _enterRotateModeAnimation;
    RampAnimation _exitRotateModeAnimation;

    // Tilt "joystick" for the MP3 and volume menus
    static constexpr float TILT_STEP_DEG = 15.0f;   // tilt for one step
    static constexpr float TILT_REARM_DEG = 7.0f;   // back within this = level / ready again
    static const uint32_t TILT_FIRST_REPEAT_MS = 700; // hold past the step point: repeat after...
    static const uint32_t TRACK_REPEAT_MS = 450;     // ...then every
    static const uint32_t VOLUME_REPEAT_MS = 300;
    static const uint32_t PLAY_DELAY_MS = 1200;      // hold level this long to play the pick
    static const int VOLUME_LEVELS = 15;             // DFPlayer volume 0..30 in steps of 2
    float _tilt = 0.0f;               // current tilt vs. level (deg, + = right)
    float _tiltRef = 0.0f;            // "level" angle
    bool _tiltArmed = true;
    uint32_t _nextRepeatTime = 0;
    int _stepFlashSide = 0;           // side of the last step, for the meter highlight
    uint32_t _stepTime = 0;

    // MP3 picker
    int _selTrack = 0;                // 0 = nothing picked yet
    bool _selectionMade = false;      // a track was picked since entering / last play
    uint32_t _countdownStart = 0;     // 0 = not counting down
    int _slideDir = 0;                // carousel slide direction of the last step

    // Volume screen
    int _volFlashBar = -1;

    // Shake handling
    uint32_t _lastShakeTime;            // Last time a shake was handled
    uint32_t _shakeCooldown;            // Minimum ms between shake reactions
    bool _isInShakenMode;               // True while holding angry + buzzing during MP3 playback

    // Rotate mode 1 playback state
    bool _rotateMode1Playing;           // True while a folder-02 track is playing
    float _wavePhase;                   // Phase for scrolling wave animation during playback
    bool _waveformFading;               // True during waveform fade-out after playback ends
    uint32_t _waveformFadeStartTime;    // Timestamp when fade-out started

    // Transition buzz (brief glitch on emotion change)
    bool _transitionBuzzActive;         // True while a transition buzz is running
    uint32_t _transitionBuzzEndTime;    // millis() when buzz should be cleared

    bool _needRotationReset;            // Take the current angle as "level" on next handleRotation()
    bool _shownSleepy;                  // Sleepy face shown because of power state
    uint32_t _lastSleepWaitLog;         // Throttle for "waiting for audio" log

    // Pick-up reaction waits this long so the start of a shake isn't mistaken for it
    static const uint32_t PICKUP_REACTION_DELAY_MS = 200;
    bool _pickupPending;                // Pick-up reaction queued
    uint32_t _pickupDueTime;            // millis() when the queued reaction fires

    // Hard shake -> dizzy eyes
    static constexpr float HARD_SHAKE_G = 1.3f;   // spike above baseline (g) counted as hard (normal shake: 0.8g; sensor range is +-2g)
    static const uint32_t DIZZY_MS = 1500;
    bool _dizzyChecked = false;
    uint32_t _dizzyUntil = 0;

    // Sleepy sequence
    bool _yawning = false;
    uint32_t _yawnStart = 0;

    // Touch-hold feedback
    bool _holdActive = false;
    bool _holdCueGiven = false;

    // Mood (-100..100). Kept in RTC memory so it survives deep sleep (reset on power-off).
    static int8_t s_mood;
    uint32_t _lastMoodDecay = 0;

    // Music pulse envelope (from the audio waveform ADC)
    float _levelMax = 60.0f;
    float _envFast = 0.0f;
    float _envSlow = 0.0f;

    // Static overlay rendering methods (to be used as callbacks)
    static EmotionScheduler* _instance;  // Singleton instance for static callbacks

    void drawRotateMode1Overlay() {
        // MP3 picker: header, track carousel with countdown, tilt meter
        uint32_t now = millis();
        int count = _audioManager->getTrackCount();
        char right[12];
        if (_selTrack > 0) snprintf(right, sizeof(right), "%d/%d", _selTrack, count);
        else snprintf(right, sizeof(right), "%d songs", count);
        MenuDrawer::NoteIcon(2, 0);
        MenuDrawer::Header("MUSIC", right);

        float slideT = (now - _stepTime) / 180.0f;
        if (slideT > 1.0f) slideT = 1.0f;
        float countdown = -1.0f;
        if (_countdownStart != 0) countdown = (now - _countdownStart) / (float)PLAY_DELAY_MS;
        MenuDrawer::TrackPicker(_selTrack, count, _slideDir, slideT, countdown);

        int flash = (now - _stepTime < 250) ? _stepFlashSide : 0;
        MenuDrawer::TiltMeter(_tilt, TILT_STEP_DEG, false, flash);
    }

    void drawRotateMode2Overlay() {
        // Volume: header, level number + bars, tilt meter with -/+
        uint32_t now = millis();
        int level = _audioManager->getCurrentVolume() / 2;
        char right[8];
        snprintf(right, sizeof(right), "%d%%", level * 100 / VOLUME_LEVELS);
        MenuDrawer::SpeakerIcon(1, 0, level == 0 ? 0 : (level < VOLUME_LEVELS / 2 ? 1 : 2));
        MenuDrawer::Header("VOLUME", right, 17);

        bool flashing = now - _stepTime < 300;
        bool flashOn = flashing && ((now - _stepTime) / 75) % 2 == 0;
        MenuDrawer::Volume(level, VOLUME_LEVELS, flashing ? _volFlashBar : -1, flashOn);

        int flash = (now - _stepTime < 250) ? _stepFlashSide : 0;
        MenuDrawer::TiltMeter(_tilt, TILT_STEP_DEG, true, flash);
    }

    void drawPlaybackOverlay() {
        // Show real-time audio waveform from GPIO5 (DFPlayer DAC_L, AC-coupled to ~1.65V bias)
        extern U8G2* u8g2;

        // Now playing: note + track number in the top-left corner
        char label[8];
        snprintf(label, sizeof(label), "%d", _selTrack);
        MenuDrawer::NoteIcon(1, 0);
        u8g2->setFont(u8g2_font_helvB08_tr);
        u8g2->drawStr(11, 9, label);

        // --- 1. Capture 128 ADC samples as fast as possible for a coherent snapshot ---
        int16_t samples[128];
        for (int i = 0; i < 128; i++) {
            samples[i] = (int16_t)analogRead(AUDIO_ADC_PIN);
        }

        // --- 2. Compute mean to dynamically remove DC bias ---
        int32_t sum = 0;
        for (int i = 0; i < 128; i++) sum += samples[i];
        int16_t mean = (int16_t)(sum / 128);

        // --- 3. Find peak deviation from mean for auto-scaling ---
        int16_t peak = 0;
        for (int i = 0; i < 128; i++) {
            int16_t dev = abs((int16_t)(samples[i] - mean));
            if (dev > peak) peak = dev;
        }
        // Noise floor: below 30 ADC counts (~25mV) treat as silence and show flat line
        if (peak < 30) peak = 0;

        // Eyes pulse with the music: compare a fast envelope of the level to a slow one,
        // so the eyes hop on beats/onsets rather than just sitting big when it's loud
        float level = (float)peak;
        _levelMax *= 0.995f;
        if (level > _levelMax) _levelMax = level;
        if (_levelMax < 60.0f) _levelMax = 60.0f;
        float norm = level / _levelMax;
        _envFast += (norm - _envFast) * (norm > _envFast ? 0.6f : 0.25f);
        _envSlow += (norm - _envSlow) * 0.03f;
        float beat = (_envFast - _envSlow) * 2.5f;
        if (beat < 0.0f) beat = 0.0f;
        beat = beat * 0.8f + _envFast * 0.2f;
        if (beat > 1.0f) beat = 1.0f;
        // Scale divisor: map ±peak to ±amplitude pixels (avoid divide-by-zero)
        int16_t scale = (peak < 1) ? 1 : peak;

        const int waveY = 60;   // Baseline row — bottom area of screen (rows 0-63)
        const int maxAmplitude = 4; // ±4 pixel max deflection
        // Scale amplitude down during fade-out
        float fadeScale = 1.0f;
        if (_waveformFading) {
            uint32_t elapsed = millis() - _waveformFadeStartTime;
            fadeScale = 1.0f - (float)elapsed / 600.0f;
            if (fadeScale < 0.0f) fadeScale = 0.0f;
        }
        const int amplitude = (int)(maxAmplitude * fadeScale);
        _face->Beat = beat * fadeScale;
        // Nothing to draw when fully faded — avoids a solid bottom-strip artifact
        if (amplitude == 0) return;

        for (int x = 0; x < 128; x++) {
            int centered = (int)(samples[x] - mean);
            int yOffset = (peak == 0) ? 0 : ((centered * amplitude) / scale);
            if (yOffset >  amplitude) yOffset =  amplitude;
            if (yOffset < -amplitude) yOffset = -amplitude;
            int y = waveY - yOffset;  // positive offset → draw above baseline
            if (y < 0) y = 0;
            if (y >= 64) continue;   // clamp: don't draw outside screen bounds
            // Fill from the waveform point down to the bottom of the display
            u8g2->drawVLine(x, y, 64 - y);
        }
    }

    void drawZzzOverlay() {
        // Little z's drifting up from the right eye while drowsy
        extern U8G2* u8g2;
        const uint32_t LIFE = 2400;
        uint32_t t = millis();
        for (int i = 0; i < 3; i++) {
            uint32_t age = (t + i * LIFE / 3) % LIFE;
            float p = age / (float)LIFE;  // 0..1 through the letter's life
            int x = 100 + (int)(p * 16.0f) + (int)(2.0f * sinf(p * 9.4f));
            int y = 26 - (int)(p * 22.0f);  // baseline
            if (p < 0.5f) {
                u8g2->setFont(u8g2_font_5x8_tr);
                u8g2->drawStr(x, y, "z");
            } else {
                u8g2->setFont(u8g2_font_6x10_tr);
                u8g2->drawStr(x, y, "Z");
            }
        }
        u8g2->setFont(u8g2_font_ncenB08_tr);
    }

    // Static wrappers for callbacks
    static void staticDrawZzzOverlay() {
        if (_instance) _instance->drawZzzOverlay();
    }

    static void staticDrawRotateMode1Overlay() {
        if (_instance) _instance->drawRotateMode1Overlay();
    }

    static void staticDrawRotateMode2Overlay() {
        if (_instance) _instance->drawRotateMode2Overlay();
    }

    static void staticDrawPlaybackOverlay() {
        if (_instance) _instance->drawPlaybackOverlay();
    }
};

#endif // EMOTION_SCHEDULER_H
