#pragma once

#include "Display/DisplayHdPanel.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"

#include <string_view>
#include <unordered_map>
#include <vector>

namespace Weltall
{
	/**
	 * A font for the HD panels: the glyphs of its faces in one picture (an atlas, white with coverage in alpha), and where
	 * each lies and how it advances. Read from the atlas's text file:
	 *   atlas <width> <height>
	 *   face <index> <em size in pixels> <ascent> <descent>
	 *   glyph <face> <code point> <x> <y> <width> <height> <left> <top> <advance>
	 * fields apart by tabs, left and top placing the glyph's picture from the pen on the baseline, in the atlas's pixels.
	 */
	class FHdFont
	{
	public:
		struct FGlyph
		{
			float X = 0.0f;
			float Y = 0.0f;
			float Width = 0.0f;
			float Height = 0.0f;
			float Left = 0.0f;
			float Top = 0.0f;
			float Advance = 0.0f;
		};

		struct FFace
		{
			float Size = 0.0f;
			float Ascent = 0.0f;
			float Descent = 0.0f;
		};

		WELTALLCORE_API static TResult<FHdFont> Read(std::string_view Text);

		int32 AtlasWidth() const { return Width; }
		int32 AtlasHeight() const { return Height; }
		/** Null for a face or a character the font does not have. */
		WELTALLCORE_API const FGlyph* Glyph(int32 FaceIndex, uint32 CodePoint) const;
		WELTALLCORE_API const FFace* Face(int32 FaceIndex) const;
		/** Whether the face has every character of Text (UTF-8). */
		WELTALLCORE_API bool Has(int32 FaceIndex, std::string_view Text) const;
		/** How wide Text is drawn Pixels high, characters the font does not have taking no room. */
		WELTALLCORE_API float Measure(int32 FaceIndex, float Pixels, std::string_view Text) const;
		/**
		 * The quads of Text drawn Pixels high in Color (premultiplied), its pen starting at Left on Baseline; characters the
		 * font does not have are left out.
		 */
		WELTALLCORE_API void AddText(std::vector<FDisplayHdQuad>& Quads, int32 FaceIndex, float Pixels, float Left, float Baseline, std::string_view Text,
			const std::array<float, 4>& Color) const;

	private:
		int32 Width = 0;
		int32 Height = 0;
		std::vector<FFace> Faces;
		std::unordered_map<uint64, FGlyph> Glyphs;
	};
}
