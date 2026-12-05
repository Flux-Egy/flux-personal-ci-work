// Copyright (C) 2026 Flux Build Team.
// This file is part of Flux Build, a derivative work of MYSOREZ/GeneralsZH-Android-Port.
// Licensed under GPLv3 with additional EA terms.

// GeneralsX @feature Flux Build 04/12/2026 v1.5 UI kit helpers for the GO-style user section: kit button, frame, click, scaling (from GeneralsOnline genonline-client v2026.11, GPL)

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/GXUIKit.h"

#include "Common/AudioEventRTS.h"
#include "Common/GameAudio.h"
#include "GameClient/Display.h"
#include "GameClient/GameFont.h"
#include "GameClient/GXUiScale.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/GlobalLanguage.h"
#include "GameClient/Image.h"

#include <algorithm>

namespace
{
	const Image *kitImage(const char *name)
	{
		return TheMappedImageCollection != nullptr ? TheMappedImageCollection->findImageByName(name) : nullptr;
	}

	// Left and right ends keep their aspect, the middle stretches.
	Bool drawThreePiece(const Image *left, const Image *middle, const Image *right, Int x, Int y, Int width, Int height)
	{
		if (left == nullptr || middle == nullptr || right == nullptr || TheDisplay == nullptr)
		{
			return FALSE;
		}
		Int leftWidth = (left->getImageHeight() > 0) ? height * left->getImageWidth() / left->getImageHeight() : height / 2;
		Int rightWidth = (right->getImageHeight() > 0) ? height * right->getImageWidth() / right->getImageHeight() : height / 2;
		const Int maxEnd = width / 2;
		leftWidth = (std::min)(leftWidth, maxEnd);
		rightWidth = (std::min)(rightWidth, maxEnd);
		TheDisplay->drawImage(left, x, y, x + leftWidth, y + height);
		TheDisplay->drawImage(middle, x + leftWidth, y, x + width - rightWidth, y + height);
		TheDisplay->drawImage(right, x + width - rightWidth, y, x + width, y + height);
		return TRUE;
	}
}

// GeneralsX @feature Flux Build 05/12/2026 v1.5 Units follow the layout the overlay sits on (centre-uniform shell mode of
// GXUiScale), so the badge and its panel line up with the screen's windows; stretched over the display without one.
static const char *s_gxUiLayout = nullptr;

// GeneralsX @tweak Flux Build 05/12/2026 v1.5 the resolved transform is cached per layout name pointer and window generation
// (forLayout builds a string and searches a map). The map nodes are stable, only an unloaded layout is not cached.
static const GXUiScale::Transform *s_gxUiCached = nullptr;
static Int s_gxUiCachedGen = -1;

void GXUISetLayout(const char *layoutFile)
{
	if (layoutFile != s_gxUiLayout)
		s_gxUiCached = nullptr;
	s_gxUiLayout = layoutFile;
}

static const GXUiScale::Transform &gxUiTransform()
{
	if (TheDisplay != nullptr)
	{
		if (s_gxUiLayout != nullptr)
		{
			const Int gen = GXUiScale::generation();
			if (s_gxUiCached != nullptr && s_gxUiCachedGen == gen)
				return *s_gxUiCached;
			const GXUiScale::Transform &t = GXUiScale::forLayout(s_gxUiLayout);
			if (t.unitX > 0.0f)
			{
				s_gxUiCached = &t;
				s_gxUiCachedGen = gen;
				return t;
			}
		}
		return GXUiScale::shellDefault();
	}
	return GXUiScale::forLayout("");
}

Int GXUIScaleX(Int units)
{
	if (TheDisplay == nullptr)
		return units;
	return (Int)(gxUiTransform().unitSizeX((Real)units) + 0.5f);
}

Int GXUIScaleY(Int units)
{
	if (TheDisplay == nullptr)
		return units;
	return (Int)(gxUiTransform().unitSizeY((Real)units) + 0.5f);
}

Int GXUIPosX(Int units)
{
	if (TheDisplay == nullptr)
		return units;
	return (Int)(gxUiTransform().unitPosX((Real)units) + 0.5f);
}

Int GXUIPosY(Int units)
{
	if (TheDisplay == nullptr)
		return units;
	return (Int)(gxUiTransform().unitPosY((Real)units) + 0.5f);
}

GameFont *GXUIFont(Int pointSize, Bool bold)
{
	if (TheWindowManager == nullptr)
	{
		return nullptr;
	}
	// GeneralsX @bugfix Flux Build 05/12/2026 v1.5 12224 text grows with the same scale as the boxes it sits in (the layout's
	// unit). adjustFontSize() grew it by the screen's width (x2.1 at 2338x1080 against boxes at x1.67): the welcome
	// dashboard's numbers ran into their labels.
	// GeneralsX @feature Flux Build 05/12/2026 v1.5 12225 the GeneralsOnline PC client's text size for code-drawn panels:
	// its header templates take the layout font scale (winScaleLayoutFontSize), which the shell transform's fontK is.
	const GXUiScale::Transform &t = gxUiTransform();
	const Real k = TheDisplay != nullptr && t.unitY > 0.0f ? t.fontK : 0.0f;
	Int adjusted = k > 0.0f ? (Int)floorf(pointSize * k + 0.5f) : (TheGlobalLanguageData ? TheGlobalLanguageData->adjustFontSize(pointSize) : pointSize);
	if (adjusted < pointSize)
		adjusted = pointSize;
	return TheWindowManager->winFindFont("Arial", adjusted, bold);
}

void GXUIDrawKitButton(Int left, Int top, Int width, Int height, Bool lit)
{
	const char *prefix = lit ? "Buttons-HiLite-" : "Buttons-";
	AsciiString l, m, r;
	l.format("%sLeft", prefix);
	m.format("%sMiddle", prefix);
	r.format("%sRight", prefix);
	if (drawThreePiece(kitImage(l.str()), kitImage(m.str()), kitImage(r.str()), left, top, width, height))
	{
		return;
	}
	// Theme art missing: GO-coloured fill and frame.
	TheDisplay->drawFillRect(left, top, width, height, lit ? GameMakeColor(30, 40, 110, 255) : GameMakeColor(14, 18, 52, 255));
	GXUIDrawFrame(lit ? GXUIKitTextColor(TRUE) : GXUIColorLine(), left, top, width, height);
}

void GXUIDrawFrame(Color color, Int left, Int top, Int width, Int height)
{
	const Real thickness = (Real)(std::max)(1, GXUIScaleY(1));
	TheDisplay->drawOpenRect(left, top, width, height, thickness, color);
}

Color GXUIKitTextColor(Bool lit)
{
	return lit ? GameMakeColor(186, 255, 12, 255) : GameMakeColor(255, 255, 255, 255);
}

void GXUIPlayKitClick()
{
	AudioEventRTS click("GUIClick");
	if (TheAudio != nullptr)
	{
		TheAudio->addAudioEvent(&click);
	}
}

Color GXUIColorMuted()
{
	return GameMakeColor(154, 163, 199, 255);
}

Color GXUIColorLine()
{
	return GameMakeColor(47, 55, 168, 255);
}

Color GXUIColorPanelFill()
{
	return GameMakeColor(5, 7, 15, 242);
}
