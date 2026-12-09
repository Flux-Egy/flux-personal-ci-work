/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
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

 /***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S               ***
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : WW3D                                                         *
 *                                                                                             *
 *                     $Archive:: /Commando/Code/ww3d2/render2dsentence.h                     $*
 *                                                                                             *
 *                       Author:: Greg Hjelstrom                                               *
 *                                                                                             *
 *                     $Modtime:: 8/29/01 10:58a                                              $*
 *                                                                                             *
 *                    $Revision:: 6                                                           $*
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions:                                                                                  *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#pragma once

#include "always.h"
#include "render2d.h"
#include "Vector.h"
#include "vector2i.h"
#include "wwstring.h"
#include "win.h"

// GeneralsX @build fbraz 11/02/2026 BenderAI - FreeType2 for Linux text rendering (Phase 1.5)
#if defined(SAGE_USE_FREETYPE) && !defined(_WIN32)
    #include <ft2build.h>
    #include FT_FREETYPE_H
    #if defined(__APPLE__)
        #include <TargetConditionals.h>
    #endif
    // iOS/Android have no fontconfig; fonts resolve from a bundled fonts/ directory instead
    #if !(defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE) && !defined(__ANDROID__)
        #include <fontconfig/fontconfig.h>
    #endif
#endif

/*
** FontCharsClass
*/
class	SurfaceClass;

//
//	Private data structures
//
class FontCharsClassCharDataStruct
{
	W3DMPO_CODE(FontCharsClassCharDataStruct)
public:
	WCHAR				Value;
	// Width is the width of this glyph's cell in the atlas. It may be wider
	// than the typographic advance, because a glyph's bitmap can legitimately
	// overhang its advance and must not be clipped.
	short				Width;
	// GeneralsX @bugfix Android port 30/07/2026 the layout advance, kept
	// separate from the atlas cell width above. Zero means "not set" (the GDI
	// path), in which case Get_Char_Spacing falls back to the legacy formula.
	short				Advance = 0;
	uint16 *		Buffer;
};

enum { CHAR_BUFFER_LEN		= 32768 };

class FontCharsBuffer
{
	W3DMPO_CODE(FontCharsBuffer)
public:
	uint16			Buffer[CHAR_BUFFER_LEN];
};


class FontCharsClass : public RefCountClass
{
	W3DMPO_CODE(FontCharsClass)

public:
	FontCharsClass();
	virtual ~FontCharsClass() override;

	// TR: Hack for unicode font support
	FontCharsClass					*AlternateUnicodeFont;


	bool	Initialize_GDI_Font( const char *font_name, int point_size, bool is_bold );
	bool	Is_Font( const char *font_name, int point_size, bool is_bold );
	const char * Get_Name()			{ return Name; }

	int	Get_Char_Height()			{ return CharHeight; }
	int	Get_Char_Width( WCHAR ch );
	int	Get_Char_Spacing( WCHAR ch );

	int Get_Extra_Overlap() {return PixelOverlap;}

	// GeneralsX @bugfix Android port 31/07/2026 dest_ptr's true pixel size is
	// no longer assumed to be 16-bit -- see the call site in
	// Render2DSentenceClass::Build_Sentence_Not_Centered for why.
	void	Blit_Char( WCHAR ch, void *dest_ptr, int dest_stride, int dest_bytes_per_pixel, int x, int y );

#if defined(GENONLINE)
	// GenOnline @feature arcticdolphin 08/11/2026 Retail UI faces resolve to the registered GO UI font while this is on.
	static void	Set_UI_Font_Substitution( bool enable );
#if !defined(_WIN32)
	// GenOnline @feature bobtista 07/12/2026 Off Windows the GO UI font files register here, and FreeType creates the substituted faces from their bytes.
	static bool	Register_UI_Font_Data( const char *face, int weight, const void *data, int size );
#endif
	int	Get_Char_Ascent()			{ return CharAscent; }
	// GenOnline @tweak arcticdolphin 02/12/2026 The accent room above the capitals, so a label can centre on its capitals.
	int	Get_Char_Internal_Leading()	{ return CharInternalLeading; }
#endif

private:

	//
	//	Private methods
	//
	// GeneralsX @build fbraz 11/02/2026 BenderAI - Windows GDI text rendering
#ifdef _WIN32
	bool							Create_GDI_Font( const char *font_name );
	void							Free_GDI_Font();
	const FontCharsClassCharDataStruct *	Store_GDI_Char( WCHAR ch );
#endif
	
