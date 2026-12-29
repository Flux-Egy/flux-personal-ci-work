/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// TheSuperHackers @refactor bobtista 04/12/2026 Settings read by the bgfx backend. These return the defaults
// that apply when no Bgfx.ini overrides them.

#include "WWLib/GgcRuntimeFlags.h"
#include <cstdlib>
#include <cstring>

namespace
{
	// Render-only visual presets for Android/bgfx (zero simulation/CRC/lockstep impact).
	// Set via GX_BGFX_PRESET: performance | classic | balanced (default) | high | reforged
	enum class BgfxVisualPreset
	{
		Performance,
		Classic,
		Balanced,
		High,
		Reforged
	};

	BgfxVisualPreset GetBgfxVisualPreset()
	{
		static int cached = -1;
		if (cached < 0)
		{
			const char *env = std::getenv("GX_BGFX_PRESET");
			if (env != nullptr)
			{
				if (std::strcmp(env, "performance") == 0 || std::strcmp(env, "perf") == 0)
					cached = static_cast<int>(BgfxVisualPreset::Performance);
				else if (std::strcmp(env, "classic") == 0)
					cached = static_cast<int>(BgfxVisualPreset::Classic);
				else if (std::strcmp(env, "high") == 0)
					cached = static_cast<int>(BgfxVisualPreset::High);
				else if (std::strcmp(env, "reforged") == 0 || std::strcmp(env, "ultra") == 0)
					cached = static_cast<int>(BgfxVisualPreset::Reforged);
				else
					cached = static_cast<int>(BgfxVisualPreset::Balanced);
			}
			else
			{
				cached = static_cast<int>(BgfxVisualPreset::Balanced);
			}
		}
		return static_cast<BgfxVisualPreset>(cached);
	}
}

extern "C" const char * GGC_GetBgfxPresetName()
{
	switch (GetBgfxVisualPreset())
	{
		case BgfxVisualPreset::Performance: return "performance";
		case BgfxVisualPreset::Classic:     return "classic";
		case BgfxVisualPreset::Balanced:    return "balanced";
		case BgfxVisualPreset::High:        return "high";
		case BgfxVisualPreset::Reforged:    return "reforged";
	}
	return "balanced";
}

extern "C" void GGC_GetBgfxWipeParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.5f;
	params[1] = 0.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" void GGC_GetBgfxColorGradeParams(float * params)
{
	if (!params)
	{
		return;
	}

	const BgfxVisualPreset preset = GetBgfxVisualPreset();
	if (preset == BgfxVisualPreset::High || preset == BgfxVisualPreset::Reforged)
	{
		params[0] = (preset == BgfxVisualPreset::Reforged) ? 0.55f : 0.40f; // strength
		params[1] = (preset == BgfxVisualPreset::Reforged) ? 1.12f : 1.08f; // saturation
		params[2] = (preset == BgfxVisualPreset::Reforged) ? 0.08f : 0.05f; // contrast
		params[3] = 0.0f;
		return;
	}
	params[0] = 0.0f;
	params[1] = 1.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" void GGC_GetBgfxBloomParams(float * params)
{
	if (!params)
	{
		return;
	}

	const BgfxVisualPreset preset = GetBgfxVisualPreset();
	if (preset == BgfxVisualPreset::Reforged)
	{
		params[0] = 0.45f; // intensity
		params[1] = 0.78f; // threshold
		params[2] = 0.0f;
		params[3] = 0.0f;
		return;
	}
	if (preset == BgfxVisualPreset::High)
	{
		params[0] = 0.30f; // intensity
		params[1] = 0.82f; // threshold
		params[2] = 0.0f;
		params[3] = 0.0f;
		return;
	}
	params[0] = 0.0f;
	params[1] = 0.75f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" int GGC_GetBgfxHdrEnabled()
{
	return GetBgfxVisualPreset() == BgfxVisualPreset::Reforged ? 1 : 0;
}

extern "C" void GGC_GetBgfxPostFx2Params(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 0.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" float GGC_GetBgfxRenderScale()
{
#if defined(__ANDROID__)
	switch (GetBgfxVisualPreset())
	{
		case BgfxVisualPreset::Performance: return 0.70f;
		case BgfxVisualPreset::Classic:     return 0.85f;
		case BgfxVisualPreset::Balanced:    return 0.80f;
		case BgfxVisualPreset::High:        return 0.90f;
		case BgfxVisualPreset::Reforged:    return 1.00f;
	}
#endif
	return 1.0f;
}

extern "C" void GGC_GetBgfxSSAOParams(float * params)
{
	if (!params)
	{
		return;
	}

	if (GetBgfxVisualPreset() == BgfxVisualPreset::Reforged)
	{
		params[0] = 0.5f;  // enable/mix
		params[1] = 1.0f;  // radius
		params[2] = 0.85f; // intensity
		params[3] = 0.0f;
		return;
	}
	params[0] = 0.0f;
	params[1] = 1.0f;
	params[2] = 1.0f;
	params[3] = 0.0f;
}

extern "C" void GGC_GetBgfxMaterialFxParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0f;
	params[1] = 0.0f;
	params[2] = 3.0f;
	params[3] = 1.0f;
}

extern "C" float GGC_GetPCannonDimTarget()
{
	return 0.72f;
}

extern "C" void GGC_GetBgfxShadowMapParams(float * params)
{
	if (!params)
	{
		return;
	}

	params[0] = 0.0006f;
	params[1] = 0.35f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}

extern "C" int GGC_GetBgfxPointFilter()
{
	return 0;
}

extern "C" const char * GGC_GetBgfxRenderer()
{
	return "";
}

extern "C" int GGC_GetBgfxSrgb()
{
	return GetBgfxVisualPreset() == BgfxVisualPreset::Reforged ? 1 : 0;
}

extern "C" int GGC_GetBgfxShadowFullPcf()
{
	return GetBgfxVisualPreset() == BgfxVisualPreset::Reforged ? 1 : 0;
}

extern "C" void GGC_GetBgfxDiagnosticFlags(int * logStats, int * noSceneFramebuffer, int * noPostFx)
{
	if (logStats)
	{
		*logStats = 0;
	}
	if (noSceneFramebuffer)
	{
		*noSceneFramebuffer = 0;
	}
	if (noPostFx)
	{
		// GenOnline @feature bobtista 15/12/2026 The rendering tests turn the post effects off to compare exact colors.
		*noPostFx = GgcFlags::Enabled(GgcFlag_BgfxNoPostFx) ? 1 : 0;
	}
}

extern "C" int GGC_GetBgfxScreenshotFrame()
{
	return 0;
}

extern "C" const char * GGC_GetBgfxScreenshotPath()
{
	return "";
}

extern "C" void GGC_ClearBgfxScreenshotRequest()
{
}

extern "C" void GGC_GetBgfxSoftParticleParams(float * params)
{
	if (!params)
	{
		return;
	}

	const BgfxVisualPreset preset = GetBgfxVisualPreset();
	params[0] = (preset == BgfxVisualPreset::High || preset == BgfxVisualPreset::Reforged) ? 1.0f : 0.0f;
	params[1] = 80.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}
