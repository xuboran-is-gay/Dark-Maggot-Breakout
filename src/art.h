#pragma once
// Shared creature/weapon art used by both the raid renderer and menu previews.
#include "ui.h"

void drawMaggotArt(UI& ui, Vec2 p, float angle, float scale, Col body, Col dark,
                   float phase, bool boss, bool dead);
void drawGunArt(UI& ui, Vec2 p, float angle, int weapon, float scale, Col col);
void drawKnifeArt(UI& ui, Vec2 p, float angle, float scale, Col col);
