// Real lettering for signs, posters and the HUD, drawn with the fonts that ship with macOS.
#pragma once
#include "core.h"

enum Face : int { F_SANS, F_BLACK, F_IMPACT, F_SCRIPT, F_GEO, F_GEOC, F_COPPER, F_TYPEW, F_DIN, F_DINC, F_SLAB, F_NARROW, F_HAIR, F_ROUND, F_SERIF, F_BODONI, F_MARKER, F_COUNT };

// Coverage of one line of text. `left` and `base` place the picture against the pen position on the baseline.
struct Lettering { int w = 0, h = 0; float left = 0, base = 0, adv = 0; std::vector<uint8_t> a; };

// `cap` is the height of a capital in pixels. False when this system has no such fonts; callers fall back to drawn strokes.
bool letter(const char* s, Face f, float cap, float stretch, float shear, float track, Lettering& out);

// Signed distance in pixels to the outline of a coverage picture, negative inside.
std::vector<float> outlineDistance(const std::vector<uint8_t>& a, int w, int h);
