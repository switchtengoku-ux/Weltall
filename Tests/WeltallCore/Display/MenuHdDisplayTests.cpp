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

// Going into a command and back, the panels slide in HD over the command's own screen, which stays the game's: the game's panels
// and gold are never drawn (its play time stays, as some commands' screens keep it).
TEST_CASE("The menu's display slides the HD panels over a command's screen going into it and back", "[Display][Menu][Content]")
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
	struct FSeen
	{
		bool bPanel = false;
		bool bGamePanels = false;
		bool bOtherPieces = false;
		bool bArc = false;
		std::string Why;
	};
	const auto Step = [&](FPadState Pad)
	{
		REQUIRE(Menu.Frame(Pad));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		FDisplayFrame Frame;
		Display.Capture(Options, nullptr, 1.0f, Hd, Frame);
		FSeen Seen;
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			if (std::holds_alternative<FDisplayHdPanel>(Layer))
			{
				Seen.bPanel = true;
			}
			else if (const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer))
			{
				for (const FDrawPrimitive& Primitive : Part->List->Latest.Primitives)
				{
					if ((Primitive.BlendKey >= FMenuRootView::FirstPanelKey && Primitive.BlendKey < FMenuRootView::PanelKeyEnd) ||
						(Primitive.BlendKey >= FMenuRootView::FirstGoldKey && Primitive.BlendKey < FMenuRootView::GoldKeyEnd))
					{
						Seen.bGamePanels = true;
						const FMenuRootView& Now = Menu.Menu().Snapshot().Root;
						Seen.Why = "key " + std::to_string(Primitive.BlendKey) + " shown " + std::to_string(Now.bShown) + " first " + std::to_string(Now.bFirstScreen) +
							" gold " + std::to_string(Now.bResourcesShown) + " frame " + std::to_string(Menu.Menu().Snapshot().Number);
					}
					else if (Primitive.BlendKey >= FMenuRootView::FirstArcKey && Primitive.BlendKey < FMenuRootView::ArcKeyEnd)
					{
						Seen.bArc = true;
					}
					else if (Primitive.BlendKey != FMenuRootView::BackdropKey)
					{
						Seen.bOtherPieces = true;
					}
				}
			}
		}
		// Never the game's panels or gold while the HD menus are on.
		INFO(Seen.Why);
		CHECK_FALSE(Seen.bGamePanels);
		return Seen;
	};
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Step({});
	}
	// Down to Items.
	constexpr int32 ItemsCommand = 4;
	for (int32 Tries = 0; Tries < 40 && Menu.Menu().Snapshot().Root.Command != ItemsCommand; ++Tries)
	{
		Step(Tries % 4 == 0 ? FPadState{FPadState::Bit(EPadButton::Down)} : FPadState{});
	}
	REQUIRE(Menu.Menu().Snapshot().Root.Command == ItemsCommand);

	// Into Items: the HD panels slide out over its screen, which shows.
	Step(FPadState{FPadState::Bit(EPadButton::Cross)});
	bool bLeaving = false;
	bool bScreenShown = false;
	float In = 1.0f;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		const FSeen Seen = Step({});
		const FMenuRootView& Root = Menu.Menu().Snapshot().Root;
		if (Root.bShown && !Root.bFirstScreen)
		{
			bLeaving = true;
			CHECK(Seen.bPanel);
			// The game's arc stays out while the HD commands slide away over where it stands.
			CHECK_FALSE(Seen.bArc);
			const FMenuHdMotion Motion = Display.HdMotion(1.0f);
			CHECK(Motion.PanelsIn[0] <= In);
			CHECK(Motion.Away == 1.0f - Motion.PanelsIn[0]);
			In = Motion.PanelsIn[0];
			bScreenShown = bScreenShown || Seen.bOtherPieces;
		}
	}
	CHECK(bLeaving);
	CHECK(bScreenShown);
	CHECK(In < 0.2f);
	CHECK_FALSE(Menu.Menu().Snapshot().Root.bShown);

	// Back: they slide in again, and the first screen is whole.
	bool bReturning = false;
	In = 0.0f;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Step(Frame < 2 ? FPadState{FPadState::Bit(EPadButton::Circle)} : FPadState{});
		const FMenuRootView& Root = Menu.Menu().Snapshot().Root;
		if (Root.bShown && !Root.bFirstScreen)
		{
			bReturning = true;
			const FMenuHdMotion Motion = Display.HdMotion(1.0f);
			CHECK(Motion.PanelsIn[0] >= In);
			In = Motion.PanelsIn[0];
		}
	}
	CHECK(bReturning);
	CHECK(Menu.Menu().Snapshot().Root.bFirstScreen);
	CHECK(Menu.Menu().Snapshot().Root.bShown);
	CHECK(Display.HdMotion(1.0f).PanelsIn[0] == 1.0f);
	CHECK(Display.HdMotion(1.0f).Fade == 1.0f);
	CHECK(Display.HdMotion(1.0f).Away == 0.0f);
}
