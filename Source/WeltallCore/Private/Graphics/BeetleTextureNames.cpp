#include "Graphics/BeetleTextureNames.h"

#include "Foundation/Crc32.h"

#include <algorithm>
#include <array>
#include <charconv>

namespace Weltall
{
	namespace
	{
		constexpr std::size_t MostHexDigits = 8;

		int32 TexelsInUnit(ETextureDepth Depth)
		{
			return Depth == ETextureDepth::Indexed4 ? 4 : Depth == ETextureDepth::Indexed8 ? 2 : 1;
		}

		std::optional<uint32> HexGroup(std::string_view Digits)
		{
			if (Digits.empty() || Digits.size() > MostHexDigits)
			{
				return std::nullopt;
			}
			uint32 Value = 0;
			for (const char Digit : Digits)
			{
				const uint32 Lowered = static_cast<uint32>(Digit | 0x20);
				uint32 Nibble = 0;
				if (Digit >= '0' && Digit <= '9')
				{
					Nibble = static_cast<uint32>(Digit - '0');
				}
				else if (Lowered >= 'a' && Lowered <= 'f')
				{
					Nibble = Lowered - 'a' + 10;
				}
				else
				{
					return std::nullopt;
				}
				Value = Value << 4 | Nibble;
			}
			return Value;
		}

		/** The palette over the indices the upload's units name, at the view's depth. */
		uint32 ReducedPaletteOf(const FVramUpload& Upload, ETextureDepth Depth, std::span<const uint16> Clut, uint32 Whole)
		{
			if (Clut.empty())
			{
				return Whole;
			}
			const bool bFour = Depth == ETextureDepth::Indexed4;
			const std::size_t Least = bFour ? Upload.Least4 : Upload.Least8;
			const std::size_t Greatest = bFour ? Upload.Greatest4 : Upload.Greatest8;
			return Crc32OfUnits(Clut.subspan(Least, Greatest - Least + 1));
		}
	}

	std::string BeetleTextureFileName(const FBeetleTextureName& Name)
	{
		std::array<char, 2 * MostHexDigits + 1> Text{};
		char* End = std::to_chars(Text.data(), Text.data() + MostHexDigits, Name.Upload, 16).ptr;
		*End++ = '-';
		End = std::to_chars(End, Text.data() + Text.size(), Name.Palette, 16).ptr;
		return std::string(Text.data(), End);
	}

	std::optional<FBeetleTextureName> BeetleTextureNameOf(std::string_view BaseName)
	{
		const std::size_t Dash = BaseName.find('-');
		if (Dash == std::string_view::npos)
		{
			return std::nullopt;
		}
		const std::optional<uint32> Upload = HexGroup(BaseName.substr(0, Dash));
		const std::optional<uint32> Palette = HexGroup(BaseName.substr(Dash + 1));
		if (!Upload || !Palette)
		{
			return std::nullopt;
		}
		return FBeetleTextureName{*Upload, *Palette};
	}

	std::vector<FBeetleTexturePart> BeetleTextureParts(const FVram& Vram, const FTextureRegion& Region)
	{
		std::vector<FBeetleTexturePart> Parts;
		const FTexturePage Page = TextureViewPage(Region.View);
		if (Page.Y >= FVram::Height || Vram.UploadParts().empty())
		{
			return Parts;
		}
		const int32 Per = TexelsInUnit(Page.Depth);
		const int32 Left = Page.X * Per + Region.PictureFirstU();
		const int32 Top = Page.Y + Region.PictureFirstV();
		const int32 Right = Left + Region.PictureTexelsWide();
		const int32 Bottom = Top + Region.PictureTexelsHigh();
		std::array<uint16, 256> Colors{};
		const std::span<const uint16> Clut = ReadTextureViewClut(Vram, Region.View, Colors);
		const uint32 Palette = Clut.empty() ? 0 : Crc32OfUnits(Clut);
		for (const FVramUploadPart& Part : Vram.UploadParts())
		{
			// A page that wraps past VRAM's right edge reaches the parts at its left as columns past it, and one before its left edge those at its right.
			for (const int32 Shift : {0, FVram::Width, -FVram::Width})
			{
				const int32 PartLeft = (Part.Rect.X + Shift) * Per;
				const int32 Shown = std::max(Left, PartLeft);
				const int32 ShownTop = std::max<int32>(Top, Part.Rect.Y);
				const int32 ShownRight = std::min(Right, PartLeft + Part.Rect.Width * Per);
				const int32 ShownBottom = std::min(Bottom, Part.Rect.Y + Part.Rect.Height);
				if (ShownRight <= Shown || ShownBottom <= ShownTop)
				{
					continue;
				}
				FBeetleTexturePart Found;
				Found.Upload = Part.Upload->Crc;
				Found.Palette = Palette;
				Found.ReducedPalette = ReducedPaletteOf(*Part.Upload, Page.Depth, Clut, Palette);
				Found.UploadUnitsWide = Part.Upload->Width;
				Found.UploadUnitsHigh = Part.Upload->Height;
				Found.FromU = Part.FromX * Per + Shown - PartLeft;
				Found.FromV = Part.FromY + ShownTop - Part.Rect.Y;
				Found.U = Shown - Left;
				Found.V = ShownTop - Top;
				Found.Width = ShownRight - Shown;
				Found.Height = ShownBottom - ShownTop;
				Found.Kind = Part.Upload->Kind;
				Parts.push_back(Found);
			}
		}
		return Parts;
	}

