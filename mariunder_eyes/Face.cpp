/***************************************************
 * Face.cpp
 ****************************************************/

#include "Face.h"

// Global display pointer
U8G2* u8g2 = nullptr;

Face::Face(U8G2* display)
    : LeftEye(*this), RightEye(*this), Blink(*this), Look(*this), Inertia(*this), Behavior(), Expression(*this),
      _hitOnHeadRestoreTimer(100), _squashRestoreTimer(100) {

    // Set global display reference
    u8g2 = display;

    Width = DISPLAY_WIDTH;
    Height = DISPLAY_HEIGHT;
    EyeSize = 32;

    CenterX = Width / 2;
    CenterY = Height / 2;

    LeftEye.IsMirrored = true;

    LeftEye.Transformation.Animation.Interval = LookTransitionTime;
    RightEye.Transformation.Animation.Interval = LookTransitionTime;
}

void Face::Squash(float scaleX, float scaleY, uint16_t holdMs) {
    Eye* eyes[2] = {&LeftEye, &RightEye};
    for (Eye* e : eyes) {
        Transformation t;
        t.MoveX = e->Transformation.Destin.MoveX;   // keep where the eyes are looking
        t.MoveY = e->Transformation.Destin.MoveY;
        t.ScaleX = scaleX;
        t.ScaleY = scaleY;
        e->Transformation.Animation.Interval = 70;  // snap into the squash
        e->Transformation.SetDestin(t);
        e->Transformation.Animation.Restart();
    }
    _squashRestoreTimer.setInterval(holdMs + 70);
    _squashRestoreTimer.restart();
}

void Face::SetSpecialEyes(SpecialEyesMode mode) {
    if (mode != SpecialEyes) SpecialEyesStart = millis();
    SpecialEyes = mode;
}

void Face::SetBrightness(uint8_t target) {
    _brightnessTarget = target;
}

void Face::OpenEyes(uint16_t openMs) {
    // Snap to a nearly-closed shape, then let the normal expression morph open
    EyeConfig closed;
    closed.Height = 3;
    closed.Width = 40;
    closed.Radius_Top = 1;
    closed.Radius_Bottom = 1;
    LeftEye.ApplyPreset(closed);
    RightEye.ApplyPreset(closed);
    Expression.SetTransitionTime(openMs);
    Expression.GoTo_Normal();
}

void Face::ApplyModifiers(EyeConfig& c) const {
    // Petting squint: blend towards happy "^ ^" arches, lifted slightly
    float s = _squint;
    if (s > 0.01f) {
        int16_t targetH = c.Height < 14 ? c.Height : 14;
        c.Height = RoundPx(c.Height + (targetH - c.Height) * s);
        c.OffsetY = RoundPx(c.OffsetY - 2.0f * s);
        c.Slope_Top *= (1.0f - s);
        c.Slope_Bottom *= (1.0f - s);
        c.Radius_Top = RoundPx(c.Radius_Top + (10 - c.Radius_Top) * s);
        c.Radius_Bottom = RoundPx(c.Radius_Bottom * (1.0f - s));
        int16_t inv = RoundPx(7.0f * s);
        if (inv > c.Inverse_Radius_Bottom) c.Inverse_Radius_Bottom = inv;
    }

    // Music pulse: eyes swell and hop up a little on the beat
    float b = Beat;
    if (b > 0.01f) {
        c.Width = RoundPx(c.Width + 4.0f * b);
        if (c.Height > 8) c.Height = RoundPx(c.Height + 6.0f * b);
        c.OffsetY = RoundPx(c.OffsetY - 2.0f * b);
    }
}

// Gaze offsets in pixels for the directional helpers
static const float LOOK_X = 10.0f;
static const float LOOK_Y = 8.0f;

static const float SEQ_LEFT_RIGHT[][2] = {{LOOK_X, 0}, {-LOOK_X, 0}, {0, 0}};
static const float SEQ_UP_DOWN[][2]    = {{0, LOOK_Y}, {0, -LOOK_Y}, {0, 0}};
static const float SEQ_CIRCLE[][2]     = {{LOOK_X, 0}, {0, LOOK_Y}, {-LOOK_X, 0}, {0, -LOOK_Y}, {0, 0}};

void Face::GlanceLeftRight()  { Look.PlaySequence(SEQ_LEFT_RIGHT, 3, 140); }
void Face::GlanceUpDown()     { Look.PlaySequence(SEQ_UP_DOWN, 3, 140); }
void Face::LookAroundCircle() { Look.PlaySequence(SEQ_CIRCLE, 5, 110); }

void Face::LookFront() {
    Look.LookAt(0.0, 0.0);
}

