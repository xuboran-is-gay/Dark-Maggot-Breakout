#include "art.h"
#include "data.h"
#include <algorithm>
#include <cmath>

namespace {
Col artShade(Col c, float f) {
    return Col((Uint8)std::clamp((int)std::lround(c.r * f), 0, 255),
               (Uint8)std::clamp((int)std::lround(c.g * f), 0, 255),
               (Uint8)std::clamp((int)std::lround(c.b * f), 0, 255), c.a);
}
}

void drawMaggotArt(UI& ui, Vec2 p, float angle, float scale, Col body, Col dark,
                   float phase, bool boss, bool dead) {
    Vec2 dir = fromAngle(angle, 1.f);
    Vec2 perp = fromAngle(angle + RPI * .5f, 1.f);
    float sc = scale * (boss ? 1.05f : 1.f);
    if (dead) {
        ui.ellipse(p + Vec2(0, 3), 21 * scale, 8 * scale, Col(66, 54, 39, 90), 14);
        for (int i = 0; i < 4; ++i) {
            float off = (-12.f + i * 8.f) * scale;
            Vec2 q = p + perp * off + dir * (3.f + i * 2.f) + Vec2(0, 4);
            ui.circle(q, (7.f - i * .8f) * scale, dark, 10);
        }
        ui.circle(p + dir * 16.f * scale + Vec2(0, 2), 6.f * scale, artShade(body, .7f), 10);
        return;
    }
    // Overlapping segments; slight sinusoidal wiggle sells the crawl.
    for (int i = 0; i < 5; ++i) {
        float t = i / 4.f;
        float off = (-15.f + i * 7.4f) * sc;
        float wig = std::sin(phase * 8.f + i * .9f) * 1.7f * sc;
        Vec2 q = p + dir * off + perp * wig;
        float r = (6.4f + std::sin(t * RPI) * 4.4f) * sc;
        ui.circle(q + Vec2(1, 2), r + 1.5f, Col(0, 0, 0, 70), 12);
        ui.circle(q, r, dark, 14);
        ui.circle(q - Vec2(0, 1.2f), r * .82f, body, 14);
        ui.ellipse(q - Vec2(0, r * .34f), r * .50f, r * .24f, withAlpha(artShade(body, 1.32f), 160), 9);
        if (i > 0 && i < 4) {
            ui.line(q - perp * r * .6f, q + perp * r * .6f, withAlpha(dark, 120), 1.2f);
        }
    }
    Vec2 head = p + dir * 18.f * sc;
    float hr = (boss ? 10.f : 8.2f) * sc;
    ui.circle(head, hr + 1.3f, Col(0, 0, 0, 90), 14);
    ui.circle(head, hr, artShade(body, 1.14f), 16);
    ui.ellipse(head - dir * 2.f, hr * .58f, hr * .40f, withAlpha(artShade(body, 1.45f), 170), 10);
    // Mandibles.
    Vec2 left = head + dir * hr * .62f + perp * hr * .65f;
    Vec2 right = head + dir * hr * .62f - perp * hr * .65f;
    ui.line(head + perp * hr * .4f, left + dir * 4.f, dark, boss ? 2.4f : 1.8f);
    ui.line(head - perp * hr * .4f, right + dir * 4.f, dark, boss ? 2.4f : 1.8f);
    // Eyes.
    ui.circle(head + dir * 2.f + perp * 2.6f, boss ? 2.1f : 1.5f, boss ? C_GOLD : C_DANGER, 7);
    ui.circle(head + dir * 2.f - perp * 2.6f, boss ? 2.1f : 1.5f, boss ? C_GOLD : C_DANGER, 7);
    if (boss) {
        ui.ring(head, hr + 3.f, withAlpha(C_GOLD, 150), 1.3f, 16);
        for (int i = 0; i < 5; ++i) {
            float a = -1.1f + i * .55f;
            Vec2 sp = head + fromAngle(a, hr + 1.f);
            ui.triangle(sp + fromAngle(a, 4.f), 3.f, a + RPI * .5f, C_GOLD.withA(190));
        }
    }
}

