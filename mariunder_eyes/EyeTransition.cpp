/***************************************************
 * EyeTransition.cpp
 ****************************************************/

#include "EyeTransition.h"

EyeTransition::EyeTransition() : Output(nullptr), Animation(500) {}

void EyeTransition::Begin(const EyeConfig& destin) {
    Start = *Output;
    Destin = destin;
    Animation.Restart();
}

void EyeTransition::Snap(const EyeConfig& config) {
    Start = config;
    Destin = config;
    *Output = config;
}

void EyeTransition::Update() {
    float t = Animation.GetValue();
    // Ease in-out sine: soft start and finish, but (unlike cubic) visibly moving within
    // the first couple of frames, and the change is spread evenly - 2-3px per frame
    // rather than big jumps in the middle
    t = 0.5f - 0.5f * cosf((float)PI * t);
    Apply(t);
}

static inline int16_t lerpPx(int16_t a, int16_t b, float t) {
    return RoundPx(a + (b - a) * t);
}

void EyeTransition::Apply(float t) {
    Output->OffsetX = lerpPx(Start.OffsetX, Destin.OffsetX, t);
    Output->OffsetY = lerpPx(Start.OffsetY, Destin.OffsetY, t);
    Output->Height = lerpPx(Start.Height, Destin.Height, t);
    Output->Width = lerpPx(Start.Width, Destin.Width, t);
    Output->Slope_Top = Start.Slope_Top + (Destin.Slope_Top - Start.Slope_Top) * t;
    Output->Slope_Bottom = Start.Slope_Bottom + (Destin.Slope_Bottom - Start.Slope_Bottom) * t;
    Output->Radius_Top = lerpPx(Start.Radius_Top, Destin.Radius_Top, t);
    Output->Radius_Bottom = lerpPx(Start.Radius_Bottom, Destin.Radius_Bottom, t);
    Output->Inverse_Radius_Top = lerpPx(Start.Inverse_Radius_Top, Destin.Inverse_Radius_Top, t);
    Output->Inverse_Radius_Bottom = lerpPx(Start.Inverse_Radius_Bottom, Destin.Inverse_Radius_Bottom, t);
    Output->Inverse_Offset_Top = lerpPx(Start.Inverse_Offset_Top, Destin.Inverse_Offset_Top, t);
    Output->Inverse_Offset_Bottom = lerpPx(Start.Inverse_Offset_Bottom, Destin.Inverse_Offset_Bottom, t);
}
