/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (JP8888) */
/* The colours of JP8888 - all of them, in one place: the panel and the fader page read them from here. */
#pragma once
#include <juce_graphics/juce_graphics.h>

/* The palette (Tom's "Bubblegum pop"): pink #FF69B4, teal #069494, white #FFFFFF, cyan #00F0FF. The body in the teal,
 * the sections dark (a teal-black), titles and the brand in pink, the print white, the display cyan, the LEDs pink. */
namespace jp_theme {
using juce::Colour;
/* the body: the lacquer the sections sit in */
const Colour BODY(0xff069494);
/* the sections: dark boxes printed on the body (a little of the lacquer's grain still shows through) */
const Colour BOX(0xee0b1a1c), BOX_EDGE(0x4000f0ff);
/* the print: the sections' titles, the labels, the group names and their lines, the scales */
const Colour TITLE(0xffff69b4), PRINT(0xffffffff), SUB(0xffa8d8d8), GROUP(0xffff69b4), SCALE(0xffeaf6f6);
/* the brand on the body */
const Colour BRAND(0xffff69b4), BRAND2(0xffffffff);
/* the keys (rubber) and their LEDs */
const Colour KEY_TOP(0xff3e4447), KEY_BOTTOM(0xff15181a), LED(0xffff3d9e);
/* the display: a cyan VFD behind smoked glass */
const Colour VFD_BG(0xff020607), VFD_ON(0xff00f0ff), VFD_GLOW(0x4000f0ff), VFD_OFF(0x0c00f0ff);
/* the fader page's small windows */
const Colour WIN_TEXT(0xff00f0ff);
}
