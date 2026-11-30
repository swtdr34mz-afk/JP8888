/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The colours of JP8888 - all of them, in one place: the panel and the fader page read them from here. */
#pragma once
#include <juce_graphics/juce_graphics.h>

/* The palette (after the JE-8086's, as Tom asked): a steel-blue body, near-black sections, orange titles and brand,
 * light grey print, a green VFD, red LEDs, dark rubber keys. */
namespace jp_theme {
using juce::Colour;
/* the body: the lacquer the sections sit in */
const Colour BODY(0xff33465e);
/* the sections: dark boxes printed on the body (a little of the lacquer's grain still shows through) */
const Colour BOX(0xfa09090c), BOX_EDGE(0x26ffffff);
/* the print: the sections' titles, the labels, the group names and their lines, the scales */
const Colour TITLE(0xfff06d1a), PRINT(0xffe8eaec), SUB(0xffa3adb9), GROUP(0xffe8eaec), SCALE(0xffd8dce0);
/* the brand on the body */
const Colour BRAND(0xfff06d1a), BRAND2(0xffe8eaec);
/* the keys (rubber) and their LEDs */
const Colour KEY_TOP(0xff3a3c40), KEY_BOTTOM(0xff131416), LED(0xffff2a14);
/* the display: a green VFD behind smoked glass */
const Colour VFD_BG(0xff050806), VFD_ON(0xff6cf04c), VFD_GLOW(0x406cf04c), VFD_OFF(0x0c6cf04c);
/* the fader page's small windows (the values in orange, as the JE's menus) */
const Colour WIN_TEXT(0xfff06d1a);
}
