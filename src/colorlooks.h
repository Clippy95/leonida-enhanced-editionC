/* The looks of the Color Filter row: the row's value is the index in CF_PRESETS, 0 = Off. A saved number has to keep its look, so new ones
 * go at the end, and the row's text and highest number (port/tabrows.py) follow (tests/test_colorfilter.c compares).
 * hash = joaat of the name of one of the game's timecycle modifiers. Our own looks (CF_VARS, colorfilter.h) are lists {var, value, value B}. What
 * a list does not name stays the game's, day and night included. Neutral: tint 1 1 1 (seen on the
 * console; the 0.451 0.478 0.443 in the game's own table of fields is a third too dark), saturation 0.7, shift 0, bloom 2.88, the
 * photo mode's saturation and contrast 1 (they count while CF_PHOTO_GRADE is 1). */
#ifndef LEONIDA_COLORLOOKS_H
#define LEONIDA_COLORLOOKS_H
#include "colorfilter.h"

#define CF_NV(a) (uint8_t)(sizeof a / sizeof a[0])
static const struct cf_prm CF_V_MEXICO[] = { {CF_TINT_R, 1.0f, 0}, {CF_TINT_G, 0.6f, 0}, {CF_TINT_B, 0.2f, 0}, {CF_SATURATION, 0.8f, 0} };
static const struct cf_prm CF_V_BLEACH[] = { {CF_PHOTO_GRADE, 1.0f, 1.0f}, {CF_PHOTO_SATURATION, 0.4f, 0}, {CF_PHOTO_CONTRAST, 1.4f, 0} };
static const struct cf_prm CF_V_COLD[] = { {CF_TINT_R, 0.5f, 0}, {CF_TINT_G, 0.75f, 0}, {CF_TINT_B, 1.0f, 0}, {CF_SATURATION, 0.8f, 0} };
static const struct cf_prm CF_V_MATRIX[] = { {CF_TINT_R, 0.6f, 0}, {CF_TINT_G, 1.0f, 0}, {CF_TINT_B, 0.6f, 0}, {CF_PHOTO_GRADE, 1.0f, 1.0f}, {CF_PHOTO_CONTRAST, 1.2f, 0} };
/* 3.3.0: start values, brightness right on the console, the rest not yet set by eye */
#define CF_PHOTO(color, contrast) {CF_PHOTO_GRADE, 1.0f, 1.0f}, {CF_PHOTO_SATURATION, color, 0}, {CF_PHOTO_CONTRAST, contrast, 0}
#define CF_TINT(r, g, b)  {CF_TINT_R, r, 0}, {CF_TINT_G, g, 0}, {CF_TINT_B, b, 0}
#define CF_SHIFT(r, g, b) {CF_SHIFT_R, r, 0}, {CF_SHIFT_G, g, 0}, {CF_SHIFT_B, b, 0}
static const struct cf_prm CF_V_VIVID[] = { CF_PHOTO(1.30f, 1.08f) };
static const struct cf_prm CF_V_BLACK[] = { CF_PHOTO(1.05f, 1.22f), CF_SHIFT(-0.012f, -0.012f, -0.012f) };
static const struct cf_prm CF_V_TEAL[] = { CF_TINT(1.12f, 0.96f, 0.80f), CF_PHOTO(1.10f, 1.10f), CF_SHIFT(-0.015f, 0.0f, 0.02f) };
static const struct cf_prm CF_V_FADED[] = { CF_TINT(1.00f, 0.92f, 0.94f), CF_PHOTO(0.90f, 0.86f), CF_SHIFT(0.02f, 0.02f, 0.02f) };
static const struct cf_prm CF_V_SEPIA[] = { CF_TINT(1.24f, 0.96f, 0.64f), {CF_SATURATION, 0.0f, 0}, CF_PHOTO(1.0f, 1.05f) };
static const struct cf_prm CF_V_CLEAR[] = { CF_TINT(0.88f, 0.96f, 0.94f), CF_PHOTO(1.10f, 1.05f) };
/* the warm orange picture of GTA San Andreas on the PS2: orange over everything, brownish raised shadows, soft contrast, glow in the lights */
static const struct cf_prm CF_V_ANDREAS[] = { CF_TINT(1.28f, 0.98f, 0.56f), CF_PHOTO(0.88f, 0.88f), CF_SHIFT(0.030f, 0.016f, 0.002f), {CF_BLOOM, 3.8f, 0} };
static const struct cf_preset CF_PRESETS[] = {
  { "Off", CF_GAME, 0, 0, NULL, 0 },
  { "Vice Neon", CF_GAME, 0x31ff0742u, 10, NULL, 0 },
  { "Miami Pink", CF_GAME, 0x1ed22753u, 8, NULL, 0 },
  { "Mexico Filter", CF_VARS, 0, 10, CF_V_MEXICO, CF_NV(CF_V_MEXICO) },
  { "Golden Hour", CF_GAME, 0xbe2a1262u, 10, NULL, 0 },
  { "Synthwave", CF_GAME, 0x4c573bf2u, 10, NULL, 0 },
  { "Noir", CF_GAME, 0x4d59e4ecu, 10, NULL, 0 },
  { "Old Film", CF_GAME, 0x01057e68u, 10, NULL, 0 },
  { "Night Vision", CF_GAME, 0xcbb5568au, 10, NULL, 0 },
  { "Bleach", CF_VARS, 0, 10, CF_V_BLEACH, CF_NV(CF_V_BLEACH) },
  { "Cold Blue", CF_VARS, 0, 10, CF_V_COLD, CF_NV(CF_V_COLD) },
  { "Matrix", CF_VARS, 0, 10, CF_V_MATRIX, CF_NV(CF_V_MATRIX) },
  { "Vivid", CF_VARS, 0, 10, CF_V_VIVID, CF_NV(CF_V_VIVID) },
  { "Deep Black", CF_VARS, 0, 10, CF_V_BLACK, CF_NV(CF_V_BLACK) },
  { "Teal and Orange", CF_VARS, 0, 10, CF_V_TEAL, CF_NV(CF_V_TEAL) },
  { "Faded 80s", CF_VARS, 0, 10, CF_V_FADED, CF_NV(CF_V_FADED) },
  { "Sepia", CF_VARS, 0, 10, CF_V_SEPIA, CF_NV(CF_V_SEPIA) },
  { "Clear Day", CF_VARS, 0, 10, CF_V_CLEAR, CF_NV(CF_V_CLEAR) },
  { "San Andreas PS2", CF_VARS, 0, 10, CF_V_ANDREAS, CF_NV(CF_V_ANDREAS) },
};
#define CF_N (int)(sizeof CF_PRESETS / sizeof CF_PRESETS[0])
#endif
