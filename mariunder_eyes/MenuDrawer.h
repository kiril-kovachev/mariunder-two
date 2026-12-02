/***************************************************
 * MenuDrawer.h - Screens for the MP3 picker and volume control
 *
 * Both menus are driven by tilting the device left/right (see EmotionScheduler).
 * Layout on the 128x64 display:
 *   y  0..10  header: icon, title, status on the right
 *   y 12..50  content: track carousel / volume bars
 *   y 52..63  tilt meter: how far the device is tilted vs. the step point
 ****************************************************/

#ifndef MENU_DRAWER_H
#define MENU_DRAWER_H

#include <U8g2lib.h>
#include "Common.h"

extern U8G2* u8g2;

class MenuDrawer {
public:
    // ---------- Icons ----------

    // 8x10 music note with its top-left at (x, y)
    static void NoteIcon(int x, int y) {
        u8g2->drawDisc(x + 2, y + 7, 2);
        u8g2->drawVLine(x + 4, y, 8);
        u8g2->drawLine(x + 4, y, x + 7, y + 2);
        u8g2->drawLine(x + 4, y + 1, x + 7, y + 3);
    }

    // 11x10 speaker with its top-left at (x, y). waves: 0 = muted (x), 1..2 = sound waves
    static void SpeakerIcon(int x, int y, int waves) {
        u8g2->drawBox(x, y + 3, 3, 4);
        u8g2->drawTriangle(x + 2, y + 5, x + 6, y, x + 6, y + 10);
        if (waves == 0) {
            u8g2->drawLine(x + 8, y + 3, x + 11, y + 6);
            u8g2->drawLine(x + 11, y + 3, x + 8, y + 6);
        } else {
            u8g2->drawCircle(x + 6, y + 5, 3, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_LOWER_RIGHT);
            if (waves > 1) u8g2->drawCircle(x + 6, y + 5, 6, U8G2_DRAW_UPPER_RIGHT | U8G2_DRAW_LOWER_RIGHT);
        }
    }

    // ---------- Header ----------

    static void Header(const char* title, const char* right, int titleX = 14) {
        u8g2->setFont(u8g2_font_helvB08_tr);
        u8g2->drawStr(titleX, 9, title);
        if (right != nullptr) {
            int w = u8g2->getStrWidth(right);
            u8g2->drawStr(127 - w, 9, right);
        }
    }

    // ---------- Tilt meter ----------

    // tiltDeg: current tilt relative to the menu's level position (+ = right)
    // stepDeg: tilt needed for one step
    // plusMinus: end glyphs are -/+ (volume) instead of arrows (tracks)
    // flashSide: -1/+1 to highlight an end briefly after a step, 0 = none
    static void TiltMeter(float tiltDeg, float stepDeg, bool plusMinus, int flashSide) {
        const int CX = 64, Y = 58, HALF = 44, STEP_PX = 30;
        float px = tiltDeg * (STEP_PX / stepDeg);
        if (px > HALF) px = HALF;
        if (px < -HALF) px = -HALF;
        int nx = CX + (int)(px >= 0 ? px + 0.5f : px - 0.5f);

        // Track with a centre tick and the two step points
        u8g2->drawHLine(CX - HALF, Y, 2 * HALF + 1);
        u8g2->drawVLine(CX, Y - 2, 5);
        for (int s = -1; s <= 1; s += 2) {
            int tx = CX + s * STEP_PX;
            u8g2->drawVLine(tx, Y - 4, 9);
            u8g2->drawVLine(tx + s, Y - 4, 9);
        }

        // Fill from the centre to the knob, knob, and a ring once past the step point
        int l = nx < CX ? nx : CX, r = nx < CX ? CX : nx;
        u8g2->drawBox(l, Y - 1, r - l + 1, 3);
        u8g2->drawDisc(nx, Y, 3);
        bool pastRight = tiltDeg >= stepDeg, pastLeft = tiltDeg <= -stepDeg;
        if (pastRight || pastLeft) u8g2->drawCircle(nx, Y, 5);

        EndGlyph(1, Y, -1, plusMinus, pastLeft || flashSide < 0);
        EndGlyph(116, Y, 1, plusMinus, pastRight || flashSide > 0);
    }

    // ---------- MP3 track picker ----------

