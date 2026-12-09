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

#include "ICU/bidi.h"

#include <algorithm>
#include <vector>

namespace
{

struct ArabicForms
{
	unichar base;
	unichar isolated;
	unichar final_form;
	unichar initial;
	unichar medial;
};

static const ArabicForms kArabicForms[] = {
	{ 0x0621, 0xFE80, 0,      0,      0      },
	{ 0x0622, 0xFE81, 0xFE82, 0,      0      },
	{ 0x0623, 0xFE83, 0xFE84, 0,      0      },
	{ 0x0624, 0xFE85, 0xFE86, 0,      0      },
	{ 0x0625, 0xFE87, 0xFE88, 0,      0      },
	{ 0x0626, 0xFE89, 0xFE8A, 0xFE8B, 0xFE8C },
	{ 0x0627, 0xFE8D, 0xFE8E, 0,      0      },
	{ 0x0628, 0xFE8F, 0xFE90, 0xFE91, 0xFE92 },
	{ 0x0629, 0xFE93, 0xFE94, 0,      0      },
	{ 0x062A, 0xFE95, 0xFE96, 0xFE97, 0xFE98 },
	{ 0x062B, 0xFE99, 0xFE9A, 0xFE9B, 0xFE9C },
	{ 0x062C, 0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0 },
	{ 0x062D, 0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4 },
	{ 0x062E, 0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8 },
	{ 0x062F, 0xFEA9, 0xFEAA, 0,      0      },
	{ 0x0630, 0xFEAB, 0xFEAC, 0,      0      },
	{ 0x0631, 0xFEAD, 0xFEAE, 0,      0      },
	{ 0x0632, 0xFEAF, 0xFEB0, 0,      0      },
	{ 0x0633, 0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4 },
	{ 0x0634, 0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8 },
	{ 0x0635, 0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC },
	{ 0x0636, 0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0 },
	{ 0x0637, 0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4 },
	{ 0x0638, 0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8 },
	{ 0x0639, 0xFEC9, 0xFECA, 0xFECB, 0xFECC },
	{ 0x063A, 0xFECD, 0xFECE, 0xFECF, 0xFED0 },
	{ 0x0641, 0xFED1, 0xFED2, 0xFED3, 0xFED4 },
	{ 0x0642, 0xFED5, 0xFED6, 0xFED7, 0xFED8 },
	{ 0x0643, 0xFED9, 0xFEDA, 0xFEDB, 0xFEDC },
	{ 0x0644, 0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0 },
	{ 0x0645, 0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4 },
	{ 0x0646, 0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8 },
	{ 0x0647, 0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC },
	{ 0x0648, 0xFEED, 0xFEEE, 0,      0      },
	{ 0x0649, 0xFEEF, 0xFEF0, 0,      0      },
	{ 0x064A, 0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4 },
	{ 0x067E, 0xFB56, 0xFB57, 0xFB58, 0xFB59 },
	{ 0x0686, 0xFB7A, 0xFB7B, 0xFB7C, 0xFB7D },
	{ 0x0698, 0xFB8A, 0xFB8B, 0,      0      },
	{ 0x06A9, 0xFB8E, 0xFB8F, 0xFB90, 0xFB91 },
	{ 0x06AF, 0xFB92, 0xFB93, 0xFB94, 0xFB95 },
	{ 0x06CC, 0xFBFC, 0xFBFD, 0xFBFE, 0xFBFF },
};

const ArabicForms* FindArabicForms(unichar ch)
{
	for (const ArabicForms& forms : kArabicForms)
	{
		if (forms.base == ch)
			return &forms;
	}
	return nullptr;
}

enum JoiningType
{
	JOIN_NONE,
	JOIN_RIGHT,
	JOIN_DUAL,
	JOIN_CAUSING,
	JOIN_TRANSPARENT
};

JoiningType GetJoiningType(unichar ch)
{
	if ((ch >= 0x064B && ch <= 0x065F) || ch == 0x0670 || (ch >= 0x06D6 && ch <= 0x06ED))
		return JOIN_TRANSPARENT;
	if (ch == 0x0640 || ch == 0x200D)
		return JOIN_CAUSING;
	const ArabicForms* forms = FindArabicForms(ch);
	if (forms == nullptr || forms->final_form == 0)
		return JOIN_NONE;
	return forms->initial != 0 ? JOIN_DUAL : JOIN_RIGHT;
}

bool IsArabicDigitOrSeparator(unichar ch)
{
	return (ch >= 0x0660 && ch <= 0x066C) || (ch >= 0x06F0 && ch <= 0x06F9);
}

bool IsStrongRTL(unichar ch)
{
	if (IsArabicDigitOrSeparator(ch))
		return false;
	return (ch >= 0x0590 && ch <= 0x08FF) || (ch >= 0xFB1D && ch <= 0xFDFF) || (ch >= 0xFE70 && ch <= 0xFEFF);
}

bool IsStrongLTR(unichar ch)
{
	if ((ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z'))
		return true;
	if (ch >= L'0' && ch <= L'9')
		return false;
	if (ch == 0x061C || ch == 0x200E || ch == 0x200F || (ch >= 0x202A && ch <= 0x202E) || (ch >= 0x2066 && ch <= 0x2069))
		return false;
	if (ch < 0x00C0 || ch == 0x00D7 || ch == 0x00F7 || (ch >= 0x2000 && ch <= 0x2BFF) || (ch >= 0x3000 && ch <= 0x303F))
		return false;
	return !IsStrongRTL(ch) && !IsArabicDigitOrSeparator(ch);
}

bool IsNumberChar(unichar ch)
{
	return (ch >= L'0' && ch <= L'9') || (ch >= 0x0660 && ch <= 0x0669) || (ch >= 0x06F0 && ch <= 0x06F9);
}

unichar MirrorBracket(unichar ch)
{
	switch (ch)
	{
		case L'(': return L')';
		case L')': return L'(';
		case L'[': return L']';
		case L']': return L'[';
		case L'{': return L'}';
		case L'}': return L'{';
		case L'<': return L'>';
		case L'>': return L'<';
		case 0x00AB: return 0x00BB;
		case 0x00BB: return 0x00AB;
		default: return ch;
	}
}

int DetectStrongLevel(const unichar* text, size_t begin, size_t end)
{
	int isolateDepth = 0;
	for (size_t i = begin; i < end; ++i)
	{
		const unichar ch = text[i];
		if (ch == 0x2068 || ch == 0x2066 || ch == 0x2067)
		{
			++isolateDepth;
			continue;
		}
		if (ch == 0x2069)
		{
			if (isolateDepth > 0)
				--isolateDepth;
			continue;
		}
		if (isolateDepth > 0)
			continue;
		if (IsStrongRTL(ch))
			return 1;
		if (IsStrongLTR(ch))
			return 0;
	}
	// If every strong character sits inside isolates, fall back to scanning inside them.
	for (size_t i = begin; i < end; ++i)
	{
		const unichar ch = text[i];
		if (IsStrongRTL(ch))
			return 1;
		if (IsStrongLTR(ch))
			return 0;
	}
	return 0;
}

struct ReorderItem
{
	int dir; // 0: neutral, 1: LTR/number, 2: RTL
	std::vector<unichar> chars;
	std::vector<int> indices;
	bool isIsolate = false;
};

void ReorderRange(const unichar* line, size_t begin, size_t end, int baseLevel,
	std::vector<unichar>& outChars, std::vector<int>& outIndices)
{
	if (begin >= end)
		return;

	std::vector<ReorderItem> items;
	for (size_t i = begin; i < end; )
	{
		if (line[i] == 0x2068)
		{
			size_t match = i + 1;
			int depth = 1;
			while (match < end && depth > 0)
			{
				if (line[match] == 0x2068) ++depth;
				else if (line[match] == 0x2069) --depth;
				++match;
			}
			const size_t innerBegin = i + 1;
			const bool hasClose = match > innerBegin && line[match - 1] == 0x2069;
			const size_t innerEnd = hasClose ? (match - 1) : match;
			const int innerLevel = DetectStrongLevel(line, innerBegin, innerEnd);

			ReorderItem item;
			item.dir = 0; // Neutral in outer paragraph
			item.isIsolate = true;
			item.chars.push_back(line[i]);
			item.indices.push_back(static_cast<int>(i));
			ReorderRange(line, innerBegin, innerEnd, innerLevel, item.chars, item.indices);
			if (hasClose)
			{
				item.chars.push_back(line[match - 1]);
				item.indices.push_back(static_cast<int>(match - 1));
			}
			items.push_back(std::move(item));
			i = match;
			continue;
		}

		const unichar ch = line[i];
		ReorderItem item;
		item.chars.push_back(ch);
		item.indices.push_back(static_cast<int>(i));
		if (IsStrongRTL(ch))
			item.dir = 2;
		else if (IsStrongLTR(ch) || IsNumberChar(ch))
			item.dir = 1;
		else
			item.dir = 0;
		items.push_back(std::move(item));
		++i;
	}

	const int embedDir = (baseLevel & 1) ? 2 : 1;
	for (size_t u = 0; u < items.size(); ++u)
	{
		if (items[u].dir != 0)
			continue;
		int before = embedDir;
		int after = embedDir;
		for (size_t k = u; k-- > 0; )
		{
			if (items[k].dir != 0) { before = items[k].dir; break; }
		}
		for (size_t k = u + 1; k < items.size(); ++k)
		{
			if (items[k].dir != 0) { after = items[k].dir; break; }
		}
		items[u].dir = (before == after) ? before : embedDir;
	}

	struct Run
	{
		size_t start;
		size_t end;
		int dir;
	};
	std::vector<Run> runs;
	for (size_t u = 0; u < items.size(); )
	{
		const int d = items[u].dir;
		size_t e = u + 1;
		while (e < items.size() && items[e].dir == d)
			++e;
		runs.push_back({ u, e, d });
		u = e;
	}

	auto emitRun = [&](const Run& r)
	{
		if (r.dir == 2)
		{
			for (size_t u = r.end; u-- > r.start; )
			{
				const ReorderItem& it = items[u];
				for (size_t c = 0; c < it.chars.size(); ++c)
				{
					outChars.push_back(it.isIsolate ? it.chars[c] : MirrorBracket(it.chars[c]));
					outIndices.push_back(it.indices[c]);
				}
			}
		}
		else
		{
			for (size_t u = r.start; u < r.end; ++u)
			{
				const ReorderItem& it = items[u];
				for (size_t c = 0; c < it.chars.size(); ++c)
				{
					outChars.push_back(it.chars[c]);
					outIndices.push_back(it.indices[c]);
				}
			}
		}
	};

	if (embedDir == 2)
	{
		for (size_t r = runs.size(); r-- > 0; )
			emitRun(runs[r]);
	}
	else
	{
		for (size_t r = 0; r < runs.size(); ++r)
			emitRun(runs[r]);
	}
}

} // namespace

bool Bidi_Get_Paragraph_Level(const unichar* text, size_t length, int* level)
{
	if (level == nullptr)
		return false;
	if (text == nullptr || length == 0)
	{
		*level = 0;
		return true;
	}
	*level = DetectStrongLevel(text, 0, length);
	return true;
}

bool Bidi_Shape_Arabic(unichar* dest, size_t* destLength, const unichar* text, size_t length)
{
	if (destLength == nullptr)
		return false;
	if (length == 0)
	{
		*destLength = 0;
		return true;
	}
	if (dest == nullptr || text == nullptr)
		return false;

	auto neighbourType = [&](size_t i, int step) -> JoiningType
	{
		for (long j = static_cast<long>(i) + step; j >= 0 && j < static_cast<long>(length); j += step)
		{
			const JoiningType type = GetJoiningType(text[j]);
			if (type != JOIN_TRANSPARENT)
				return type;
		}
		return JOIN_NONE;
	};

	size_t outPos = 0;
	for (size_t i = 0; i < length; ++i)
	{
		const unichar ch = text[i];
		if (ch == 0x200C || ch == 0x200D)
			continue;
		const JoiningType type = GetJoiningType(ch);
		if (type == JOIN_TRANSPARENT)
			continue;
		if (type != JOIN_RIGHT && type != JOIN_DUAL)
		{
			dest[outPos++] = ch;
			continue;
		}

		const JoiningType prev = neighbourType(i, -1);
		const bool joinsPrev = (prev == JOIN_DUAL || prev == JOIN_CAUSING);

		if (ch == 0x0644 && i + 1 < length)
		{
			unichar ligature = 0;
			switch (text[i + 1])
			{
				case 0x0622: ligature = 0xFEF5; break;
				case 0x0623: ligature = 0xFEF7; break;
				case 0x0625: ligature = 0xFEF9; break;
				case 0x0627: ligature = 0xFEFB; break;
				default: break;
			}
			if (ligature != 0)
			{
				dest[outPos++] = joinsPrev ? static_cast<unichar>(ligature + 1) : ligature;
				++i;
				continue;
			}
		}

		const JoiningType next = neighbourType(i, +1);
		const bool joinsNext = (type == JOIN_DUAL) && (next == JOIN_DUAL || next == JOIN_RIGHT || next == JOIN_CAUSING);

		const ArabicForms* forms = FindArabicForms(ch);
		unichar shaped = forms->isolated;
		if (joinsPrev && joinsNext)
			shaped = forms->medial;
		else if (joinsPrev)
			shaped = forms->final_form;
		else if (joinsNext)
			shaped = forms->initial;
		dest[outPos++] = shaped;
	}

	*destLength = outPos;
	return true;
}

bool Bidi_Reorder_Line(unichar* dest, int* logicalIndex, const unichar* paragraph, size_t paragraphLength,
	size_t lineStart, size_t lineLength, int level)
{
	if (lineLength == 0)
		return true;
	if (dest == nullptr || paragraph == nullptr || lineStart + lineLength > paragraphLength)
		return false;

	const unichar* line = paragraph + lineStart;
	std::vector<unichar> outChars;
	std::vector<int> outIndices;
	outChars.reserve(lineLength);
	outIndices.reserve(lineLength);

	ReorderRange(line, 0, lineLength, level, outChars, outIndices);

	if (outChars.size() != lineLength)
	{
		for (size_t i = 0; i < lineLength; ++i)
		{
			dest[i] = line[i];
			if (logicalIndex != nullptr)
				logicalIndex[i] = static_cast<int>(i);
		}
		return true;
	}

	for (size_t i = 0; i < lineLength; ++i)
	{
		dest[i] = outChars[i];
		if (logicalIndex != nullptr)
			logicalIndex[i] = outIndices[i];
	}
	return true;
}
