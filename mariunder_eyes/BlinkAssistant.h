/***************************************************
 * BlinkAssistant.h - Automatic blinking management
 * Based on esp32-eyes by LuisLlamas and Alastair Aitchison
 ****************************************************/

#ifndef BLINK_ASSISTANT_H
#define BLINK_ASSISTANT_H

#include "AsyncTimer.h"

// Forward declaration
class Face;

// Manages automatic blinking behavior
class BlinkAssistant {
public:
    BlinkAssistant(Face& face);

    AsyncTimer Timer;

    // Random interval between automatic blinks (ms)
    uint32_t MinBlinkInterval = 2000;
    uint32_t MaxBlinkInterval = 5000;
    // Chance (0-100) that an automatic blink is a quick double blink
    uint8_t DoubleBlinkChance = 20;

    void Update();       // Runs the automatic timer (only when Face::RandomBlink is on)
    void UpdatePending(); // Fires a queued second blink (always runs)
    void Blink();
    void DoubleBlink();

protected:
    Face& _face;
    AsyncTimer _secondBlinkTimer;

    void ScheduleNext();
};

#endif // BLINK_ASSISTANT_H
