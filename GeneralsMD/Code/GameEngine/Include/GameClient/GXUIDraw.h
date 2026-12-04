// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 shared drawing helpers of the GO-style shell UI (text strings, discs, arrows, wrapped text) (modelled on GeneralsOnline genonline-client GenOnlineUIKit/ChatWrap, GPL)

#pragma once

#include "Lib/BaseType.h"
#include "GameClient/Color.h"
#include "Common/UnicodeString.h"

class DisplayString;

struct GXRect
{
	Int left = 0, top = 0, right = 0, bottom = 0;
	Bool contains(Int x, Int y) const { return x >= left && x < right && y >= top && y < bottom; }
	Int width() const { return right - left; }
	Int height() const { return bottom - top; }
};

DisplayString *GXUINewString(Int pointSize, Bool bold);
void GXUIFreeString(DisplayString *&string);
Int GXUITextWidth(DisplayString *string, const UnicodeString &text);
Int GXUITextHeight(DisplayString *string);
/** Draws on one line at x,y (top-left), clipped to limitRight. */
void GXUIDrawText(DisplayString *string, const UnicodeString &text, Int x, Int y, Int limitRight, Color color);
/** Word-wrapped text in a column of the given width; returns the height used. Draws only when draw is TRUE. */
Int GXUIDrawWrapped(DisplayString *string, const UnicodeString &text, Int x, Int y, Int width, Color color, Bool draw);
UnicodeString GXUIUpper(const UnicodeString &text);

// GeneralsX @tweak Flux Build 05/12/2026 v1.5 shapes take a width AND a height (GXUIScaleX(n) / GXUIScaleY(n) of the same n is square on the glass)
void GXUIDrawDisc(Int left, Int top, Int width, Int height, Color color);
/** Down-pointing triangle. */
void GXUIDrawArrow(Int left, Int top, Int width, Int height, Color color);
/** Right-pointing triangle (collapsed section). */
void GXUIDrawRightArrow(Int left, Int top, Int width, Int height, Color color);
/** Speech bubble icon (rect + tail) inside the given box. */
void GXUIDrawChatBubble(Int left, Int top, Int width, Int height, Color color);
/** Plain avatar placeholder: initial letter on a dark square. */
void GXUIDrawAvatar(DisplayString *string, const UnicodeString &name, Int left, Int top, Int width, Int height);
/** A cross of two lines (close button). */
void GXUIDrawCross(Int left, Int top, Int width, Int height, Color color);
/** A readable colour derived from a name (stable per name). */
Color GXUINameColor(const UnicodeString &name);
/** Converts a UTF-8 service string. */
UnicodeString GXUIFromUtf8(const std::string &utf8);