void Face::LookRight() {
    Look.LookAt(-LOOK_X, 0.0);
}

void Face::LookLeft() {
    Look.LookAt(LOOK_X, 0.0);
}

void Face::LookTop() {
    Look.LookAt(0.0, LOOK_Y);
}

void Face::LookBottom() {
    Look.LookAt(0.0, -LOOK_Y);
}

void Face::HitOnHead() {
    // Instant eyes move down effect (like hit on head)
    // Move eyes down instantly, then bounce back up
    
    // First: move down instantly (very short animation for instant effect)
    Transformation tDown;
    tDown.MoveX = 0.0f;
    tDown.MoveY = -10.0f;  // Move down 10 pixels (negative Y = down)
    tDown.ScaleX = 1.15f;  // squashed by the impact
    tDown.ScaleY = 0.8f;

    // Set very short animation duration for near-instant movement
    LeftEye.Transformation.Animation.Interval = 30;  // 30ms for instant down
    RightEye.Transformation.Animation.Interval = 30;

    LeftEye.Transformation.SetDestin(tDown);
    LeftEye.Transformation.Animation.Restart();

    RightEye.Transformation.SetDestin(tDown);
    RightEye.Transformation.Animation.Restart();

    // Start timer to restore eyes after down animation completes
    _hitOnHeadRestoreTimer.setInterval(100);  // 100ms total (30ms down + 70ms buffer)
    _hitOnHeadRestoreTimer.restart();
}

void Face::Update() {
    Look.Update(RandomLook);   // always runs queued gaze sequences
    if(RandomBlink) Blink.Update();
    Blink.UpdatePending();     // second half of a double blink
    Inertia.Update();  // Always update inertia (can be disabled via Inertia.Enabled)
    
    // Spring back after a squash/stretch
    if (_squashRestoreTimer.isExpired()) {
        _squashRestoreTimer.stop();
        Eye* eyes[2] = {&LeftEye, &RightEye};
        for (Eye* e : eyes) {
            Transformation t;
            t.MoveX = e->Transformation.Destin.MoveX;
            t.MoveY = e->Transformation.Destin.MoveY;
            e->Transformation.Animation.Interval = LookTransitionTime + 60;  // bouncy settle
            e->Transformation.SetDestin(t);
            e->Transformation.Animation.Restart();
        }
    }

    // Ease the petting squint towards its target (~100ms)
    _squint += (SquintTarget - _squint) * 0.25f;

    // Fade brightness a few steps per frame (only send to the display when it changes)
    if (_brightness != _brightnessTarget) {
        int diff = (int)_brightnessTarget - (int)_brightness;
        int step = diff / 6;
        if (step == 0) step = diff > 0 ? 1 : -1;
        _brightness = (uint8_t)(_brightness + step);
        u8g2->setContrast(_brightness);
    }

    // Restore eyes after hit-on-head effect
    if (_hitOnHeadRestoreTimer.isExpired() && _hitOnHeadRestoreTimer.isRunning()) {
        // Restore animation interval to default
        LeftEye.Transformation.Animation.Interval = LookTransitionTime;
        RightEye.Transformation.Animation.Interval = LookTransitionTime;
        
        // Restore eyes to center (LookAssistant will handle this naturally, but we can force it)
        Look.LookAt(0.0, 0.0);
        
        _hitOnHeadRestoreTimer.stop();
    }
    
    Draw();
}

void Face::Draw() {
    // Clear the display
    u8g2->clearBuffer();

    // Draw eyes only if not hidden
    if (!HideEyes) {
        // Draw left eye
        LeftEye.CenterX = CenterX - EyeSize / 2 - EyeInterDistance;
        LeftEye.CenterY = CenterY;
        LeftEye.Draw();
        if (Sparkle && SpecialEyes == EYES_NORMAL) EyeDrawer::DrawSparkle(LeftEye.CenterX, LeftEye.CenterY, &LeftEye.Drawn);

        // Draw right eye
        RightEye.CenterX = CenterX + EyeSize / 2 + EyeInterDistance;
        RightEye.CenterY = CenterY;
        RightEye.Draw();
        if (Sparkle && SpecialEyes == EYES_NORMAL) EyeDrawer::DrawSparkle(RightEye.CenterX, RightEye.CenterY, &RightEye.Drawn);
    }

    // Draw overlay if callback is set
    if (OverlayCallback != nullptr) {
        OverlayCallback();
    }

    // Transfer the redrawn buffer to the display
    u8g2->sendBuffer();
}

void Face::DoBlink() {
    Blink.Blink();
}

void Face::DoDoubleBlink() {
    Blink.DoubleBlink();
}
