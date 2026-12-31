#include "Menu/MenuHdScene.h"
#include "Menu/MenuPlay.h"
#include "Presentation/DrawList.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"

#include <catch_amalgamated.hpp>

#include <cmath>

using namespace Weltall;

// The Normal Menu's first screen drawn in HD: its numbers, its layout over any picture area, and the game's portraits in it.
namespace
{
	/** A font of two faces, 100 pixels a size, with a few glyphs 50 wide each. */
	FHdFont SmallFont()
	{
		std::string Text = "# test\natlas\t512\t256\nface\t0\t100\t80\t20\nface\t1\t100\t80\t20\n";
		for (const int32 Face : {0, 1})
		{
			for (const char Character : std::string("0123456789 /:,GabcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"))
			{
				const bool bSpace = Character == ' ';
				Text += "glyph\t" + std::to_string(Face) + "\t" + std::to_string(static_cast<int32>(Character)) + (bSpace ? "\t0\t0\t0\t0\t0\t0\t25\n" : "\t10\t10\t40\t60\t5\t-60\t50\n");
			}
		}
		TResult<FHdFont> Font = FHdFont::Read(Text);
		REQUIRE(Font);
		return std::move(Font).Value();
	}

	FMenuRootView FullParty()
	{
		FMenuRootView Root;
		Root.bShown = true;
		Root.Command = 6;
		Root.Gold = 82551;
		Root.PlayTime = 110540u * 60u;
		const char* Names[3] = {"Citan", "Billy", "Elly"};
		for (std::size_t Slot = 0; Slot < 3; ++Slot)
		{
			FMenuRootView::FMember& Member = Root.Members[Slot];
			Member.Character = static_cast<uint8>(Slot + 2);
			Member.Name = Names[Slot];
			Member.Level = 43;
			Member.Hp = 228;
			Member.MaxHp = 282;
			Member.Ep = 35;
			Member.MaxEp = 50;
			Member.ExpToNext = 24595;
		}
		return Root;
	}

	bool AllFinite(const std::vector<FDisplayHdQuad>& Quads)
	{
		for (const FDisplayHdQuad& Quad : Quads)
		{
			for (const std::array<float, 4>* Field : {&Quad.Rect, &Quad.Uv, &Quad.Color0, &Quad.Color1, &Quad.BorderColor, &Quad.Shape})
			{
				for (const float Value : *Field)
				{
					if (!std::isfinite(Value))
					{
						return false;
					}
				}
			}
		}
		return true;
	}

	bool InsideOutput(const std::vector<FDisplayHdQuad>& Quads, float Width, float Height)
	{
		for (const FDisplayHdQuad& Quad : Quads)
		{
			if (Quad.Rect[0] < -20.0f || Quad.Rect[1] < -20.0f || Quad.Rect[2] > Width + 20.0f || Quad.Rect[3] > Height + 20.0f)
			{
				return false;
			}
		}
		return true;
	}
}

TEST_CASE("The HD menus write numbers and the play time as the menu shows them", "[Menu]")
{
	CHECK(MenuHdNumber(82551, false) == "82,551");
	CHECK(MenuHdNumber(82551, true) == "82 551");
	CHECK(MenuHdNumber(999, true) == "999");
	CHECK(MenuHdNumber(0, false) == "0");
	CHECK(MenuHdNumber(1234567, false) == "1,234,567");
	CHECK(MenuHdPlayTime(110540u * 60u) == "030:42:20");
	CHECK(MenuHdPlayTime(0) == "000:00:00");
	CHECK(MenuHdPlayTime(1000u * 3600u * 60u) == "999:00:00");
	CHECK(MenuHdCommandLabel(7, false) == "Options");
	CHECK(MenuHdCommandLabel(6, true) == "\xC3\x89tat");
	CHECK(MenuHdCommandLabel(0, false) == "Exit");
	CHECK(MenuHdCommandLabel(8, false).empty());
}

TEST_CASE("The HD first screen lays out its commands, panels and portraits inside the output", "[Menu]")
{
	const FHdFont Font = SmallFont();
	const FMenuRootView Root = FullParty();
	for (const auto& [Width, Height] : {std::pair{1280.0f, 720.0f}, std::pair{1920.0f, 1080.0f}, std::pair{3440.0f, 1440.0f}, std::pair{1024.0f, 768.0f}})
	{
		FMenuHdScene Scene;
		BuildMenuHdScene(Root, Font, Width, Height, Scene);
		CHECK_FALSE(Scene.Back.empty());
		CHECK_FALSE(Scene.Front.empty());
		CHECK(AllFinite(Scene.Back));
		CHECK(AllFinite(Scene.Front));
		CHECK(InsideOutput(Scene.Back, Width, Height));
		CHECK(InsideOutput(Scene.Front, Width, Height));
		for (const std::optional<FDisplayHdRect>& Portrait : Scene.Portraits)
		{
			REQUIRE(Portrait.has_value());
			// Square, inside the output.
			CHECK(std::abs(Portrait->Width - Portrait->Height) < 0.01f);
			CHECK(Portrait->X >= 0.0f);
			CHECK(Portrait->X + Portrait->Width <= Width);
			CHECK(Portrait->Y + Portrait->Height <= Height);
		}
	}
}