	// GeneralsX @build fbraz 11/02/2026 BenderAI - FreeType2 methods for Linux
#if defined(SAGE_USE_FREETYPE) && !defined(_WIN32)
	bool							Create_Freetype_Font( const char *font_name );
	void							Free_Freetype_Font( void );
	const FontCharsClassCharDataStruct *	Store_Freetype_Char( WCHAR ch );
	const char *					Locate_Font_FontConfig( const char *font_name );
	const char *					Locate_UI_Font( const char *font_name );	// GeneralsX @feature Flux Build 05/12/2026 v1.5 12225
	// GeneralsX @bugfix Android port 27/09/2026 Per-glyph fallback for scripts the base face lacks (CJK, Hangul, Arabic)
	void							Load_Freetype_Fallback_Faces( void );
	FT_Face							Find_Freetype_Fallback_Face( WCHAR ch, FT_UInt *glyph_index );
#endif
	
	void							Update_Current_Buffer( int char_width );
	const FontCharsClassCharDataStruct	*	Get_Char_Data( WCHAR ch );

	void							Grow_Unicode_Array( WCHAR ch );
	void							Free_Character_Arrays();

	//
	//	Private member data
	//
	StringClass							Name;
	DynamicVectorClass<FontCharsBuffer*>	BufferList;
	int									CurrPixelOffset;
	int									CharHeight;
	int									CharAscent;
	int									CharOverhang;
	int									PixelOverlap;
	int									PointSize;
	StringClass							GDIFontName;
	
	// GeneralsX @build fbraz 11/02/2026 BenderAI - Platform-specific font rendering members
#ifdef _WIN32
	HFONT									OldGDIFont;
	HBITMAP								OldGDIBitmap;
	HBITMAP								GDIBitmap;
	HFONT									GDIFont;
	uint8 *								GDIBitmapBits;
	HDC									MemDC;
#endif

#if defined(SAGE_USE_FREETYPE) && !defined(_WIN32)
	FT_Library							FTLibrary;
	FT_Face								FTFace;
	StringClass							FreetypeFontPath;
	enum { MAX_FT_FALLBACK_FACES = 12 };
	FT_Face								FTFallbackFaces[MAX_FT_FALLBACK_FACES];
	int									FTFallbackFaceCount;
	bool									FTFallbackFacesLoaded;
	// GeneralsX @feature Flux Build 05/12/2026 v1.5 12225 Set when a retail face (Arial, Times New Roman,
	// Generals) draws with the GeneralsOnline UI font, IBM Plex Sans (GenOnline's IsUIFont).
	bool									IsUIFont;
#endif
	
	FontCharsClassCharDataStruct *					ASCIICharArray[256];
	FontCharsClassCharDataStruct **					UnicodeCharArray;
	uint16								FirstUnicodeChar;
	uint16								LastUnicodeChar;
	bool									IsBold;
#if defined(GENONLINE)
#if !(defined(SAGE_USE_FREETYPE) && !defined(_WIN32))
	bool									IsUIFont;
#endif
	int									CharInternalLeading = 0;
#if !defined(_WIN32)
	int									UIFontDataIndex = -1;
#endif
#endif
};

#if defined(GENONLINE)
// GeneralsX @feature Flux Build 05/12/2026 GO port: GeneralsOnline's span markers (render2dsentence.h of the GO client, GPL).
// Private use characters in a sentence change the colour and style of the text after them. Flux's renderer does not
// draw the colours and styles yet (they come with GO's chat and news screens); it draws the markers as nothing.
enum
{
	SENTENCE_SPAN_COLOR = 0xE000, // Three SENTENCE_SPAN_CHANNEL plus value characters for red, green and blue follow it.
	SENTENCE_SPAN_RESET = 0xE001, // The text after it takes the colour and style the sentence is drawn with.
	SENTENCE_SPAN_STYLE = 0xE002, // One SENTENCE_SPAN_CHANNEL plus SENTENCE_STYLE flags character follows it.
	SENTENCE_RTL_VISUAL = 0xE003, // Already shaped and reordered RTL text (skip Prepare_RTL_Text / Mirror_RTL_Lines).
	SENTENCE_SPAN_CHANNEL = 0xE100,
};

enum
{
	SENTENCE_STYLE_SMALL = 1, // Drawn with the small span font on the baseline of the line.
	SENTENCE_STYLE_BOLD = 2, // Drawn with the bold span font.
	SENTENCE_STYLE_BOX = 4, // Outlined in its span colour.
};

