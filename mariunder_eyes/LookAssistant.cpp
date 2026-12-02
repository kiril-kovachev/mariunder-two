/***************************************************
 * LookAssistant.cpp
 ****************************************************/

#include "LookAssistant.h"
#include "Face.h"

LookAssistant::LookAssistant(Face& face) : Timer(4000), _face(face) {
    Timer.start();
}

void LookAssistant::Update(bool randomLook) {
    // A running sequence takes priority over random gazing
    if (_seqPoints != nullptr) {
        if (millis() - _seqStepStart >= _seqStepMs) {
            _seqIndex++;
            if (_seqIndex >= _seqCount) {
                _seqPoints = nullptr;
                ScheduleNext();
            } else {
                LookAt(_seqPoints[_seqIndex][0], _seqPoints[_seqIndex][1]);
                _seqStepStart = millis();
            }
        }
        return;
    }

    if (!randomLook || !Timer.isExpired()) return;

    float x, y;
    int r = random(0, 100);
    if (r < 30) {
        // Glance back to the centre - keeps the face feeling attentive
        x = 0.0f;
        y = 0.0f;
    } else {
        x = random(-(int)(MaxLookX * 10), (int)(MaxLookX * 10) + 1) / 10.0f;
        y = random(-(int)(MaxLookY * 10), (int)(MaxLookY * 10) + 1) / 10.0f;
    }
    LookAt(x, y);

    // People often blink when they shift their gaze - makes the saccade read as natural
    if (_face.RandomBlink && random(0, 100) < 25) {
        _face.Blink.Blink();
    }

    ScheduleNext();
}

void LookAssistant::LookAt(float x, float y) {
    Transformation t;
    t.MoveX = x;
    t.MoveY = y;
    t.ScaleX = 1.0f;
    t.ScaleY = 1.0f;

    // Always use the normal gaze speed (a squash or bonk may have shortened it)
    _face.LeftEye.Transformation.Animation.Interval = _face.LookTransitionTime;
    _face.RightEye.Transformation.Animation.Interval = _face.LookTransitionTime;

    _face.LeftEye.Transformation.SetDestin(t);
    _face.LeftEye.Transformation.Animation.Restart();

    _face.RightEye.Transformation.SetDestin(t);
    _face.RightEye.Transformation.Animation.Restart();
}

void LookAssistant::PlaySequence(const float (*points)[2], uint8_t count, uint16_t stepMs) {
    if (points == nullptr || count == 0) return;
    _seqPoints = points;
    _seqCount = count;
    _seqIndex = 0;
    _seqStepMs = stepMs;
    _seqStepStart = millis();
    LookAt(points[0][0], points[0][1]);
}

void LookAssistant::ScheduleNext() {
    uint32_t lo = MinLookInterval;
    uint32_t hi = MaxLookInterval > lo ? MaxLookInterval : lo + 1;
    Timer.setInterval(random(lo, hi));
    Timer.restart();
}