TEST_CASE("The HD first screen leaves out empty slots and draws empty maxima without dividing by zero", "[Menu]")
{
	const FHdFont Font = SmallFont();
	FMenuRootView Root = FullParty();
	Root.Members[1] = {};
	Root.Members[2].MaxHp = 0;
	Root.Members[2].Hp = 0;
	Root.Members[2].MaxEp = 0;
	FMenuHdScene Scene;
	BuildMenuHdScene(Root, Font, 1920.0f, 1080.0f, Scene);
	CHECK(Scene.Portraits[0].has_value());
	CHECK_FALSE(Scene.Portraits[1].has_value());
	CHECK(Scene.Portraits[2].has_value());
	CHECK(AllFinite(Scene.Back));
	CHECK(AllFinite(Scene.Front));
}

TEST_CASE("The HD first screen draws nothing while the menu is not on it", "[Menu]")
{
	const FHdFont Font = SmallFont();
	FMenuRootView Root = FullParty();
	Root.bShown = false;
	FMenuHdScene Scene;
	BuildMenuHdScene(Root, Font, 1920.0f, 1080.0f, Scene);
	CHECK(Scene.Back.empty());
	CHECK(Scene.Front.empty());
	CHECK_FALSE(Scene.Portraits[0].has_value());
}

TEST_CASE("The HD first screen is laid out as a panel: its panels under the portraits, its words over them", "[Menu][Display]")
{
	const FMenuRootView Root = FullParty();
	const FMenuHdRootScene Panel(Root, std::make_shared<const FHdFont>(SmallFont()));
	FDisplayHdLaid Laid;
	Panel.Lay(1920.0f, 1080.0f, Laid);
	FMenuHdScene Scene;
	BuildMenuHdScene(Root, SmallFont(), 1920.0f, 1080.0f, Scene);
	CHECK(Laid.UnderPictures == Scene.Back.size());
	CHECK(Laid.Quads.size() == Scene.Back.size() + Scene.Front.size());
	REQUIRE(Laid.Places.size() == 3);
	CHECK(Laid.Places[1].has_value());
	// Half faded in: every colour halved, premultiplied.
	FDisplayHdLaid Faded;
	FMenuHdRootScene(Root, std::make_shared<const FHdFont>(SmallFont()), 0.5f).Lay(1920.0f, 1080.0f, Faded);
	REQUIRE(Faded.Quads.size() == Laid.Quads.size());
	CHECK(Faded.Quads[0].Color0[3] == Catch::Approx(Laid.Quads[0].Color0[3] * 0.5f));
	CHECK(Faded.Quads[0].BorderColor[0] == Catch::Approx(Laid.Quads[0].BorderColor[0] * 0.5f));
	// Without a font, nothing.
	FMenuHdRootScene(Root, nullptr).Lay(1920.0f, 1080.0f, Laid);
	CHECK(Laid.Quads.empty());
	CHECK(Laid.Places.empty());
}

TEST_CASE("A picture the game drew is fitted into its HD place, keeping its shape, centred and standing on the place's bottom", "[Display]")
{
	FDrawList Portrait;
	FDrawPrimitive& Piece = Portrait.Primitives.emplace_back();
	Piece.CornerCount = 4;
	Piece.Corners[0].X = 200.0f;
	Piece.Corners[0].Y = 20.0f;
	Piece.Corners[3].X = 248.0f;
	Piece.Corners[3].Y = 84.0f;
	Piece.Corners[1] = Piece.Corners[0];
	Piece.Corners[2] = Piece.Corners[3];
	const std::optional<FDisplayHdRect> Bounds = HdPictureBounds(Portrait);
	REQUIRE(Bounds.has_value());
	CHECK(Bounds->X == 200.0f);
	CHECK(Bounds->Y == 20.0f);
	CHECK(Bounds->Width == 48.0f);
	CHECK(Bounds->Height == 64.0f);
	// A place 200 x 200: 3.125 pixels a screen pixel, 150 wide, 25 in from each side.
	const std::optional<FDisplayHdRect> Screen = HdPictureScreenRect({1000.0f, 100.0f, 200.0f, 200.0f}, *Bounds, 320.0f, 224.0f);
	REQUIRE(Screen.has_value());
	CHECK(Screen->Width == Catch::Approx(1000.0f));
	CHECK(Screen->Height == Catch::Approx(700.0f));
	CHECK(Screen->X + 200.0f * 3.125f == Catch::Approx(1025.0f));
	CHECK(Screen->Y + 20.0f * 3.125f == Catch::Approx(100.0f));
	CHECK_FALSE(HdPictureBounds(FDrawList{}).has_value());
	CHECK_FALSE(HdPictureScreenRect({0.0f, 0.0f, 0.0f, 10.0f}, *Bounds, 320.0f, 224.0f).has_value());
}

