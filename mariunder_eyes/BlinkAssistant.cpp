/***************************************************
 * BlinkAssistant.cpp
 ****************************************************/

#include "BlinkAssistant.h"
#include "Face.h"

BlinkAssistant::BlinkAssistant(Face& face) : Timer(3500), _face(face), _secondBlinkTimer(230) {
    Timer.start();
}

void BlinkAssistant::Update() {
    if (Timer.isExpired()) {
        if ((uint8_t)random(0, 100) < DoubleBlinkChance) {
            DoubleBlink();
        } else {
            Blink();
        }
    }
}

void BlinkAssistant::UpdatePending() {
    if (_secondBlinkTimer.isExpired()) {
        _secondBlinkTimer.stop();
        Blink();
    }
}

void BlinkAssistant::Blink() {
    _face.LeftEye.BlinkTransformation.Animation.Restart();
    _face.RightEye.BlinkTransformation.Animation.Restart();
    ScheduleNext();
}

void BlinkAssistant::DoubleBlink() {
    Blink();
    _secondBlinkTimer.restart();  // second blink right after the first one opens again
}

void BlinkAssistant::ScheduleNext() {
    uint32_t lo = MinBlinkInterval;
    uint32_t hi = MaxBlinkInterval > lo ? MaxBlinkInterval : lo + 1;
    Timer.setInterval(random(lo, hi));
    Timer.restart();
}
