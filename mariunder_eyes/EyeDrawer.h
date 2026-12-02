/***************************************************
 * EyeDrawer.h - Eye rendering functions for U8G2 displays
 * Based on esp32-eyes by Luis Llamas and Alastair Aitchison
 ****************************************************/

#ifndef EYE_DRAWER_H
#define EYE_DRAWER_H

#include <U8g2lib.h>
#include "EyeConfig.h"
#include "Common.h"

// Global display reference (set by Face class)
extern U8G2* u8g2;

enum CornerType {T_R, T_L, B_L, B_R};

// Renders eyes to U8G2 display
class EyeDrawer {
public:
    static void Draw(int16_t centerX, int16_t centerY, EyeConfig *config) {
        // Amount by which corners will be shifted up/down based on requested "slope"
        int32_t delta_y_top = config->Height * config->Slope_Top / 2.0;
        int32_t delta_y_bottom = config->Height * config->Slope_Bottom / 2.0;
        
        // Full extent of the eye, after accounting for slope added at top and bottom
        auto totalHeight = config->Height + delta_y_top - delta_y_bottom;
        
        // If the requested top/bottom radius would exceed the height of the eye, adjust them downwards 
        if (config->Radius_Bottom > 0 && config->Radius_Top > 0 && totalHeight - 1 < config->Radius_Bottom + config->Radius_Top) {
            int32_t corrected_radius_top = (float)config->Radius_Top * (totalHeight - 1) / (config->Radius_Bottom + config->Radius_Top);
            int32_t corrected_radius_bottom = (float)config->Radius_Bottom * (totalHeight - 1) / (config->Radius_Bottom + config->Radius_Top);
            config->Radius_Top = corrected_radius_top;
            config->Radius_Bottom = corrected_radius_bottom;
        }

        // Calculate _inside_ corners of eye (TL, TR, BL, and BR) before any slope or rounded corners are applied
        int32_t TLc_y = centerY + config->OffsetY - config->Height/2 + config->Radius_Top - delta_y_top;
        int32_t TLc_x = centerX + config->OffsetX - config->Width/2 + config->Radius_Top;
        int32_t TRc_y = centerY + config->OffsetY - config->Height/2 + config->Radius_Top + delta_y_top;
        int32_t TRc_x = centerX + config->OffsetX + config->Width/2 - config->Radius_Top;
        int32_t BLc_y = centerY + config->OffsetY + config->Height/2 - config->Radius_Bottom - delta_y_bottom;
        int32_t BLc_x = centerX + config->OffsetX - config->Width/2 + config->Radius_Bottom;
        int32_t BRc_y = centerY + config->OffsetY + config->Height/2 - config->Radius_Bottom + delta_y_bottom;
        int32_t BRc_x = centerX + config->OffsetX + config->Width/2 - config->Radius_Bottom;
        
        // Calculate interior extents
        int32_t min_c_x = min(TLc_x, BLc_x);
        int32_t max_c_x = max(TRc_x, BRc_x);
        int32_t min_c_y = min(TLc_y, TRc_y);
        int32_t max_c_y = max(BLc_y, BRc_y);

        // Fill eye centre
        FillRectangle(min_c_x, min_c_y, max_c_x, max_c_y, 1);

        // Fill eye outwards to meet edges of rounded corners 
        FillRectangle(TRc_x, TRc_y, BRc_x + config->Radius_Bottom, BRc_y, 1); // Right
        FillRectangle(TLc_x - config->Radius_Top, TLc_y, BLc_x, BLc_y, 1); // Left
        FillRectangle(TLc_x, TLc_y - config->Radius_Top, TRc_x, TRc_y, 1); // Top
        FillRectangle(BLc_x, BLc_y, BRc_x, BRc_y + config->Radius_Bottom, 1); // Bottom
        
        // Draw slanted edges at top of eyes 
        // +ve Slope_Top means eyes slope downwards towards middle of face
        if(config->Slope_Top > 0) {
            FillRectangularTriangle(TLc_x, TLc_y-config->Radius_Top, TRc_x, TRc_y-config->Radius_Top, 0);
            FillRectangularTriangle(TRc_x, TRc_y-config->Radius_Top, TLc_x, TLc_y-config->Radius_Top, 1);
        } 
        else if(config->Slope_Top < 0) {
            FillRectangularTriangle(TRc_x, TRc_y-config->Radius_Top, TLc_x, TLc_y-config->Radius_Top, 0);
            FillRectangularTriangle(TLc_x, TLc_y-config->Radius_Top, TRc_x, TRc_y-config->Radius_Top, 1);
        }

        // Draw slanted edges at bottom of eyes
        if(config->Slope_Bottom > 0) {
            FillRectangularTriangle(BRc_x+config->Radius_Bottom, BRc_y+config->Radius_Bottom, BLc_x-config->Radius_Bottom, BLc_y+config->Radius_Bottom, 0);
            FillRectangularTriangle(BLc_x-config->Radius_Bottom, BLc_y+config->Radius_Bottom, BRc_x+config->Radius_Bottom, BRc_y+config->Radius_Bottom, 1);
        }
        else if (config->Slope_Bottom < 0) {
            FillRectangularTriangle(BLc_x-config->Radius_Bottom, BLc_y+config->Radius_Bottom, BRc_x+config->Radius_Bottom, BRc_y+config->Radius_Bottom, 0);
            FillRectangularTriangle(BRc_x+config->Radius_Bottom, BRc_y+config->Radius_Bottom, BLc_x-config->Radius_Bottom, BLc_y+config->Radius_Bottom, 1);
        }

        // The centre box spans the widest corners, which is wider than the slanted top
        // when the bottom radius is smaller than the top one (e.g. angry: 3 vs 1). On the
        // low side of the slant it then sticks up past the slope as a thin sliver. Clear
        // above the low top corner; its rounded corner is drawn just below.
        if (TRc_y > min_c_y) FillRectangle(TRc_x, min_c_y, max_c_x + 1, TRc_y, 0);
        if (TLc_y > min_c_y) FillRectangle(min_c_x, min_c_y, TLc_x, TLc_y, 0);

        // Draw corners (which extend "outwards" towards corner of screen from supplied coordinate values)
        if(config->Radius_Top > 0) {
            FillEllipseCorner(T_L, TLc_x, TLc_y, config->Radius_Top, config->Radius_Top, 1);
            FillEllipseCorner(T_R, TRc_x, TRc_y, config->Radius_Top, config->Radius_Top, 1);
        }
        if(config->Radius_Bottom > 0) {
            FillEllipseCorner(B_L, BLc_x, BLc_y, config->Radius_Bottom, config->Radius_Bottom, 1);
            FillEllipseCorner(B_R, BRc_x, BRc_y, config->Radius_Bottom, config->Radius_Bottom, 1);
        }

        // Inverse radius: carve an elliptical bite out of the bottom/top edge. With a
        // bottom bite the eye becomes an arch ("^ ^"), the classic cute happy eye.
        int32_t eyeCx = centerX + config->OffsetX;
        if (config->Inverse_Radius_Bottom > 0) {
            int32_t ry = config->Inverse_Radius_Bottom;
            int32_t rx = config->Width / 2 - max((int32_t)3, ry);
            int32_t cy = centerY + config->OffsetY + config->Height / 2 + config->Inverse_Offset_Bottom;
            CutEllipse(eyeCx, cy, rx, ry);
        }
        if (config->Inverse_Radius_Top > 0) {
            int32_t ry = config->Inverse_Radius_Top;
            int32_t rx = config->Width / 2 - max((int32_t)3, ry);
            int32_t cy = centerY + config->OffsetY - config->Height / 2 - config->Inverse_Offset_Top;
            CutEllipse(eyeCx, cy, rx, ry);
        }
    }