// The number of characters of the span marker at the start of text, or 0 when text does not start with one.
int Sentence_Span_Length( const WCHAR *text );
// TRUE for every character that belongs to a span marker (markers and their channel characters).
bool Sentence_Is_Span_Char( WCHAR ch );
#endif

/*
** Render2DSentenceClass
*/
class Render2DSentenceClass {
public:
	//Render2DSentenceClass( FontCharsClass * font );
	Render2DSentenceClass();
	~Render2DSentenceClass();

	void				Render ();

	// GeneralsX @perf Android port 09/05/2026 Releases the shared glyph-atlas
	// recycle pool (see render2dsentence.cpp). Call on device reset/shutdown --
	// the pool intentionally outlives individual sentence objects.
	static void		Flush_Recycled_Textures ();

	// GeneralsX @feature Android port 27/09/2026 TRUE when the text is laid out right to left
	// (it contains an Arabic/Persian/Hebrew letter). Callers that place a left-aligned sentence
	// inside a box use this to right-align it instead, as RTL text reads from the right edge.
	static bool		Is_RTL_Text (const WCHAR *text);
	virtual	void	Reset ();
	void				Reset_Polys ();

	FontCharsClass *	Peek_Font()						{ return Font; }
	void	Set_Font( FontCharsClass *font );
#if defined(GENONLINE)
	// Fonts of the small and bold span styles, a style without its font draws with the sentence font.
	void	Set_Span_Fonts( FontCharsClass *small_font, FontCharsClass *bold_font );
	bool	Has_Span_Fonts() const						{ return SmallFont != nullptr || BoldFont != nullptr; }
	// Outlines of the boxed spans in screen coordinates from the last Draw_Sentence with span colours.
	int	Get_Box_Count() const							{ return Boxes.Count (); }
	const RectClass &	Get_Box_Rect( int index )	{ return Boxes[index].Rect; }
	uint32	Get_Box_Color( int index )				{ return Boxes[index].Color; }
#endif

	void	Set_Location( const Vector2 & loc );
	void	Set_Base_Location( const Vector2 & loc );
	bool	Set_Wrapping_Width (float width)					{ if(WrapWidth == width)
																											return false;
																										WrapWidth = width;
																										return true;	}
	bool	Set_Word_Wrap_Centered( bool isCentered ) { if(Centered == isCentered)
																											return false;
																										Centered = isCentered;
																										return true;}
	void Set_Hot_Key_Parse( bool parseHotKey ){ ParseHotKey = parseHotKey; }
	void Set_Use_Hard_Word_Wrap( bool useHardWrap){ useHardWordWrap = useHardWrap;	}
	//
	// Clipping support
	//
	void	Set_Clipping_Rect( const RectClass &rect )	{ ClipRect = rect; IsClippedEnabled = true; }
	bool	Is_Clipping_Enabled() const				{ return IsClippedEnabled; }
	void	Enable_Clipping( bool onoff )						{ IsClippedEnabled = onoff; }

	//
	//	Shader modification support
	//
	void			Make_Additive ();
	ShaderClass	Get_Shader () const						{ return Shader; }
	void			Set_Shader (ShaderClass shader);

//	void	Draw_Block( const RectClass & screen, unsigned long color = 0xFFFFFFFF );

	const RectClass & Get_Draw_Extents()			{ return DrawExtents; }
//	const RectClass & Get_Total_Extents()			{ return TotalExtents; }
//	const Vector2 & Get_Cursor()						{ return Cursor; }

	Vector2	Get_Text_Extents( const WCHAR * text );
	Vector2	Get_Formatted_Text_Extents( const WCHAR * text );

	//
	//	Sentence control
	//
	void	Build_Sentence (const WCHAR *text, int *hkX, int *hkY);
#if defined(GENONLINE)
	void	Draw_Sentence (uint32 color = 0xFFFFFFFF, bool useSpanColors = false);
#else
	void	Draw_Sentence (uint32 color = 0xFFFFFFFF);
#endif
	bool	Has_Sentence_Data () const						{ return SentenceData.Count () > 0; }

	//
	//	Texture hint
	//
	void	Set_Texture_Size_Hint( int hint )				{ TextureSizeHint = hint; }
	int	Get_Texture_Size_Hint() const				{ return TextureSizeHint; }

	void	Set_Mono_Spaced( bool onoff )						{ MonoSpaced = onoff; }

private:

	//
	//	Private structures
	//
	struct SentenceDataStruct {
		SurfaceClass *		Surface;
		RectClass			ScreenRect;
		RectClass			UVRect;
		// GeneralsX @feature Android port 27/09/2026 What Mirror_RTL_Lines needs per chunk: the
		// width of a blitted leading space, whether the word continues in the next chunk (split
		// at the texture edge), and whether it holds strong RTL/LTR characters.
		float					LeadPad;
		bool					JoinsNext;
		bool					HasRTL;
		bool					HasLTR;
#if defined(GENONLINE)
		uint32				SpanColor; // Zero when the chunk takes the colour the sentence is drawn with.
		int					SpanStyle;
		RectClass			BoxRect; // Outline of a boxed chunk in the coordinates of ScreenRect.
#endif

		bool operator== (const SentenceDataStruct &src)	{ return false; }
		bool operator!= (const SentenceDataStruct &src)	{ return true; }
	};

#if defined(GENONLINE)
	struct BoxStruct {
		RectClass			Rect;
		uint32				Color;

		bool operator== (const BoxStruct &src)	{ return false; }
		bool operator!= (const BoxStruct &src)	{ return true; }
	};

	FontCharsClass *	Span_Font () const;
#endif

	struct PendingSurfaceStruct {
		SurfaceClass *								Surface;
		DynamicVectorClass<Render2DClass *>	Renderers;

		bool operator== (const PendingSurfaceStruct &src)	{ return false; }
		bool operator!= (const PendingSurfaceStruct &src)	{ return true; }
	};

	struct RendererDataStruct {
		Render2DClass *	Renderer;
		SurfaceClass *		Surface;

		bool operator== (const RendererDataStruct &src)	{ return false; }
		bool operator!= (const RendererDataStruct &src)	{ return true; }
	};

	//
	//	Private methods
	//
	void	Reset_Sentence_Data ();
	void	Build_Textures ();
	void	Record_Sentence_Chunk (bool joins_next = false);
	void	Note_Chunk_Char (WCHAR ch);
	void	Mirror_RTL_Lines (int *hkX, int *hkY);
	void	Allocate_New_Surface (const WCHAR *text, bool justCalcExtents = false);
	void	Release_Pending_Surfaces ();
	void	Build_Sentence_Centered (const WCHAR *text, int *hkX, int *hkY);
	Vector2	Build_Sentence_Not_Centered (const WCHAR *text, int *hkX, int *hkY,bool justCalcExtents = false );
	//
	//	Private member data
	//
	DynamicVectorClass<SentenceDataStruct>		SentenceData;
	DynamicVectorClass<PendingSurfaceStruct>	PendingSurfaces;
	DynamicVectorClass<RendererDataStruct>		Renderers;
	FontCharsClass	*						Font;
	Vector2											BaseLocation;
	Vector2											Location;
	Vector2											Cursor;
	Vector2i										TextureOffset;
	int													TextureStartX;
	// GeneralsX @bugfix Android port 30/07/2026 how far the last blitted glyph's
	// cell spills past the advance we stepped by. Record_Sentence_Chunk has to
	// include it, or the final glyph of every chunk loses its tail.
	int													LastCharOverhang;
	// GeneralsX @feature Android port 27/09/2026 RTL layout state, see Mirror_RTL_Lines.
	float												PendingLeadPad;
	bool												ChunkHasRTL;
	bool												ChunkHasLTR;
	int													CurrTextureSize;
	int													TextureSizeHint;
	SurfaceClass *							CurSurface;
	bool												MonoSpaced;
	float												WrapWidth;
	bool												Centered;			// Determines whether or not to center each line
	RectClass										ClipRect;
	RectClass										DrawExtents;
	bool												IsClippedEnabled;
	bool												ParseHotKey;
	bool												useHardWordWrap;
#if defined(GENONLINE)
	uint32											CurrentSpanColor;
	int													CurrentSpanStyle;
	FontCharsClass *						SmallFont;
	FontCharsClass *						BoldFont;
	DynamicVectorClass<BoxStruct>				Boxes;
#endif

	// GeneralsX @bugfix Android port 31/07/2026 no longer typed uint16* --
	// see Blit_Char in render2dsentence.h and its call sites.
	void *											LockedPtr;
	int													LockedStride;
	int													LockedBytesPerPixel;
	TextureClass *							CurTexture;
	ShaderClass									Shader;
};