void drawGunArt(UI& ui, Vec2 p, float angle, int weapon, float scale, Col col) {
    Vec2 d = fromAngle(angle, 1.f);
    Vec2 pp = fromAngle(angle + RPI * .5f, 1.f);
    float len = 12.f, thick = 4.f;
    switch (weapon) {
        case WPN_SMG: len = 18.f; thick = 4.6f; break;
        case WPN_MACHINE: len = 20.f; thick = 5.0f; break;
        case WPN_SHOTGUN: len = 23.f; thick = 5.4f; break;
        case WPN_CARBINE: len = 24.f; thick = 4.4f; break;
        case WPN_RIFLE: len = 29.f; thick = 4.4f; break;
        case WPN_DMR: len = 30.f; thick = 4.2f; break;
        case WPN_SAW: len = 32.f; thick = 6.0f; break;
        case WPN_BOLT: len = 34.f; thick = 4.0f; break;
        default: break;
    }
    len *= scale;
    thick *= scale;
    Col light = artShade(col, 1.6f);
    ui.line(p, p + d * len, col, thick + 1.5f);
    ui.line(p + pp * 1.2f, p + d * len + pp * 1.2f, light, 1.2f);
    // Grip and stock.
    ui.line(p - pp * 2.5f, p - d * 4.f - pp * 4.2f, artShade(col, .8f), 2.8f * scale);
    if (weapon != WPN_PISTOL) {
        ui.line(p + d * (len * .24f), p + d * (len * .24f) + pp * 5.f, artShade(col, .75f), 3.2f * scale);
        ui.line(p - d * 3.f, p - d * 7.f, artShade(col, .82f), thick * 1.1f);
    }
    if (weapon == WPN_RIFLE || weapon == WPN_DMR || weapon == WPN_BOLT) {
        ui.line(p + d * 8.f, p + d * (weapon == WPN_BOLT ? 19.f : 15.f), artShade(col, 1.35f), 2.f * scale);
        ui.circle(p + d * (weapon == WPN_BOLT ? 17.f : 10.f), 2.2f * scale, Col(34, 46, 30, 230), 8);
    }
    if (weapon == WPN_SHOTGUN || weapon == WPN_SAW) {
        ui.line(p + d * 5.f - pp * 2.5f, p + d * (len - 2.f) - pp * 2.5f, artShade(col, .9f), 1.8f);
    }
    if (weapon == WPN_MACHINE || weapon == WPN_SAW) {
        ui.circle(p + d * 6.f - pp * 4.f, 3.2f * scale, artShade(col, .7f), 10);
    }
    if (weapon == WPN_CARBINE) {
        ui.line(p + d * 9.f, p + d * 16.f + pp * 2.f, artShade(col, 1.2f), 1.6f * scale);
    }
}

void drawKnifeArt(UI& ui, Vec2 p, float angle, float scale, Col col) {
    Vec2 d = fromAngle(angle, 1.f);
    Vec2 pp = fromAngle(angle + RPI * .5f, 1.f);
    // Dark grip, pale chitin blade, bright edge.
    ui.line(p, p + d * 9.f * scale, Col(54, 48, 38), 5.f * scale);
    ui.line(p + pp * 2.f, p + pp * 4.f - d * 2.f, Col(78, 68, 50), 2.4f * scale);
    ui.line(p + d * 8.f * scale, p + d * 29.f * scale, artShade(col, .72f), 3.2f * scale);
    ui.line(p + d * 9.f * scale + pp * .7f, p + d * 29.f * scale + pp * .7f, col, 1.2f * scale);
    ui.line(p + d * 27.f * scale, p + d * 27.f * scale + pp * 4.f, Col(225, 235, 210, 210), 1.2f * scale);
}
