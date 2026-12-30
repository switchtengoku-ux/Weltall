#include "Display/DisplayFrame.h"
#include "Display/HdPanels.h"
#include "Display/MenuDisplay.h"
#include "FakeDisplayDevice.h"
#include "Host/GameContent.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuPlay.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <filesystem>
#include <variant>

using namespace Weltall;

// The menu's display draws the Normal Menu's first screen in HD where the player asks, with the port's own font.
TEST_CASE("The menu's display draws the first screen as an HD panel with the members' portraits, only with the HD menus on", "[Display][Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	Testing::FFakeDisplayDevice Device;
	FHdPanels Hd(Device);
	// The font the port carries in its content.
	const FContentFolder Content(std::filesystem::path(WELTALL_EXAMPLES_DIR).parent_path());
	REQUIRE_FALSE(Hd.UseFont(Content).has_value());
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::Normal, 0, false}, nullptr);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	FMenuDisplay Display(Device);
	FFieldRenderOptions Options;
	Options.bHdMenus = true;
	const auto Captured = [&]()
	{
		FDisplayFrame Frame;
		Display.Capture(Options, nullptr, 1.0f, Hd, Frame);
		return Frame;
	};
	const auto PanelOf = [](const FDisplayFrame& Frame) -> const FDisplayHdPanel*
	{
		return Frame.Layers.empty() ? nullptr : std::get_if<FDisplayHdPanel>(&Frame.Layers.back());
	};
	// Of the game's own menu, only its shading of the world: nothing else of its list is drawn.
	const auto OnlyBackdrop = [](const FDisplayFrame& Frame)
	{
		bool bBackdrop = false;
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			if (const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer))
			{
				for (const FDrawPrimitive& Primitive : Part->List->Latest.Primitives)
				{
					if (Primitive.BlendKey != FMenuRootView::BackdropKey)
					{
						return false;
					}
				}
				bBackdrop = true;
			}
		}
		return bBackdrop;
	};
	REQUIRE(Menu.Frame({}));
	REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
	// Opening, the game's own menu is left out but its shading, and no panel is shown until the game draws Fei's portrait:
	// then the whole HD screen at once, the portrait in it.
	CHECK(Display.ShowsHdRoot(Options, Hd));
	CHECK(OnlyBackdrop(Captured()));
	CHECK(PanelOf(Captured()) == nullptr);
	bool bShownAtOnce = false;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		const FDisplayFrame Opening = Captured();
		CHECK(OnlyBackdrop(Opening));
		const FDisplayHdPanel* First = PanelOf(Opening);
		if (First != nullptr && !bShownAtOnce)
		{
			bShownAtOnce = true;
			REQUIRE(First->Pictures.size() == 3);
			CHECK_FALSE(First->Pictures[0].List->Latest.Primitives.empty());
		}
	}
	CHECK(bShownAtOnce);
	const FDisplayFrame Shown = Captured();
	const FDisplayHdPanel* Panel = PanelOf(Shown);
	REQUIRE(Panel != nullptr);
	REQUIRE(Panel->Scene != nullptr);
	CHECK(Panel->Atlas == Hd.Atlas());
	REQUIRE(Panel->Pictures.size() == 3);
	// Fei's portrait, taken from the game's list.
	REQUIRE(Panel->Pictures[0].List != nullptr);
	CHECK_FALSE(Panel->Pictures[0].List->Latest.Primitives.empty());
	CHECK(Panel->Pictures[0].Bounds.Width > 0.0f);
	CHECK(OnlyBackdrop(Shown));
	FDisplayHdLaid Laid;
	Panel->Scene->Lay(1920.0f, 1080.0f, Laid);
	CHECK(Laid.UnderPictures > 0);
	CHECK(Laid.Quads.size() > Laid.UnderPictures);
	REQUIRE(Laid.Places.size() == 3);
	CHECK(Laid.Places[0].has_value());

	// Cancelled, the HD screen goes at once as it closes, and the game's menu stays left out but its shading.
	bool bClosed = false;
	for (int32 Frame = 0; Frame < 40; ++Frame)
	{
		REQUIRE(Menu.Frame(Frame < 2 ? FPadState{FPadState::Bit(EPadButton::Circle)} : FPadState{}));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		if (!Menu.Menu().Snapshot().Root.bClosing)
		{
			continue;
		}
		bClosed = true;
		const FDisplayFrame Closing = Captured();
		CHECK(PanelOf(Closing) == nullptr);
		CHECK(OnlyBackdrop(Closing));
	}
	CHECK(bClosed);

	// The HD menus off: the game's own menu.
	Options.bHdMenus = false;
	const FDisplayFrame Game = Captured();
	REQUIRE_FALSE(Game.Layers.empty());
	CHECK(std::holds_alternative<FDisplayListPart>(Game.Layers.back()));
}
