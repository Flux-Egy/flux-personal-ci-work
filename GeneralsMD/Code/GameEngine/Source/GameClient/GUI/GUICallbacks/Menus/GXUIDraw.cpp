// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 05/12/2026 v1.5 shared drawing helpers of the GO-style shell UI (modelled on GeneralsOnline genonline-client GenOnlineUIKit/ChatWrap, GPL)

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXUIDraw.h"
#include "GameClient/GXUIKit.h"

#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GameFont.h"
#include "GameNetwork/GeneralsOnline/NGMP_include.h"

#include <algorithm>
#include <cmath>
#include <cwctype>

DisplayString *GXUINewString(Int pointSize, Bool bold)
{
	DisplayString *string = TheDisplayStringManager->newDisplayString();
	GameFont *font = GXUIFont(pointSize, bold);
	if (font != nullptr)
	{
		string->setFont(font);
	}
	string->setWordWrap(0);
	return string;
}

void GXUIFreeString(DisplayString *&string)
{
	if (string != nullptr)
	{
		TheDisplayStringManager->freeDisplayString(string);
		string = nullptr;
	}
}

Int GXUITextWidth(DisplayString *string, const UnicodeString &text)
{
	Int width, height;
	string->setWordWrap(0);
	string->setText(text);
	string->getSize(&width, &height);
	return width;
}

Int GXUITextHeight(DisplayString *string)
{
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 the height of ONE line: after GXUIDrawWrapped the string holds a wrapped,
	// multi-line text, so it is measured from a fixed one-line sample (and left on a plain sample, every draw sets its own text).
	Int width, height;
	string->setWordWrap(0);
	string->setText(UnicodeString(L"Ag"));
	string->getSize(&width, &height);
	return height;
}

void GXUIDrawText(DisplayString *string, const UnicodeString &text, Int x, Int y, Int limitRight, Color color)
{
	Int width, height;
	string->setWordWrap(0);
	string->setText(text);
	string->getSize(&width, &height);
	IRegion2D clip;
	clip.lo.x = x;
	clip.lo.y = y - height;
	clip.hi.x = limitRight;
	clip.hi.y = y + 2 * height;
	string->setClipRegion(&clip);
	string->draw(x, y, color, GameMakeColor(0, 0, 0, 255));
}

Int GXUIDrawWrapped(DisplayString *string, const UnicodeString &text, Int x, Int y, Int width, Color color, Bool draw)
{
	string->setWordWrap((std::max)(8, width));
	string->setText(text);
	Int w, h;
	string->getSize(&w, &h);
	if (draw)
	{
		IRegion2D clip;
		clip.lo.x = x;
		clip.lo.y = y - 2;
		clip.hi.x = x + width + 2;
		clip.hi.y = y + h + 2;
		string->setClipRegion(&clip);
		string->draw(x, y, color, GameMakeColor(0, 0, 0, 255));
	}
	return h;
}

UnicodeString GXUIUpper(const UnicodeString &text)
{
	UnicodeString out;
	for (Int i = 0; i < text.getLength(); ++i)
	{
		out.concat((WideChar)towupper(text.getCharAt(i)));
	}
	return out;
}

void GXUIDrawDisc(Int left, Int top, Int width, Int height, Color color)
{
	// An ellipse of horizontal spans; width/height in pixels (square on the glass when they come from the same unit count).
	const Real ry = height / 2.0f;
	const Real rx = width / 2.0f;
	for (Int row = 0; row < height; ++row)
	{
		const Real dy = (row + 0.5f - ry) / (ry > 0.0f ? ry : 1.0f);
		const Real half = rx * sqrtf((std::max)(0.0f, 1.0f - dy * dy));
		const Int x0 = left + (Int)(rx - half + 0.5f);
		const Int x1 = left + (Int)(rx + half + 0.5f);
		if (x1 > x0)
		{
			TheDisplay->drawFillRect(x0, top + row, x1 - x0, 1, color);
		}
	}
}

