/***************************************************
 * Face.h - Main face controller managing both eyes
 * Based on esp32-eyes by Luis Llamas and Alastair Aitchison
 ****************************************************/

#ifndef FACE_H
#define FACE_H

#include <U8g2lib.h>
#include "Eye.h"
#include "FaceExpression.h"
#include "FaceBehavior.h"
#include "BlinkAssistant.h"
#include "LookAssistant.h"
#include "InertiaAssistant.h"
#include "AsyncTimer.h"
#include "Common.h"

// Forward declare global display instance
extern U8G2* u8g2;

// Main face controller
class Face {
public:
    Face(U8G2* display);

    uint16_t Width;
    uint16_t Height;
    uint16_t CenterX;
    uint16_t CenterY;
    uint16_t EyeSize;
    uint16_t EyeInterDistance = 8;

    Eye LeftEye;
    Eye RightEye;
    BlinkAssistant Blink;
    LookAssistant Look;
    InertiaAssistant Inertia;
    FaceBehavior Behavior;
    FaceExpression Expression;

    AsyncTimer _hitOnHeadRestoreTimer;

    // Overlay callback - set this to draw custom overlays on top of eyes
    void (*OverlayCallback)() = nullptr;

    // Flag to hide eyes (useful for rotate modes)
    bool HideEyes = false;

    void Update();
    void DoBlink();
    void DoDoubleBlink();

    // Draw a little highlight in each eye (kawaii sparkle). Hidden automatically on
    // narrow/closed eyes and during blinks.
    bool Sparkle = true;

    // Default duration of a gaze movement (ms)
    uint16_t LookTransitionTime = 180;

    bool RandomBehavior = true;
    bool RandomLook = true;
    bool RandomBlink = true;

    void LookLeft();
    void LookRight();
    void LookFront();
    void LookTop();
    void LookBottom();
    void HitOnHead();  // Instant eyes move down effect (like hit on head)

    // Non-blocking gaze gestures (rendered by Update(), never block the loop)
    void GlanceLeftRight();
    void GlanceUpDown();
    void LookAroundCircle();

    // Squash & stretch: briefly scale both eyes (e.g. 1.12 x 0.85 = squashed "boop",
    // 0.9 x 1.15 = surprised stretch), then spring back. Keeps the current gaze.
    void Squash(float scaleX, float scaleY, uint16_t holdMs);

    // Special eye drawings that replace the normal shape
    enum SpecialEyesMode { EYES_NORMAL = 0, EYES_DIZZY };
    SpecialEyesMode SpecialEyes = EYES_NORMAL;
    uint32_t SpecialEyesStart = 0;  // millis() when the special mode began (animation phase)
    void SetSpecialEyes(SpecialEyesMode mode);

    // Happy "being petted" squint (^ ^), 0..1. The face eases towards this target.
    float SquintTarget = 0.0f;
    // Music pulse, 0..1, applied directly (the caller smooths it)
    float Beat = 0.0f;

    // Display brightness (SSD1306 contrast). Changes fade smoothly.
    uint8_t NormalBrightness = 128;
    uint8_t SleepyBrightness = 8;
    void SetBrightness(uint8_t target);

    // Start with the eyes nearly closed and open them over openMs (boot / wake-up)
    void OpenEyes(uint16_t openMs);

    // Applies squint and beat to an eye's final shape (called by Eye::Draw)
    void ApplyModifiers(EyeConfig& config) const;

protected:
    void Draw();

    AsyncTimer _squashRestoreTimer;
    float _squint = 0.0f;
    uint8_t _brightness = 128;
    uint8_t _brightnessTarget = 128;
};

#endif // FACE_H
