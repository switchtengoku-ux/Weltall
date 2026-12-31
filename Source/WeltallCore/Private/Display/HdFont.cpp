#include "Display/HdFont.h"

#include <algorithm>
#include <charconv>
#include <string>

namespace Weltall
{
	namespace
	{
		/** The next code point of UTF-8 text from At, which it moves past; a broken sequence reads as one byte of its own. */
		uint32 NextCodePoint(std::string_view Text, std::size_t& At)
		{
			const uint8 First = static_cast<uint8>(Text[At++]);
			const int32 Following = First >= 0xF0 ? 3 : First >= 0xE0 ? 2 : First >= 0xC0 ? 1 : 0;
			if (Following == 0 || At + static_cast<std::size_t>(Following) > Text.size())
			{
				return First;
			}
			uint32 CodePoint = First & (0x3Fu >> Following);
			for (int32 Byte = 0; Byte < Following; ++Byte)
			{
				CodePoint = CodePoint << 6 | (static_cast<uint8>(Text[At++]) & 0x3Fu);
			}
			return CodePoint;
		}

		uint64 GlyphKey(int32 FaceIndex, uint32 CodePoint)
		{
			return static_cast<uint64>(static_cast<uint32>(FaceIndex)) << 32 | CodePoint;
		}

		/** The line's fields apart by tabs. */
		std::vector<std::string_view> Fields(std::string_view Line)
		{
			std::vector<std::string_view> Out;
			std::size_t Start = 0;
			while (Start <= Line.size())
			{
				const std::size_t Tab = Line.find('\t', Start);
				const std::size_t End = Tab == std::string_view::npos ? Line.size() : Tab;
				Out.push_back(Line.substr(Start, End - Start));
				Start = End + 1;
			}
			return Out;
		}

		bool ReadNumber(std::string_view Field, float& Value)
		{
			const char* const End = Field.data() + Field.size();
			const std::from_chars_result Read = std::from_chars(Field.data(), End, Value);
			return Read.ec == std::errc() && Read.ptr == End;
		}
	}

	TResult<FHdFont> FHdFont::Read(std::string_view Text)
	{
		FHdFont Font;
		std::size_t Start = 0;
		int32 LineNumber = 0;
		while (Start < Text.size())
		{
			std::size_t End = Text.find('\n', Start);
			if (End == std::string_view::npos)
			{
				End = Text.size();
			}
			std::string_view Line = Text.substr(Start, End - Start);
			Start = End + 1;
			++LineNumber;
			if (!Line.empty() && Line.back() == '\r')
			{
				Line.remove_suffix(1);
			}
			if (Line.empty() || Line.front() == '#')
			{
				continue;
			}
			const std::vector<std::string_view> Field = Fields(Line);
			std::vector<float> Numbers(Field.size() - 1);
			bool bRead = true;
			for (std::size_t Index = 1; Index < Field.size(); ++Index)
			{
				bRead = bRead && ReadNumber(Field[Index], Numbers[Index - 1]);
			}
			const auto Broken = [LineNumber] { return FError{"The HD font has a line it cannot read: line " + std::to_string(LineNumber) + "."}; };
			if (!bRead)
			{
				return Broken();
			}
			if (Field[0] == "atlas" && Numbers.size() == 2)
			{
				Font.Width = static_cast<int32>(Numbers[0]);
				Font.Height = static_cast<int32>(Numbers[1]);
			}
			else if (Field[0] == "face" && Numbers.size() == 4)
			{
				const std::size_t Index = static_cast<std::size_t>(Numbers[0]);
				if (Index > 15)
				{
					return Broken();
				}
				Font.Faces.resize(std::max(Font.Faces.size(), Index + 1));
				Font.Faces[Index] = {Numbers[1], Numbers[2], Numbers[3]};
			}
			else if (Field[0] == "glyph" && Numbers.size() == 9)
			{
				Font.Glyphs[GlyphKey(static_cast<int32>(Numbers[0]), static_cast<uint32>(Numbers[1]))] =
					{Numbers[2], Numbers[3], Numbers[4], Numbers[5], Numbers[6], Numbers[7], Numbers[8]};
			}
			else
			{
				return Broken();
			}
		}
		if (Font.Width <= 0 || Font.Height <= 0 || Font.Faces.empty() || Font.Glyphs.empty())
		{
			return FError{"The HD font names no atlas, face or glyph."};
		}
		return Font;
	}

	const FHdFont::FGlyph* FHdFont::Glyph(int32 FaceIndex, uint32 CodePoint) const
	{
		const auto Found = Glyphs.find(GlyphKey(FaceIndex, CodePoint));
		return Found == Glyphs.end() ? nullptr : &Found->second;
	}

	const FHdFont::FFace* FHdFont::Face(int32 FaceIndex) const
	{
		return FaceIndex >= 0 && static_cast<std::size_t>(FaceIndex) < Faces.size() ? &Faces[static_cast<std::size_t>(FaceIndex)] : nullptr;
	}

	bool FHdFont::Has(int32 FaceIndex, std::string_view Text) const
	{
		for (std::size_t At = 0; At < Text.size();)
		{
			if (Glyph(FaceIndex, NextCodePoint(Text, At)) == nullptr)
			{
				return false;
			}
		}
		return true;
	}

	float FHdFont::Measure(int32 FaceIndex, float Pixels, std::string_view Text) const
	{
		const FFace* Shown = Face(FaceIndex);
		if (Shown == nullptr || Shown->Size <= 0.0f)
		{
			return 0.0f;
		}
		float Total = 0.0f;
		for (std::size_t At = 0; At < Text.size();)
		{
			if (const FGlyph* Found = Glyph(FaceIndex, NextCodePoint(Text, At)))
			{
				Total += Found->Advance;
			}
		}
		return Total * Pixels / Shown->Size;
	}

	void FHdFont::AddText(std::vector<FDisplayHdQuad>& Quads, int32 FaceIndex, float Pixels, float Left, float Baseline, std::string_view Text,
		const std::array<float, 4>& Color) const
	{
		const FFace* Shown = Face(FaceIndex);
		if (Shown == nullptr || Shown->Size <= 0.0f)
		{
			return;
		}
		const float Ratio = Pixels / Shown->Size;
		const float AtlasX = static_cast<float>(Width);
		const float AtlasY = static_cast<float>(Height);
		float Pen = Left;
		for (std::size_t At = 0; At < Text.size();)
		{
			const FGlyph* Found = Glyph(FaceIndex, NextCodePoint(Text, At));
			if (Found == nullptr)
			{
				continue;
			}
			if (Found->Width > 0.0f && Found->Height > 0.0f)
			{
				FDisplayHdQuad& Quad = Quads.emplace_back();
				const float X0 = Pen + Found->Left * Ratio;
				const float Y0 = Baseline + Found->Top * Ratio;
				Quad.Rect = {X0, Y0, X0 + Found->Width * Ratio, Y0 + Found->Height * Ratio};
				Quad.Uv = {Found->X / AtlasX, Found->Y / AtlasY, (Found->X + Found->Width) / AtlasX, (Found->Y + Found->Height) / AtlasY};
				Quad.Color0 = Color;
				Quad.Color1 = Color;
				Quad.Shape = {0.0f, 0.0f, static_cast<float>(EDisplayHdShape::Glyph), 0.0f};
			}
			Pen += Found->Advance * Ratio;
		}
	}
}