    // Small black highlight in the upper-right of the eye (same side for both eyes, like a
    // single light source). Skipped when the eye is too small, e.g. squinting or mid-blink.
    static void DrawSparkle(int16_t centerX, int16_t centerY, const EyeConfig *config) {
        if (config->Height < 22 || config->Width < 22) return;
        // Steeply slanted lids (angry/sad) would cut through the highlight - skip it
        if (config->Slope_Top > 0.25f || config->Slope_Top < -0.25f) return;
        int32_t r = config->Width / 10;
        if (r < 2) r = 2;
        if (r > 4) r = 4;
        int32_t x = centerX + config->OffsetX + config->Width / 4;
        int32_t y = centerY + config->OffsetY - config->Height / 4;
        if (x - r < 0 || y - r < 0 || x + r >= DISPLAY_WIDTH || y + r >= DISPLAY_HEIGHT) return;
        u8g2->setDrawColor(0);
        u8g2->drawDisc(x, y, r);
        int32_t sx = x - r - 2, sy = y + r + 2;   // tiny secondary glint
        if (sx >= 1 && sy < DISPLAY_HEIGHT - 1) u8g2->drawDisc(sx, sy, 1);
        u8g2->setDrawColor(1);
    }

    // Dizzy "@ @" eyes: a spinning 2.5-turn spiral. The two eyes spin in mirror image.
    static void DrawDizzy(int16_t centerX, int16_t centerY, const EyeConfig *config,
                          uint32_t elapsedMs, bool mirrored) {
        const float R = 15.0f;                    // outer radius (px)
        const float TURNS_RAD = 5.0f * (float)PI; // 2.5 turns
        float spin = (float)(elapsedMs % 700) / 700.0f * 2.0f * (float)PI;  // 1 rev / 0.7s
        float dir = mirrored ? -1.0f : 1.0f;
        int32_t cx = centerX + config->OffsetX;
        int32_t cy = centerY + config->OffsetY;

        int32_t px = cx, py = cy;
        float theta = 0.0f;
        while (theta <= TURNS_RAD) {
            float r = R * theta / TURNS_RAD;
            float a = dir * (theta + spin);
            int32_t x = cx + RoundPx(r * cosf(a));
            int32_t y = cy + RoundPx(r * sinf(a));
            // u8g2 takes unsigned 8-bit coordinates: skip anything off-screen
            if (x >= 0 && x < DISPLAY_WIDTH - 1 && y >= 0 && y < DISPLAY_HEIGHT &&
                px >= 0 && px < DISPLAY_WIDTH - 1 && py >= 0 && py < DISPLAY_HEIGHT) {
                u8g2->drawLine(px, py, x, y);
                u8g2->drawLine(px + 1, py, x + 1, y);  // 2px thick
            }
            px = x; py = y;
            // Smaller steps further out so the curve stays smooth
            float step = 2.0f / (r > 1.0f ? r : 1.0f);
            if (step > 0.5f) step = 0.5f;
            if (step < 0.12f) step = 0.12f;
            theta += step;
        }
    }

