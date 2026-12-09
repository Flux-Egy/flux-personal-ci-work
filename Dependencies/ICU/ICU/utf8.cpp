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

#include "ICU/utf8.h"

#include <string.h>

namespace
{

unsigned long nextWideCodepoint(const unichar* src, size_t srcLen, size_t& index)
{
	unsigned long code = static_cast<unsigned long>(src[index]);
	++index;
	if (code >= 0xD800 && code <= 0xDBFF && index < srcLen)
	{
		const unsigned long low = static_cast<unsigned long>(src[index]);
		if (low >= 0xDC00 && low <= 0xDFFF)
		{
			code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
			++index;
		}
	}
	if (code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
	{
		return 0xFFFD;
	}
	return code;
}

int encodeUtf8(unsigned long code, unsigned char out[4])
{
	if (code < 0x80)
	{
		out[0] = static_cast<unsigned char>(code);
		return 1;
	}
	if (code < 0x800)
	{
		out[0] = static_cast<unsigned char>(0xC0 | (code >> 6));
		out[1] = static_cast<unsigned char>(0x80 | (code & 0x3F));
		return 2;
	}
	if (code < 0x10000)
	{
		out[0] = static_cast<unsigned char>(0xE0 | (code >> 12));
		out[1] = static_cast<unsigned char>(0x80 | ((code >> 6) & 0x3F));
		out[2] = static_cast<unsigned char>(0x80 | (code & 0x3F));
		return 3;
	}
	out[0] = static_cast<unsigned char>(0xF0 | (code >> 18));
	out[1] = static_cast<unsigned char>(0x80 | ((code >> 12) & 0x3F));
	out[2] = static_cast<unsigned char>(0x80 | ((code >> 6) & 0x3F));
	out[3] = static_cast<unsigned char>(0x80 | (code & 0x3F));
	return 4;
}

bool decodeUtf8Step(const unsigned char* in, size_t len, size_t& index, unsigned long& code)
{
	const unsigned char lead = in[index];
	size_t extra = 0;
	if (lead < 0x80)
	{
		code = lead;
		++index;
		return true;
	}
	if ((lead & 0xE0) == 0xC0)
	{
		extra = 1;
		code = lead & 0x1F;
	}
	else if ((lead & 0xF0) == 0xE0)
	{
		extra = 2;
		code = lead & 0x0F;
	}
	else if ((lead & 0xF8) == 0xF0)
	{
		extra = 3;
		code = lead & 0x07;
	}
	else
	{
		return false;
	}

	if (index + extra >= len)
		return false;

	for (size_t k = 1; k <= extra; ++k)
	{
		const unsigned char c = in[index + k];
		if ((c & 0xC0) != 0x80)
			return false;
		code = (code << 6) | (c & 0x3F);
	}

	static const unsigned long kMin[4] = { 0, 0x80, 0x800, 0x10000 };
	if (code < kMin[extra] || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF))
		return false;

	index += extra + 1;
	return true;
}

} // namespace

size_t Wide_To_Utf8_Len(const unichar* src, size_t srcLen)
{
	return Wide_To_Utf8(nullptr, 0, src, srcLen);
}

size_t Wide_To_Utf8(char* dest, size_t destLen, const unichar* src, size_t srcLen)
{
	if (src == nullptr || srcLen == 0)
	{
		if (dest != nullptr && destLen > 0)
			dest[0] = '\0';
		return 0;
	}

	size_t needed = 0;
	size_t written = 0;
	bool full = false;
	size_t i = 0;
	while (i < srcLen)
	{
		const unsigned long code = nextWideCodepoint(src, srcLen, i);
		unsigned char bytes[4];
		const size_t n = static_cast<size_t>(encodeUtf8(code, bytes));
		if (dest != nullptr && !full && written + n <= destLen)
		{
			memcpy(dest + written, bytes, n);
			written += n;
		}
		else
		{
			full = true;
		}
		needed += n;
	}

	if (dest != nullptr && written < destLen)
		dest[written] = '\0';
	return needed;
}

size_t Utf8_To_Wide_Len(const char* src, size_t srcLen)
{
	return Utf8_To_Wide(nullptr, 0, src, srcLen);
}

size_t Utf8_To_Wide(unichar* dest, size_t destLen, const char* src, size_t srcLen)
{
	if (srcLen == 0)
	{
		if (dest != nullptr && destLen > 0)
			dest[0] = 0;
		return 0;
	}
	if (src == nullptr)
	{
		if (dest != nullptr && destLen > 0)
			dest[0] = 0;
		return UTF8_INVALID;
	}

	const unsigned char* in = reinterpret_cast<const unsigned char*>(src);
	size_t needed = 0;
	size_t written = 0;
	bool full = false;
	size_t i = 0;
	while (i < srcLen)
	{
		unsigned long code = 0;
		if (!decodeUtf8Step(in, srcLen, i, code))
		{
			if (dest != nullptr && destLen > 0)
				dest[0] = 0;
			return UTF8_INVALID;
		}
		const size_t units = (sizeof(unichar) == 2 && code > 0xFFFF) ? 2 : 1;
		if (dest != nullptr && !full && written + units <= destLen)
		{
			if (units == 2)
			{
				dest[written] = static_cast<unichar>(0xD800 + ((code - 0x10000) >> 10));
				dest[written + 1] = static_cast<unichar>(0xDC00 + ((code - 0x10000) & 0x3FF));
			}
			else
			{
				dest[written] = static_cast<unichar>(code);
			}
			written += units;
		}
		else
		{
			full = true;
		}
		needed += units;
	}

	if (dest != nullptr && written < destLen)
		dest[written] = 0;
	return needed;
}

size_t Utf8_Truncate_Len(const char* src, size_t srcLen, size_t maxLen)
{
	if (srcLen <= maxLen)
		return srcLen;
	if (src == nullptr || maxLen == 0)
		return 0;

	const unsigned char* in = reinterpret_cast<const unsigned char*>(src);
	size_t cut = maxLen;
	while (cut > 0 && (in[cut] & 0xC0) == 0x80)
	{
		--cut;
	}
	if (cut > 0)
	{
		// Verify the last sequence ending before `cut` is complete within `cut`.
		size_t lead = cut - 1;
		while (lead > 0 && (in[lead] & 0xC0) == 0x80)
		{
			--lead;
		}
		const unsigned char b = in[lead];
		size_t expected = 1;
		if (b < 0x80) expected = 1;
		else if ((b & 0xE0) == 0xC0) expected = 2;
		else if ((b & 0xF0) == 0xE0) expected = 3;
		else if ((b & 0xF8) == 0xF0) expected = 4;
		else return lead;

		if (cut - lead < expected)
			cut = lead;
	}
	return cut;
}
