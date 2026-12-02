/***************************************************
 * Face.cpp
 ****************************************************/

#include "Face.h"

// Global display pointer
U8G2* u8g2 = nullptr;

Face::Face(U8G2* display)
    : LeftEye(*this), RightEye(*this), Blink(*this), Look(*this), Inertia(*this), Behavior(), Expression(*this),
      _hitOnHeadRestoreTimer(100) {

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
    tDown.ScaleX = 1.0f;
    tDown.ScaleY = 1.0f;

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
        if (Sparkle) EyeDrawer::DrawSparkle(LeftEye.CenterX, LeftEye.CenterY, LeftEye.FinalConfig);

        // Draw right eye
        RightEye.CenterX = CenterX + EyeSize / 2 + EyeInterDistance;
        RightEye.CenterY = CenterY;
        RightEye.Draw();
        if (Sparkle) EyeDrawer::DrawSparkle(RightEye.CenterX, RightEye.CenterY, RightEye.FinalConfig);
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
