#ifndef AUDIO_MANAGER_H
#define AUDIO_MANAGER_H

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include "FaceEmotions.hpp"
#include "Common.h"

// Manages MP3-TF-16P audio playback
class AudioManager {
public:
    AudioManager() :
        _serial(nullptr),
        _isInitialized(false),
        _isPlaying(false),
        _playbackStartTime(0),
        _maxPlaybackDuration(10000),
        _currentVolume(24),  // Default volume (even: the volume menu steps by 2, 15 levels)
        _trackCount(10)
    {}

    bool begin(HardwareSerial* serial) {
        _serial = serial;

        // Initialize serial for DFPlayer
        _serial->begin(9600, SERIAL_8N1, MP3_RX_PIN, MP3_TX_PIN);
        
        delay(500);       // MP3-TF16F boot time

        // Per-command acknowledgements (ACKs) are turned off. With ACKs on, the library
        // blocks before every command until the previous one is acknowledged - and its
        // wait loop only ends on its 500ms timeout, freezing the eyes and delaying sounds
        // (stop+play took ~0.5s, a volume step ~1s). "Track finished" and error
        // notifications are still sent without ACKs.
        // With ACKs off begin() always returns true, so check for the module ourselves:
        // after its reset it reports which storage is online.
        _dfPlayer.begin(*_serial, /*isACK=*/false, /*doReset=*/true);
        uint8_t status = _dfPlayer.readType();
        if (status != DFPlayerCardOnline && status != DFPlayerUSBOnline &&
            status != DFPlayerCardUSBOnline) {
            Serial.println("Failed to initialize DFPlayer!");
            Serial.println("Check connections and that a microSD card is inserted:");
            Serial.println("- RX (module) -> GPIO7 (ESP32)");
            Serial.println("- TX (module) -> GPIO6 (ESP32)");
            return false;
        }

        Serial.println("DFPlayer initialized");

        // Configure DFPlayer
        _dfPlayer.setTimeOut(500);        // Timeout 500ms
        _dfPlayer.volume(_currentVolume); // Volume 0-30 (start at moderate level)
        _dfPlayer.EQ(DFPLAYER_EQ_NORMAL); // Normal EQ

        delay(200);  // Allow settings to take effect

        // How many tracks are in folder 02 (the MP3 picker). Not every module clone answers
        // this query, so fall back to 10.
        int n = _dfPlayer.readFileCountsInFolder(2);
        if (n > 0 && n < 256) {
            _trackCount = n;
        } else {
            _trackCount = 10;
            Serial.println("Could not read track count of folder 02 - assuming 10");
        }
        Serial.print("Folder 02 tracks: ");
        Serial.println(_trackCount);

        _isInitialized = true;
        return true;
    }

    void update() {
        if (!_isInitialized) return;

        // Always read the module's messages, even when idle, so leftovers (the DFPlayer often
        // sends "finished" twice) don't sit in the buffer and get mistaken for the end of
        // the next sound
        if (_dfPlayer.available()) {
            uint8_t type = _dfPlayer.readType();
            // While playing, "finished"/error ends playback. Ignore ones arriving right after
            // a new play command (e.g. the "finished" of the track we just interrupted).
            if (_isPlaying && (type == DFPlayerPlayFinished || type == DFPlayerError) &&
                millis() - _playbackStartTime > 150) {
                _isPlaying = false;
                return;
            }
        }

        if (_isPlaying) {
            // Fallback timeout in case the notification is missed. Short sounds use 10s;
            // user tracks (folder 02) pass a much longer limit so they aren't cut off.
            if (millis() - _playbackStartTime > _maxPlaybackDuration) {
                _isPlaying = false;
            }
        }
    }

    void playEmotion(FaceEmotions emotion) {
        if (!_isInitialized) return;

        // Map emotion to file number in folder 01
        // Files are 001.mp3 to 018.mp3 in folder 01
        int fileNumber = (int)emotion + 1;  // +1 because files start at 001

        Serial.print("Playing emotion: ");
        Serial.print(getEmotionName(emotion));
        Serial.print(" (Folder 01, File ");
        Serial.print(fileNumber);
        Serial.println(")");

        _dfPlayer.playFolder(1, fileNumber);
        markPlaying(10000);
    }