void GXUIDrawArrow(Int left, Int top, Int width, Int height, Color color)
{
	height = (std::max)(2, height);
	for (Int row = 0; row < height; ++row)
	{
		const Int inset = (row * width) / (2 * height);
		TheDisplay->drawFillRect(left + inset, top + row, (std::max)(1, width - 2 * inset), 1, color);
	}
}

void GXUIDrawRightArrow(Int left, Int top, Int width, Int height, Color color)
{
	width = (std::max)(2, width);
	for (Int col = 0; col < width; ++col)
	{
		const Int inset = (col * height) / (2 * width);
		TheDisplay->drawFillRect(left + col, top + inset, 1, (std::max)(1, height - 2 * inset), color);
	}
}

void GXUIDrawChatBubble(Int left, Int top, Int width, Int height, Color color)
{
	const Int bodyHeight = height * 2 / 3;
	const Int bodyTop = top + height / 8;
	GXUIDrawFrame(color, left, bodyTop, width, bodyHeight);
	// the tail: a small filled triangle under the lower left
	const Int tail = (std::max)(3, height / 4);
	for (Int row = 0; row < tail; ++row)
	{
		TheDisplay->drawFillRect(left + width / 5, bodyTop + bodyHeight + row, (std::max)(1, (tail - row) * width / (std::max)(1, height)), 1, color);
	}
	// two text lines
	const Int lineLeft = left + width / 5;
	const Int lineWidth = width - 2 * (width / 5);
	const Int lineThickness = (std::max)(1, GXUIScaleY(1));
	TheDisplay->drawFillRect(lineLeft, bodyTop + bodyHeight / 3, lineWidth, lineThickness, color);
	TheDisplay->drawFillRect(lineLeft, bodyTop + 2 * bodyHeight / 3, lineWidth * 2 / 3, lineThickness, color);
}

void GXUIDrawAvatar(DisplayString *string, const UnicodeString &name, Int left, Int top, Int width, Int height)
{
	TheDisplay->drawFillRect(left, top, width, height, GameMakeColor(14, 18, 52, 255));
	GXUIDrawFrame(GXUIColorLine(), left, top, width, height);
	if (name.getLength() > 0 && string != nullptr)
	{
		UnicodeString initial;
		initial.concat((WideChar)towupper(name.getCharAt(0)));
		const Int w = GXUITextWidth(string, initial);
		const Int h = GXUITextHeight(string);
		GXUIDrawText(string, initial, left + (width - w) / 2, top + (height - h) / 2, left + width, GXUIColorMuted());
	}
}

void GXUIDrawCross(Int left, Int top, Int width, Int height, Color color)
{
	const Real thickness = (Real)(std::max)(1, GXUIScaleY(1));
	TheDisplay->drawLine(left, top, left + width, top + height, thickness, color);
	TheDisplay->drawLine(left + width, top, left, top + height, thickness, color);
}

Color GXUINameColor(const UnicodeString &name)
{
	static const Color palette[] = {
		GameMakeColor(255, 138, 101, 255), GameMakeColor(129, 199, 132, 255), GameMakeColor(100, 181, 246, 255),
		GameMakeColor(255, 213, 79, 255), GameMakeColor(186, 104, 200, 255), GameMakeColor(77, 208, 225, 255),
		GameMakeColor(240, 98, 146, 255), GameMakeColor(174, 213, 129, 255)
	};
	UnsignedInt hash = 5381;
	for (Int i = 0; i < name.getLength(); ++i)
	{
		hash = hash * 33 + (UnsignedInt)towlower(name.getCharAt(i));
	}
	return palette[hash % (sizeof(palette) / sizeof(palette[0]))];
}

UnicodeString GXUIFromUtf8(const std::string &utf8)
{
	return UnicodeString(from_utf8(utf8).c_str());
}
