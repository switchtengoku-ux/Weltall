#include "Support/TestFolder.h"
#include "Textures/TexturePackChoices.h"

#include <catch_amalgamated.hpp>

#include <string>
#include <vector>

using namespace Weltall;

TEST_CASE("A file's pack is the folder or zip at the top of the textures folder", "[textures]")
{
	CHECK(TexturePackOf("Perfect ART Works-texture-replacements/abc.png") == "Perfect ART Works-texture-replacements");
	CHECK(TexturePackOf("XenogearsHD_pack.zip/xhd_frames/index.txt") == "XenogearsHD_pack");
	CHECK(TexturePackOf("Pack.ZIP/a.png") == "Pack");
	CHECK(TexturePackOf("village/door-0123456789abcdef.png") == "village");
	CHECK(TexturePackOf("0123456789abcdef.png").empty());
	CHECK(TexturePackOf(".zip/a.png") == ".zip");
}

TEST_CASE("Pack names are kept on one line, separated by bars", "[textures]")
{
	const std::vector<std::string> Names = ReadPackNames(" XenogearsHD_pack |Perfect ART Works-texture-replacements|| ");
	CHECK(Names == std::vector<std::string>{"XenogearsHD_pack", "Perfect ART Works-texture-replacements"});
	CHECK(WritePackNames(Names) == "XenogearsHD_pack | Perfect ART Works-texture-replacements");
	CHECK(ReadPackNames("").empty());
	CHECK(HasPackName(Names, "xenogearshd_PACK"));
	CHECK_FALSE(HasPackName(Names, "Xenogears"));
}

TEST_CASE("A pack is switched off and back on by its name", "[textures]")
{
	std::vector<std::string> Off = SwitchPackName({"A"}, "B");
	CHECK(Off == std::vector<std::string>{"A", "B"});
	Off = SwitchPackName(Off, "a");
	CHECK(Off == std::vector<std::string>{"B"});
}

TEST_CASE("Packs stand in the player's order, the unlisted ones after as they came, and move one place at a time", "[textures]")
{
	const std::vector<std::string> Order{"XenogearsHD_pack", "b"};
	CHECK(PackRank(Order, "xenogearshd_pack") == 0);
	CHECK(PackRank(Order, "B") == 1);
	CHECK(PackRank(Order, "a") == 2);
	CHECK(PackRank({}, "a") == 0);
	const std::vector<std::string> ByName{"a", "b", "c", "XenogearsHD_pack"};
	const std::vector<std::string> Ranked = RankedPacks(ByName, Order);
	CHECK(Ranked == std::vector<std::string>{"XenogearsHD_pack", "b", "a", "c"});
	CHECK(RankedPacks(ByName, {}) == ByName);
	CHECK(MovePackName(Ranked, "a", -1) == std::vector<std::string>{"XenogearsHD_pack", "a", "b", "c"});
	CHECK(MovePackName(Ranked, "B", 1) == std::vector<std::string>{"XenogearsHD_pack", "a", "b", "c"});
	// At an end, or not listed: no change.
	CHECK(MovePackName(Ranked, "XenogearsHD_pack", -1) == Ranked);
	CHECK(MovePackName(Ranked, "c", 1) == Ranked);
	CHECK(MovePackName(Ranked, "missing", 1) == Ranked);
}

TEST_CASE("The packs of a textures folder are its folders and zips, the originals left out", "[textures]")
{
	const Testing::FTestFolder Folder("WeltallTexturePacksIn");
	Folder.Put("zeta pack/a.png", "x");
	Folder.Put("Alpha-texture-replacements/b.png", "x");
	Folder.Put("original/field/c.png", "x");
	Folder.Put(".hidden/d.png", "x");
	Folder.Put("XenogearsHD_pack.zip.link", "x");
	Folder.Put("Small.zip", "x");
	Folder.Put("Small/e.png", "x");
	Folder.Put("0123456789abcdef.png", "x");
	CHECK(TexturePacksIn(Folder.Path) == std::vector<std::string>{"Alpha-texture-replacements", "Small", "XenogearsHD_pack", "zeta pack"});
	CHECK(TexturePacksIn(Folder.Path / "missing").empty());
}