    // Start playing from folder 02 (plays 001.mp3)
    void playTapFolderStart() {
        if (!_isInitialized) return;

        Serial.println("Playing tap folder: 02/001");
        _dfPlayer.playFolder(2, 1);
        markPlaying(LONG_TRACK_TIMEOUT);
    }

    // Play next file in current folder (DFPlayer handles cycling automatically)
    void playTapNext() {
        if (!_isInitialized) return;

        Serial.println("Playing next (tap folder)");
        _dfPlayer.next();
        markPlaying(LONG_TRACK_TIMEOUT);
    }

    // Play specific file from folder
    // maxDurationMs: fallback "finished" timeout if the DFPlayer notification is missed
    void playFolderFile(uint8_t folder, uint8_t fileNumber, uint32_t maxDurationMs = 10000) {
        if (!_isInitialized) return;

        Serial.print("Playing folder ");
        Serial.print(folder);
        Serial.print(", file ");
        Serial.println(fileNumber);

        _dfPlayer.playFolder(folder, fileNumber);
        markPlaying(maxDurationMs);
    }

    void playSleepSound() {
        if (!_isInitialized) return;

        Serial.println("Playing sleep transition sound");

        // Sleep sound is in folder 03, file 001
        _dfPlayer.playFolder(3, 1);
        markPlaying(10000);
    }

    void stopPlayback() {
        if (!_isInitialized) return;

        Serial.println("Stopping audio playback");
        _dfPlayer.stop();
        _isPlaying = false;
        delay(20);  // DFPlayer needs a short gap before the next command
    }

    // Put the module into its low-power standby before the ESP32 deep sleeps.
    // It is woken by the reset in begin() after the ESP32 restarts.
    void sleep() {
        if (!_isInitialized) return;
        Serial.println("Putting MP3 module to sleep");
        _dfPlayer.stop();
        delay(30);
        _dfPlayer.sleep();
        delay(30);
        _isPlaying = false;
    }

    bool isPlaying() {
        return _isPlaying;
    }

    void setVolume(uint8_t volume) {
        if (!_isInitialized) return;

        // Volume range: 0-30
        volume = constrain(volume, 0, 30);
        _dfPlayer.volume(volume);
        _currentVolume = volume;

        Serial.print("Volume set to: ");
        Serial.println(volume);
        delay(20);
    }

    void increaseVolume() {
        if (!_isInitialized) return;

        uint8_t newVolume = _currentVolume + 2;  // Increment by 2
        if (newVolume > 30) newVolume = 30;
        setVolume(newVolume);
    }

    void decreaseVolume() {
        if (!_isInitialized) return;

        int newVolume = _currentVolume - 2;  // Decrement by 2
        if (newVolume < 0) newVolume = 0;
        setVolume((uint8_t)newVolume);
    }

    uint8_t getCurrentVolume() {
        return _currentVolume;
    }

    // Number of tracks in folder 02 (read from the module at startup, 10 if unknown)
    int getTrackCount() const {
        return _trackCount;
    }

    static const uint32_t LONG_TRACK_TIMEOUT = 15UL * 60UL * 1000UL;  // 15 min for user tracks

private:
    void markPlaying(uint32_t maxDurationMs) {
        _isPlaying = true;
        _playbackStartTime = millis();
        _maxPlaybackDuration = maxDurationMs;
        delay(20);  // Small gap so the DFPlayer can process the command
    }

    HardwareSerial* _serial;
    DFRobotDFPlayerMini _dfPlayer;
    bool _isInitialized;
    bool _isPlaying;
    uint32_t _playbackStartTime;
    uint32_t _maxPlaybackDuration;
    uint8_t _currentVolume;
    int _trackCount;
};

#endif // AUDIO_MANAGER_H
