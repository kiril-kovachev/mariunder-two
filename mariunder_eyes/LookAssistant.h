/***************************************************
 * LookAssistant.h - Gaze direction management
 * Based on esp32-eyes by Luis Llamas and Alastair Aitchison
 ****************************************************/

#ifndef LOOK_ASSISTANT_H
#define LOOK_ASSISTANT_H

#include "AsyncTimer.h"
#include "EyeTransformation.h"

// Forward declaration
class Face;

// Manages gaze direction changes
class LookAssistant {
public:
    LookAssistant(Face& face);

    AsyncTimer Timer;

    // Random interval between automatic gaze changes (ms)
    uint32_t MinLookInterval = 1000;
    uint32_t MaxLookInterval = 4000;

    // Maximum random gaze offset in pixels
    float MaxLookX = 9.0f;
    float MaxLookY = 6.0f;

    // Runs queued look sequences always, random gaze only when randomLook is true
    void Update(bool randomLook);
    void LookAt(float x, float y);

    // Non-blocking gaze sequence: points is an array of {x, y} pairs that must stay
    // valid while the sequence runs (use static const arrays). Each step lasts stepMs.
    void PlaySequence(const float (*points)[2], uint8_t count, uint16_t stepMs);
    bool IsPlayingSequence() const { return _seqPoints != nullptr; }

protected:
    Face& _face;

    const float (*_seqPoints)[2] = nullptr;
    uint8_t _seqCount = 0;
    uint8_t _seqIndex = 0;
    uint16_t _seqStepMs = 0;
    uint32_t _seqStepStart = 0;

    void ScheduleNext();
};

#endif // LOOK_ASSISTANT_H
