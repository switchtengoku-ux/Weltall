#include "Display/HdFont.h"
#include "Display/HdPanels.h"
#include "FakeDisplayDevice.h"
#include "Graphics/Png.h"
#include "Host/GameContent.h"
#include "Support/TestFolder.h"

#include <catch_amalgamated.hpp>

#include <string>

using namespace Weltall;

// The HD panels: their font, its atlas given to the device, and the text laid out as quads.
namespace
{
	/** A font of two faces, 100 pixels a size, with a few glyphs 50 wide each, over an atlas Width x Height. */
	std::string SmallFontText(int32 Width = 512, int32 Height = 256)
	{
		std::string Text = "# test\natlas\t" + std::to_string(Width) + "\t" + std::to_string(Height) + "\nface\t0\t100\t80\t20\nface\t1\t100\t80\t20\n";
		for (const int32 Face : {0, 1})
		{
			for (const char Character : std::string(" ABCWeltalHDpne"))
			{
				const bool bSpace = Character == ' ';
				Text += "glyph\t" + std::to_string(Face) + "\t" + std::to_string(static_cast<int32>(Character)) + (bSpace ? "\t0\t0\t0\t0\t0\t0\t25\n" : "\t10\t10\t40\t60\t5\t-60\t50\n");
			}
		}
		return Text;
	}

	FHdFont SmallFont()
	{
		TResult<FHdFont> Font = FHdFont::Read(SmallFontText());
		REQUIRE(Font);
		return std::move(Font).Value();
	}
}

TEST_CASE("The HD font reads its atlas, faces and glyphs and measures text", "[Display]")
{
	const FHdFont Font = SmallFont();
	CHECK(Font.AtlasWidth() == 512);
	CHECK(Font.AtlasHeight() == 256);
	REQUIRE(Font.Glyph(0, 'A') != nullptr);
	CHECK(Font.Glyph(0, 'A')->Advance == 50.0f);
	CHECK(Font.Glyph(2, 'A') == nullptr);
	// Drawn 50 pixels high, half the face's size: 25 a glyph, nothing for one it does not have.
	CHECK(Font.Measure(0, 50.0f, "AB") == 50.0f);
	CHECK(Font.Measure(0, 50.0f, "A\xC3\x89") == 25.0f);
}

TEST_CASE("The HD font refuses a line it cannot read", "[Display]")
{
	CHECK_FALSE(FHdFont::Read("atlas\t512\t256\nface\t0\t100\t80\t20\nglyph\t0\tx\t0\t0\t0\t0\t0\t0\t1\n"));
	CHECK_FALSE(FHdFont::Read("atlas\t512\t256\n"));
	CHECK_FALSE(FHdFont::Read("unknown\t1\n"));
}

TEST_CASE("The HD font lays text out as glyph quads on its baseline, spaces taking room but no quad", "[Display]")
{
	const FHdFont Font = SmallFont();
	std::vector<FDisplayHdQuad> Quads;
	Font.AddText(Quads, 0, 50.0f, 100.0f, 200.0f, "A B", {1.0f, 1.0f, 1.0f, 1.0f});
	REQUIRE(Quads.size() == 2);
	// Half the face's size: left 2.5 from the pen, 30 above the baseline, 20 x 30, the next pen 25 + 12.5 on.
	CHECK(Quads[0].Rect == std::array<float, 4>{102.5f, 170.0f, 122.5f, 200.0f});
	CHECK(Quads[1].Rect[0] == 102.5f + 37.5f);
	CHECK(Quads[0].Uv == std::array<float, 4>{10.0f / 512.0f, 10.0f / 256.0f, 50.0f / 512.0f, 70.0f / 256.0f});
	CHECK(Quads[0].Shape[2] == static_cast<float>(EDisplayHdShape::Glyph));
	Quads.clear();
	Font.AddText(Quads, 5, 50.0f, 0.0f, 0.0f, "A", {1.0f, 1.0f, 1.0f, 1.0f});
	CHECK(Quads.empty());
}

TEST_CASE("The HD panels read their font from the port's content and give its coverage to the device as an atlas", "[Display]")
{
	const Testing::FTestFolder Folder("WeltallHdPanelsFont");
	Testing::FFakeDisplayDevice Device;
	FHdPanels Panels(Device);
	const FContentFolder Content(Folder.Path);
	// Nothing there: no font, an error, and no atlas asked for.
	CHECK(Panels.UseFont(Content).has_value());
	CHECK(Panels.Font() == nullptr);
	CHECK(Device.HdAtlas == nullptr);

	// A 4 x 2 atlas whose alpha counts up.
	Folder.Put(FHdPanels::FontText, SmallFontText(4, 2));
	std::vector<uint8> Rgba(4 * 2 * 4, 255);
	for (std::size_t Texel = 0; Texel < 8; ++Texel)
	{
		Rgba[Texel * 4 + 3] = static_cast<uint8>(Texel * 10);
	}
	const std::vector<uint8> Png = WritePng(Rgba, 4, 2);
	Folder.Put(FHdPanels::FontPicture, std::string(Png.begin(), Png.end()));
	CHECK_FALSE(Panels.UseFont(Content).has_value());
	REQUIRE(Panels.Font() != nullptr);
	REQUIRE(Device.HdAtlas != nullptr);
	CHECK(Panels.Atlas() == std::static_pointer_cast<IDisplayHdAtlas>(Device.HdAtlas));
	CHECK(Device.HdAtlas->Width == 4);
	CHECK(Device.HdAtlas->Height == 2);
	CHECK(Device.HdAtlas->Coverage == std::vector<uint8>{0, 10, 20, 30, 40, 50, 60, 70});

	// A picture of another size than the text's: refused, and the font let go.
	Folder.Put(FHdPanels::FontText, SmallFontText(8, 8));
	CHECK(Panels.UseFont(Content).has_value());
	CHECK(Panels.Font() == nullptr);
	CHECK(Panels.Atlas() == nullptr);
}
