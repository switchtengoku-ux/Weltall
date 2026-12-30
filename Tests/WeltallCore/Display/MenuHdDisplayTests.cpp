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
	// Still: the screen all at once (the motion has its own case).
	Options.bHdMenuMotion = false;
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

// Moving, the HD first screen follows the game's opening and closing: its commands revealed, then its panels sliding in with their
// portraits, then gold and time; the cursor's band glides between two commands.
TEST_CASE("The menu's display moves the HD first screen as the game moves its own", "[Display][Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	Testing::FFakeDisplayDevice Device;
	FHdPanels Hd(Device);
	const FContentFolder Content(std::filesystem::path(WELTALL_EXAMPLES_DIR).parent_path());
	REQUIRE_FALSE(Hd.UseFont(Content).has_value());
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::Normal, 0, false}, nullptr);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	FMenuDisplay Display(Device);
	FFieldRenderOptions Options;
	Options.bHdMenus = true;
	REQUIRE(Options.bHdMenuMotion);
	const auto PanelOf = [&](float Alpha) -> std::optional<FDisplayHdLaid>
	{
		FDisplayFrame Frame;
		Display.Capture(Options, nullptr, Alpha, Hd, Frame);
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			if (const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer))
			{
				for (const FDrawPrimitive& Primitive : Part->List->Latest.Primitives)
				{
					CHECK(Primitive.BlendKey == FMenuRootView::BackdropKey);
				}
			}
		}
		const FDisplayHdPanel* Panel = Frame.Layers.empty() ? nullptr : std::get_if<FDisplayHdPanel>(&Frame.Layers.back());
		if (Panel == nullptr)
		{
			return std::nullopt;
		}
		FDisplayHdLaid Laid;
		Panel->Scene->Lay(1920.0f, 1080.0f, Laid);
		return Laid;
	};

	// The opening's first frame: the screen is there, its commands coming, no panel in yet.
	REQUIRE(Menu.Frame({}));
	REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
	REQUIRE(Menu.Menu().Snapshot().Root.bOpening);
	{
		const std::optional<FDisplayHdLaid> First = PanelOf(1.0f);
		REQUIRE(First.has_value());
		REQUIRE(First->Places.size() == 3);
		CHECK_FALSE(First->Places[0].has_value());
		CHECK(Display.HdMotion(1.0f).Commands < static_cast<float>(FMenuRootView::CommandCount));
	}
	// The commands revealed one after another, then Fei's panel sliding in from the right, its portrait in it.
	float Commands = 0.0f;
	float In = 0.0f;
	bool bSliding = false;
	std::optional<float> SlidingX;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		const FMenuHdMotion Motion = Display.HdMotion(1.0f);
		CHECK(Motion.Commands >= Commands);
		CHECK(Motion.PanelsIn[0] >= In);
		if (Motion.PanelsIn[0] > 0.0f)
		{
			CHECK(Motion.Commands == static_cast<float>(FMenuRootView::CommandCount));
		}
		Commands = Motion.Commands;
		In = Motion.PanelsIn[0];
		const std::optional<FDisplayHdLaid> Laid = PanelOf(1.0f);
		REQUIRE(Laid.has_value());
		if (In > 0.0f && In < 1.0f && !bSliding)
		{
			bSliding = true;
			REQUIRE(Laid->Places[0].has_value());
			SlidingX = Laid->Places[0]->X;
		}
	}
	CHECK(bSliding);
	CHECK(In == 1.0f);
	CHECK_FALSE(Menu.Menu().Snapshot().Root.bOpening);
	{
		const std::optional<FDisplayHdLaid> Still = PanelOf(1.0f);
		REQUIRE(Still.has_value());
		REQUIRE(Still->Places[0].has_value());
		REQUIRE(SlidingX.has_value());
		CHECK(*SlidingX > Still->Places[0]->X);
		CHECK(Display.HdMotion(1.0f).Resources == 1.0f);
	}

	// Down: the band sets out for the next command and is between the two on the way.
	const int32 Before = Menu.Menu().Snapshot().Root.Command;
	REQUIRE(Menu.Frame(FPadState{FPadState::Bit(EPadButton::Down)}));
	REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
	for (int32 Frame = 0; Frame < 8 && Menu.Menu().Snapshot().Root.Command == Before; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
	}
	const int32 After = Menu.Menu().Snapshot().Root.Command;
	REQUIRE(After != Before);
	const float Band = Display.HdMotion(0.5f).Band;
	CHECK(Band != static_cast<float>(After));
	CHECK(std::abs(Band - static_cast<float>(Before)) <= 1.5f);
	for (int32 Frame = 0; Frame < 8; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
	}
	CHECK(Display.HdMotion(1.0f).Band == static_cast<float>(After));

	// Cancelled: the panels slide out with the game's and the rest fades with them, the screen there to the end.
	bool bClosing = false;
	float Out = 1.0f;
	for (int32 Frame = 0; Frame < 40; ++Frame)
	{
		REQUIRE(Menu.Frame(Frame < 2 ? FPadState{FPadState::Bit(EPadButton::Circle)} : FPadState{}));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		if (!Menu.Menu().Snapshot().Root.bClosing)
		{
			continue;
		}
		bClosing = true;
		const FMenuHdMotion Motion = Display.HdMotion(1.0f);
		CHECK(Motion.PanelsIn[0] <= Out);
		CHECK(Motion.Fade == Motion.PanelsIn[0]);
		Out = Motion.PanelsIn[0];
		CHECK(PanelOf(1.0f).has_value());
	}
	CHECK(bClosing);
	CHECK(Out < 0.2f);
}
