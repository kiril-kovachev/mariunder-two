/***************************************************
 * EyeTransformation.cpp
 ****************************************************/

#include "EyeTransformation.h"

EyeTransformation::EyeTransformation() : Animation(200) {}

void EyeTransformation::Update() {
    float t = Animation.GetValue();
    if (Overshoot > 0.0f) {
        // Ease-out-back: dart quickly, overshoot a little, spring back (~10% at 1.7)
        float u = t - 1.0f;
        t = 1.0f + (Overshoot + 1.0f) * u * u * u + Overshoot * u * u;
    } else {
        // Ease-out cubic: dart quickly and settle softly
        float inv = 1.0f - t;
        t = 1.0f - inv * inv * inv;
    }
    Current.MoveX = (Destin.MoveX - Origin.MoveX) * t + Origin.MoveX;
    Current.MoveY = (Destin.MoveY - Origin.MoveY) * t + Origin.MoveY;
    Current.ScaleX = (Destin.ScaleX - Origin.ScaleX) * t + Origin.ScaleX;
    Current.ScaleY = (Destin.ScaleY - Origin.ScaleY) * t + Origin.ScaleY;

    Apply();
}

void EyeTransformation::Apply() {
    Output.OffsetX = RoundPx(Input->OffsetX + Current.MoveX);
    Output.OffsetY = RoundPx(Input->OffsetY - Current.MoveY);
    Output.Width = RoundPx(Input->Width * Current.ScaleX);
    Output.Height = RoundPx(Input->Height * Current.ScaleY);

    Output.Slope_Top = Input->Slope_Top;
    Output.Slope_Bottom = Input->Slope_Bottom;
    Output.Radius_Top = Input->Radius_Top;
    Output.Radius_Bottom = Input->Radius_Bottom;
    Output.Inverse_Radius_Top = Input->Inverse_Radius_Top;
    Output.Inverse_Radius_Bottom = Input->Inverse_Radius_Bottom;
    Output.Inverse_Offset_Top = Input->Inverse_Offset_Top;
    Output.Inverse_Offset_Bottom = Input->Inverse_Offset_Bottom;
}

void EyeTransformation::SetDestin(Transformation transformation) {
    Origin.MoveX = Current.MoveX;
    Origin.MoveY = Current.MoveY;
    Origin.ScaleX = Current.ScaleX;
    Origin.ScaleY = Current.ScaleY;

    Destin.MoveX = transformation.MoveX;
    Destin.MoveY = transformation.MoveY;
    Destin.ScaleX = transformation.ScaleX;
    Destin.ScaleY = transformation.ScaleY;
}