    // sel: selected track (0 = nothing chosen yet), count: tracks in folder 02
    // slideDir/slideT: the number slides in from the side it was tilted to (t 0..1)
    // countdown: -1 = idle, 0..1 = "plays when full" progress
    static void TrackPicker(int sel, int count, int slideDir, float slideT, float countdown) {
        const int FX = 40, FY = 13, FW = 48, FH = 34;

        // Neighbours: what tilting left/right will pick
        if (count > 1) {
            int prev = sel == 0 ? count : (sel == 1 ? count : sel - 1);
            int next = sel == 0 ? 1 : (sel == count ? 1 : sel + 1);
            char buf[6];
            u8g2->setFont(u8g2_font_helvB10_tr);
            snprintf(buf, sizeof(buf), "%d", prev);
            u8g2->drawStr(18 - u8g2->getStrWidth(buf) / 2, 35, buf);
            snprintf(buf, sizeof(buf), "%d", next);
            u8g2->drawStr(110 - u8g2->getStrWidth(buf) / 2, 35, buf);
            // Small chevrons pointing outwards
            Chevron(31, 30, -1);
            Chevron(96, 30, 1);
        }

        // Selected track in a rounded card, sliding in after each step
        u8g2->drawRFrame(FX, FY, FW, FH, 7);
        float e = 1.0f - slideT;
        int off = (int)(slideDir * 22.0f * e * e * e);
        u8g2->setClipWindow(FX + 1, FY + 1, FX + FW - 1, FY + FH - 1);
        if (sel == 0) {
            // Nothing picked yet: a big music note
            int x = 58 + off, y = 18;
            u8g2->drawDisc(x + 4, y + 19, 5);
            u8g2->drawBox(x + 8, y, 2, 20);
            u8g2->drawLine(x + 9, y, x + 15, y + 5);
            u8g2->drawLine(x + 9, y + 1, x + 15, y + 6);
            u8g2->drawLine(x + 9, y + 2, x + 15, y + 7);
        } else {
            char buf[6];
            snprintf(buf, sizeof(buf), "%d", sel);
            u8g2->setFont(u8g2_font_logisoso24_tn);
            u8g2->drawStr(64 - u8g2->getStrWidth(buf) / 2 + off, 42, buf);
        }
        u8g2->setMaxClipWindow();

        // Countdown inside the card: a play symbol, and the bottom edge fills up -
        // the track starts when it is full
        if (countdown >= 0.0f) {
            u8g2->drawTriangle(FX + 5, FY + 11, FX + 5, FY + 19, FX + 9, FY + 15);
            int w = (int)((FW - 8) * (countdown > 1.0f ? 1.0f : countdown));
            if (w > 0) u8g2->drawBox(FX + 4, FY + FH - 3, w, 2);
        }
    }

    // ---------- Volume ----------

    // level 0..maxLevel. flashBar: index of a bar to blink (-1 = none), flashOn: blink phase
    static void Volume(int level, int maxLevel, int flashBar, bool flashOn) {
        // Big number on the left
        char buf[6];
        snprintf(buf, sizeof(buf), "%d", level);
        u8g2->setFont(u8g2_font_logisoso24_tn);
        u8g2->drawStr(16 - u8g2->getStrWidth(buf) / 2, 44, buf);

        // Rising bars, one per volume step
        const int X0 = 36, BW = 4, GAP = 2, BOTTOM = 46, HMIN = 3, HMAX = 30;
        for (int i = 0; i < maxLevel; i++) {
            int x = X0 + i * (BW + GAP);
            int h = HMIN + (HMAX - HMIN) * i / (maxLevel - 1);
            bool filled = i < level;
            if (i == flashBar && flashOn) filled = !filled;
            if (filled) {
                u8g2->drawBox(x, BOTTOM - h + 1, BW, h);
            } else {
                u8g2->drawHLine(x, BOTTOM, BW);                // floor
                u8g2->drawPixel(x + BW / 2, BOTTOM - h + 1);   // where the top would be
            }
        }
    }

private:
    static void EndGlyph(int bx, int y, int dir, bool plusMinus, bool active) {
        // 11x11 box centred vertically on the meter
        int by = y - 5;
        if (active) {
            u8g2->drawRBox(bx, by, 11, 11, 2);
            u8g2->setDrawColor(0);
        }
        if (plusMinus) {
            u8g2->drawBox(bx + 2, y - 1, 7, 2);
            if (dir > 0) u8g2->drawBox(bx + 4, y - 4, 2, 8);
        } else if (dir < 0) {
            u8g2->drawTriangle(bx + 2, y, bx + 8, y - 4, bx + 8, y + 4);
        } else {
            u8g2->drawTriangle(bx + 8, y, bx + 2, y - 4, bx + 2, y + 4);
        }
        u8g2->setDrawColor(1);
    }

    static void Chevron(int x, int y, int dir) {
        // 3px wide, 7px tall arrowhead pointing left (dir -1) or right (dir 1)
        for (int i = 0; i < 4; i++) {
            int cx = dir < 0 ? x + i : x + 3 - i;
            u8g2->drawPixel(cx, y - i);
            u8g2->drawPixel(cx, y + i);
        }
    }
};

#endif // MENU_DRAWER_H