TEST_CASE("The Normal Menu shows its first screen to an HD display as it opens and while it waits on its commands", "[Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::Normal, 0, false}, nullptr);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	REQUIRE(Menu.Frame({}));
	// Opening: shown, its members already, as the game's panels slide in.
	CHECK(Menu.Menu().Snapshot().Root.bShown);
	CHECK(Menu.Menu().Snapshot().Root.bOpening);
	CHECK(Menu.Menu().Snapshot().Root.Members[0].Character == 0);
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
	}
	const FMenuRootView& Root = Menu.Menu().Snapshot().Root;
	REQUIRE(Root.bShown);
	CHECK_FALSE(Root.bOpening);
	CHECK(Root.Members[0].Character == 0);
	CHECK(Root.Members[0].Name == "Fei");
	CHECK(Root.Members[0].MaxHp > 0);
	// The commands' names are the game's own, as its arc shows them, and the HD screen shows them.
	const std::array<std::string_view, FMenuRootView::CommandCount> GameLabels{"Exit", "File", "Gear", "Ability", "Item", "Equipment", "Status", "Options"};
	for (int32 Index = 0; Index < FMenuRootView::CommandCount; ++Index)
	{
		INFO("command " << Index);
		CHECK(Root.Labels[static_cast<std::size_t>(Index)] == GameLabels[static_cast<std::size_t>(Index)]);
		CHECK(MenuHdCommandLabel(Root, Index) == GameLabels[static_cast<std::size_t>(Index)]);
	}
	const int32 Command = Root.Command;
	CHECK(Command >= 0);
	CHECK(Command < FMenuRootView::CommandCount);
	REQUIRE(Menu.Frame({FPadState::Bit(EPadButton::Down)}));
	for (int32 Frame = 0; Frame < 8; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
	}
	CHECK(Menu.Menu().Snapshot().Root.Command != Command);
	// Cancelled, it closes from the screen, still shown, until it ends.
	REQUIRE(Menu.Frame({FPadState::Bit(EPadButton::Circle)}));
	REQUIRE(Menu.Frame({FPadState::Bit(EPadButton::Circle)}));
	for (int32 Frame = 0; Frame < 4; ++Frame)
	{
		REQUIRE(Menu.Frame({}));
	}
	CHECK(Menu.Menu().Snapshot().Root.bShown);
	CHECK(Menu.Menu().Snapshot().Root.bClosing);
	CHECK_FALSE(Menu.Menu().Snapshot().Root.bOpening);
}

TEST_CASE("The HD first screen places its parts where its motion has them", "[Menu]")
{
	const FHdFont Font = SmallFont();
	FMenuRootView Root = FullParty();
	Root.Command = 3;
	FMenuHdScene Still;
	BuildMenuHdScene(Root, Font, 1920.0f, 1080.0f, Still);
	REQUIRE(Still.Portraits[0].has_value());

	// A panel half in stands right of its place, its portrait with it; one not set out is left out.
	FMenuHdMotion Motion;
	Motion.PanelsIn = {0.5f, 0.0f, 1.0f};
	FMenuHdScene Moving;
	BuildMenuHdScene(Root, Motion, Font, 1920.0f, 1080.0f, Moving);
	REQUIRE(Moving.Portraits[0].has_value());
	CHECK(Moving.Portraits[0]->X > Still.Portraits[0]->X);
	CHECK(Moving.Portraits[0]->Y == Still.Portraits[0]->Y);
	CHECK_FALSE(Moving.Portraits[1].has_value());
	CHECK(Moving.Portraits[2]->X == Still.Portraits[2]->X);

	// The band halfway to the command below stands half a row lower.
	const auto BandTop = [](const FMenuHdScene& Scene) -> std::optional<float>
	{
		for (const FDisplayHdQuad& Quad : Scene.Back)
		{
			if (Quad.Shape[3] == 1.0f)
			{
				return Quad.Rect[1];
			}
		}
		return std::nullopt;
	};
	FMenuHdMotion Gliding;
	Gliding.Band = 2.5f;
	FMenuHdScene Between;
	BuildMenuHdScene(Root, Gliding, Font, 1920.0f, 1080.0f, Between);
	Root.Command = 2;
	FMenuHdScene Below;
	BuildMenuHdScene(Root, Font, 1920.0f, 1080.0f, Below);
	REQUIRE(BandTop(Still).has_value());
	REQUIRE(BandTop(Between).has_value());
	REQUIRE(BandTop(Below).has_value());
	CHECK(std::abs(*BandTop(Between) - (*BandTop(Still) + *BandTop(Below)) * 0.5f) < 0.5f);

	// Nothing revealed yet: fewer quads than the whole screen, none of them a command's.
	FMenuHdMotion Opening;
	Opening.Commands = 0.0f;
	Opening.PanelsIn = {0.0f, 0.0f, 0.0f};
	Opening.Resources = 0.0f;
	FMenuHdScene Empty;
	BuildMenuHdScene(Root, Opening, Font, 1920.0f, 1080.0f, Empty);
	CHECK(Empty.Front.empty());
	CHECK(AllFinite(Empty.Back));
}