	std::vector<FBeetleTexturePart> BeetleRectangleParts(const FVram& Vram, const FTextureRegion& Region, EVramUploadKind Kind)
	{
		std::vector<FBeetleTexturePart> Parts;
		const FTexturePage Page = TextureViewPage(Region.View);
		const int32 Wide = Region.PictureTexelsWide();
		const int32 High = Region.PictureTexelsHigh();
		if (Page.Y >= FVram::Height || Wide <= 0 || High <= 0)
		{
			return Parts;
		}
		const int32 Per = TexelsInUnit(Page.Depth);
		std::array<uint16, 256> Colors{};
		const std::span<const uint16> Clut = ReadTextureViewClut(Vram, Region.View, Colors);
		const uint32 Palette = Clut.empty() ? 0 : Crc32OfUnits(Clut);
		struct FTrim
		{
			int32 Left, Right, Top, Bottom;
		};
		std::vector<FTrim> Trims;
		for (const int32 Top : {0, 1})
		{
			for (const int32 Bottom : {0, 1})
			{
				for (const int32 Left : {0, 1})
				{
					for (const int32 Right : {0, 1})
					{
						Trims.push_back({Left, Right, Top, Bottom});
					}
				}
			}
		}
		// The whole picture first, then the larger rectangles before the smaller, in a fixed order.
		std::stable_sort(Trims.begin(), Trims.end(), [Wide, High](const FTrim& A, const FTrim& B)
		{
			return (Wide - A.Left - A.Right) * (High - A.Top - A.Bottom) > (Wide - B.Left - B.Right) * (High - B.Top - B.Bottom);
		});
		std::vector<uint16> Units;
		// First the rectangle as the pack's sprite pieces are named (xenogears-hd's npc_rects.py): the units from the
		// piece's first texel's up to the one past its last texel but one, its rows whole.
		{
			const int32 FirstUnit = Region.PictureFirstU() / Per;
			const int32 Units4 = (Region.PictureFirstU() + Wide + 1) / Per - FirstUnit;
			if (Per == 4 && Units4 > 0 && Page.Y + Region.PictureFirstV() + High - 1 < FVram::Height)
			{
				for (int32 Row = 0; Row < High; ++Row)
				{
					for (int32 Unit = 0; Unit < Units4; ++Unit)
					{
						Units.push_back(Vram.At(Page.X + FirstUnit + Unit, Page.Y + Region.PictureFirstV() + Row));
					}
				}
				FBeetleTexturePart Found;
				Found.Upload = Crc32OfUnits(Units);
				Found.Palette = Palette;
				Found.ReducedPalette = Palette;
				Found.UploadUnitsWide = Units4;
				Found.UploadUnitsHigh = High;
				Found.FromU = Region.PictureFirstU() - FirstUnit * Per;
				Found.Width = std::min(Wide, Units4 * Per - Found.FromU);
				Found.Height = High;
				Found.Kind = Kind;
				Parts.push_back(Found);
			}
		}
		for (const FTrim& Trim : Trims)
		{
			const int32 First = Region.PictureFirstU() + Trim.Left;
			const int32 Last = Region.PictureFirstU() + Wide - 1 - Trim.Right;
			const int32 Top = Region.PictureFirstV() + Trim.Top;
			const int32 Bottom = Region.PictureFirstV() + High - 1 - Trim.Bottom;
			if (Last < First || Bottom < Top || Page.Y + Bottom >= FVram::Height)
			{
				continue;
			}
			const int32 FirstUnit = First / Per;
			const int32 LastUnit = Last / Per;
			Units.clear();
			for (int32 Row = Top; Row <= Bottom; ++Row)
			{
				for (int32 Unit = FirstUnit; Unit <= LastUnit; ++Unit)
				{
					Units.push_back(Vram.At(Page.X + Unit, Page.Y + Row));
				}
			}
			FBeetleTexturePart Found;
			Found.Upload = Crc32OfUnits(Units);
			Found.Palette = Palette;
			Found.ReducedPalette = Palette;
			Found.UploadUnitsWide = LastUnit - FirstUnit + 1;
			Found.UploadUnitsHigh = Bottom - Top + 1;
			Found.FromU = First - FirstUnit * Per;
			Found.FromV = 0;
			Found.U = Trim.Left;
			Found.V = Trim.Top;
			Found.Width = Last - First + 1;
			Found.Height = Bottom - Top + 1;
			Found.Kind = Kind;
			Parts.push_back(Found);
		}
		return Parts;
	}
}
