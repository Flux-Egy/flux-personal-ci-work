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
	// Render-only visual mode for Android/bgfx (zero simulation/CRC/lockstep impact).
	// Mode: GX_BGFX_MODE = classic (default) | reforged
	// Per-feature overrides in Reforged mode:
	//   GX_BGFX_RF_SCALE          (0.50..1.50, default 0.85)
	//   GX_BGFX_RF_SHADOWS        (0/1, default 1)
	//   GX_BGFX_RF_PCF            (0/1, default 1)
	//   GX_BGFX_RF_BLOOM          (0/1, default 1)
	//   GX_BGFX_RF_COLORGRADE     (0/1, default 1)
	//   GX_BGFX_RF_SOFT_PARTICLES (0/1, default 1)
	//   GX_BGFX_RF_SSAO           (0/1, default 0)
	//   GX_BGFX_RF_HDR            (0/1, default 0)
	//   GX_BGFX_RF_SRGB           (0/1, default 0)
	bool EnvBool(const char * name, bool fallback)
	{
		const char * v = std::getenv(name);
		if (v == nullptr || v[0] == '\0')
		{
			return fallback;
		}
		return v[0] != '0' && v[0] != 'n' && v[0] != 'N' && v[0] != 'f' && v[0] != 'F';
	}

	bool IsReforgedMode()
	{
		static int cached = -1;
		if (cached < 0)
		{
			const char * mode = std::getenv("GX_BGFX_MODE");
			if (mode != nullptr && mode[0] != '\0')
			{
				cached = (std::strcmp(mode, "reforged") == 0 || std::strcmp(mode, "ultra") == 0) ? 1 : 0;
			}
			else
			{
				// Legacy fallback for older GX_BGFX_PRESET env var
				const char * preset = std::getenv("GX_BGFX_PRESET");
				cached = (preset != nullptr && (std::strcmp(preset, "reforged") == 0 || std::strcmp(preset, "ultra") == 0)) ? 1 : 0;
			}
		}
		return cached != 0;
	}
}

extern "C" const char * GGC_GetBgfxPresetName()
{
	return IsReforgedMode() ? "reforged" : "classic";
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
	if (IsReforgedMode() && EnvBool("GX_BGFX_RF_COLORGRADE", true))
	{
		// Subtle warm cinematic grade without bleaching desert maps.
		params[0] = 1.0f;  // enabled
		params[1] = 1.08f; // saturation
		params[2] = 0.04f; // contrast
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
	if (IsReforgedMode() && EnvBool("GX_BGFX_RF_BLOOM", true))
	{
		// Contract: x = enabled (1.0), y = threshold, z = intensity.
		params[0] = 1.0f;  // enabled
		params[1] = 0.82f; // threshold
		params[2] = 0.28f; // intensity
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
	return (IsReforgedMode() && EnvBool("GX_BGFX_RF_HDR", false)) ? 1 : 0;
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
	if (IsReforgedMode())
	{
		const char * s = std::getenv("GX_BGFX_RF_SCALE");
		if (s != nullptr && s[0] != '\0')
		{
			float v = static_cast<float>(std::atof(s));
			if (v < 0.50f) v = 0.50f;
			if (v > 1.50f) v = 1.50f;
			return v;
		}
		return 0.85f;
	}
	return 1.00f;
#else
	return 1.0f;
#endif
}

extern "C" void GGC_GetBgfxSSAOParams(float * params)
{
	if (!params)
	{
		return;
	}
	if (IsReforgedMode() && EnvBool("GX_BGFX_RF_SSAO", false))
	{
		params[0] = 1.0f;  // enabled
		params[1] = 1.0f;  // radius
		params[2] = 0.75f; // intensity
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
	return (IsReforgedMode() && EnvBool("GX_BGFX_RF_SRGB", false)) ? 1 : 0;
}

extern "C" int GGC_GetBgfxShadowFullPcf()
{
	return (IsReforgedMode() && EnvBool("GX_BGFX_RF_PCF", true)) ? 1 : 0;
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
	params[0] = (IsReforgedMode() && EnvBool("GX_BGFX_RF_SOFT_PARTICLES", true)) ? 1.0f : 0.0f;
	params[1] = 80.0f;
	params[2] = 0.0f;
	params[3] = 0.0f;
}
