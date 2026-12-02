/***************************************************
 * EyeBlink.cpp
 ****************************************************/

#include "EyeBlink.h"

EyeBlink::EyeBlink() : Animation(40, 100, 40) {}

void EyeBlink::Update() {
    auto t = Animation.GetValue();
    if(Animation.GetElapsed() > Animation.Interval) t = 0.0;
    Apply(t * t);
}

void EyeBlink::Apply(float t) {
    Output.OffsetX = Input->OffsetX;
    Output.OffsetY = Input->OffsetY;

    Output.Width = RoundPx((BlinkWidth - Input->Width) * t + Input->Width);
    Output.Height = RoundPx((BlinkHeight - Input->Height) * t + Input->Height);

    Output.Slope_Top = Input->Slope_Top * (1.0 - t);
    Output.Slope_Bottom = Input->Slope_Bottom * (1.0 - t);
    Output.Radius_Top = RoundPx(Input->Radius_Top * (1.0f - t));
    Output.Radius_Bottom = RoundPx(Input->Radius_Bottom * (1.0f - t));
    Output.Inverse_Radius_Top = RoundPx(Input->Inverse_Radius_Top * (1.0f - t));
    Output.Inverse_Radius_Bottom = RoundPx(Input->Inverse_Radius_Bottom * (1.0f - t));
    Output.Inverse_Offset_Top = RoundPx(Input->Inverse_Offset_Top * (1.0f - t));
    Output.Inverse_Offset_Bottom = RoundPx(Input->Inverse_Offset_Bottom * (1.0f - t));
}
