#pragma once
#include "common.h"
#include <objidl.h>
#include <algorithm>
using std::min; using std::max;
#include <gdiplus.h>
#include <gl/GL.h>
enum Style { White, Gold, PixGreen, PixCyan, PixGold, PixBlue, Hand };
void gfxInit();
Gdiplus::FontFamily* fontBold(); Gdiplus::FontFamily* fontText(); Gdiplus::FontFamily* fontHand();
// Fits `text` (lines split by \n) into the rectangle, centred.
void drawFitted(Gdiplus::Graphics& g, Gdiplus::RectF r, const std::wstring& text, Style st);