    static void CutEllipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry) {
        if (rx < 1 || ry < 1) return;
        // u8g2 uses unsigned 8-bit coordinates - skip anything off-screen
        if (cx < 0 || cx >= DISPLAY_WIDTH || cy < 0 || cy >= DISPLAY_HEIGHT + ry) return;
        u8g2->setDrawColor(0);
        u8g2->drawFilledEllipse(cx, cy, rx, ry);
        u8g2->setDrawColor(1);
    }

    // Draw rounded corners
    static void FillEllipseCorner(CornerType corner, int16_t x0, int16_t y0, int32_t rx, int32_t ry, uint16_t color) {
        if (rx < 2) return;
        if (ry < 2) return;
        int32_t x, y;
        int32_t rx2 = rx * rx;
        int32_t ry2 = ry * ry;
        int32_t fx2 = 4 * rx2;
        int32_t fy2 = 4 * ry2;
        int32_t s;

        if (corner == T_R) {
            for(x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
                u8g2->drawHLine(x0, y0 - y, x);
                if(s >= 0) {
                    s += fx2 * (1 - y);
                    y--;
                }
                s += ry2 * ((4 * x) + 6);
            }         
            for(x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
                u8g2->drawHLine(x0, y0 - y, x);
                if (s >= 0) {
                    s += fy2 * (1 - x);
                    x--;
                }
                s += rx2 * ((4 * y) + 6);
            }
        }

        else if (corner == B_R) {
            for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
                u8g2->drawHLine(x0, y0 + y -1, x);
                if (s >= 0) {
                    s += fx2 * (1 - y);
                    y--;
                }
                s += ry2 * ((4 * x) + 6);
            }
            for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
                u8g2->drawHLine(x0, y0 + y -1, x);
                if (s >= 0) {
                    s += fy2 * (1 - x);
                    x--;
                }
                s += rx2 * ((4 * y) + 6);
            }
        }

        else if (corner == T_L) {
            for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
                u8g2->drawHLine(x0-x, y0 - y, x);
                if (s >= 0) {
                    s += fx2 * (1 - y);
                    y--;
                }
                s += ry2 * ((4 * x) + 6);
            }
            for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
                u8g2->drawHLine(x0-x, y0 - y, x);
                if (s >= 0) {
                    s += fy2 * (1 - x);
                    x--;
                }
                s += rx2 * ((4 * y) + 6);
            }
        }

        else if (corner == B_L) {
            for (x = 0, y = ry, s = 2 * ry2 + rx2 * (1 - 2 * ry); ry2 * x <= rx2 * y; x++) {
                u8g2->drawHLine(x0-x, y0 + y - 1, x);
                if (s >= 0) {
                    s += fx2 * (1 - y);
                    y--;
                }
                s += ry2 * ((4 * x) + 6);
            }
            for (x = rx, y = 0, s = 2 * rx2 + ry2 * (1 - 2 * rx); rx2 * y <= ry2 * x; y++) {
                u8g2->drawHLine(x0-x, y0 + y , x);
                if (s >= 0) {
                    s += fy2 * (1 - x);
                    x--;
                }
                s += rx2 * ((4 * y) + 6);
            }
        }
    }

    // Fill a solid rectangle between specified coordinates
    static void FillRectangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t color) {
        // Always draw from TL->BR
        int32_t l = min(x0, x1);
        int32_t r = max(x0, x1);
        int32_t t = min(y0, y1);
        int32_t b = max(y0, y1);
        int32_t w = r-l;
        int32_t h = b-t; 
        u8g2->setDrawColor(color);
        u8g2->drawBox(l, t, w, h);
        u8g2->setDrawColor(1);
    }

    static void FillRectangularTriangle(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t color) {
        u8g2->setDrawColor(color);
        u8g2->drawTriangle(x0, y0, x1, y1, x1, y0);
        u8g2->setDrawColor(1);
    }
};

#endif // EYE_DRAWER_H
