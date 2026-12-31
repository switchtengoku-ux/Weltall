#include "Display/DisplayFrame.h"
#include "Display/HdPanels.h"
#include "Display/MenuDisplay.h"
#include "FakeDisplayDevice.h"
#include "Game/PlayerSettings.h"
#include "Host/GameContent.h"
#include "Media/PsxExecutable.h"
#include "Menu/MenuHdOptions.h"
#include "Menu/MenuHdScene.h"
#include "Menu/MenuLanguage.h"
#include "Menu/MenuPlay.h"
#include "Menu/MenuSettingsPages.h"
#include "Support/GameDiscs.h"
#include "Support/PressedKeys.h"

#include <catch_amalgamated.hpp>

#include <cmath>
#include <optional>
#include <filesystem>
#include <variant>

using namespace Weltall;

// The options screen drawn in HD: its rows around the game's cursor, its help cut to its width, and the game's own pieces
// left out while it shows.
namespace
{
	/** The port's own font, from its content folder. */
	struct FRealFont
	{
		Testing::FFakeDisplayDevice Device;
		FHdPanels Hd{Device};

		FRealFont()
		{
			const FContentFolder Content(std::filesystem::path(WELTALL_EXAMPLES_DIR).parent_path());
			REQUIRE_FALSE(Hd.UseFont(Content).has_value());
			REQUIRE(Hd.Font() != nullptr);
		}
	};

	FMenuOptionsView Page(int32 Rows, int32 Row, int32 Top)
	{
		FMenuOptionsView View;
		View.bShown = true;
		View.Open = 1.0f;
		View.Title = "Display";
		View.Page = 0;
		View.Pages = 4;
		for (int32 Index = 0; Index < Rows; ++Index)
		{
			View.Rows.push_back({"Row " + std::to_string(Index), Index % 2 == 0 ? "On" : "Off", Index == 0, false});
		}
		View.Row = Row;
		View.Top = Top;
		View.Help = {"The first piece of the help,", " and its second", ""};
		return View;
	}

	bool Inside(const std::vector<FDisplayHdQuad>& Quads, float Width, float Height)
	{
		for (const FDisplayHdQuad& Quad : Quads)
		{
			for (const float Value : Quad.Rect)
			{
				if (!std::isfinite(Value))
				{
					return false;
				}
			}
			if (Quad.Rect[0] < -1.0f || Quad.Rect[1] < -1.0f || Quad.Rect[2] > Width + 1.0f || Quad.Rect[3] > Height + 1.0f)
			{
				return false;
			}
		}
		return true;
	}

	class FKeptSettings final : public IMenuSettings
	{
	public:
		const FPlayerSettings& Settings() const override { return Current; }
		void Change(const FPlayerSettings& Settings) override { Current = Settings; }
		void Keep() override {}
		FPlayerSettings Current;
	};
}

TEST_CASE("The HD options screen shows eleven rows around the game's seven, the cursor among them", "[Menu]")
{
	CHECK(MenuHdOptionsTop(Page(5, 3, 0)) == 0);
	CHECK(MenuHdOptionsTop(Page(30, 0, 0)) == 0);
	CHECK(MenuHdOptionsTop(Page(30, 12, 6)) == 4);
	CHECK(MenuHdOptionsTop(Page(30, 29, 23)) == 19);
	for (int32 Rows : {1, 7, 11, 12, 40})
	{
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			for (int32 Top = std::max(0, Row - 6); Top <= Row && Top <= std::max(Rows - 7, 0); ++Top)
			{
				const int32 Shown = MenuHdOptionsTop(Page(Rows, Row, Top));
				INFO(Rows << " rows, row " << Row << ", top " << Top);
				CHECK(Shown >= 0);
				CHECK(Shown <= Row);
				CHECK(Row < Shown + MenuHdOptionsRows);
				CHECK(Shown <= std::max(Rows - MenuHdOptionsRows, 0));
			}
		}
	}
}

TEST_CASE("The HD options screen cuts its help at spaces, no line wider than its room", "[Menu][Display]")
{
	FRealFont Real;
	const FHdFont& Font = *Real.Hd.Font();
	const std::string Text = "Smooths the picture's edges by drawing it at a higher resolution, then scaling it down to the window. Costs more of the graphics card.";
	const float Width = 500.0f;
	const std::vector<std::string> Lines = MenuHdWrap(Font, 0, 30.0f, Width, Text);
	REQUIRE(Lines.size() > 1);
	std::string Joined;
	for (const std::string& Line : Lines)
	{
		CHECK(Font.Measure(0, 30.0f, Line) <= Width);
		Joined += (Joined.empty() ? "" : " ") + Line;
	}
	CHECK(Joined == Text);
	CHECK(MenuHdWrap(Font, 0, 30.0f, Width, "").empty());
}

TEST_CASE("The HD options screen lays its page inside the output at any size, and nothing while away", "[Menu][Display]")
{
	FRealFont Real;
	const FHdFont& Font = *Real.Hd.Font();
	for (const auto& [Width, Height] : {std::pair{1920.0f, 1080.0f}, std::pair{1280.0f, 720.0f}, std::pair{3440.0f, 1440.0f}, std::pair{1024.0f, 768.0f}})
	{
		std::vector<FDisplayHdQuad> Quads;
		BuildMenuHdOptions(Page(30, 12, 6), {}, Font, Width, Height, Quads);
		INFO(Width << " x " << Height);
		CHECK_FALSE(Quads.empty());
		CHECK(Inside(Quads, Width, Height));
	}
	std::vector<FDisplayHdQuad> Quads;
	FMenuHdOptionsMotion Away;
	Away.Open = 0.0f;
	BuildMenuHdOptions(Page(10, 0, 0), Away, Font, 1920.0f, 1080.0f, Quads);
	CHECK(Quads.empty());
	FMenuOptionsView Hidden = Page(10, 0, 0);
	Hidden.bShown = false;
	BuildMenuHdOptions(Hidden, {}, Font, 1920.0f, 1080.0f, Quads);
	CHECK(Quads.empty());
}

TEST_CASE("The HD options screen gives the help's picture its place and draws a caret on a row being typed", "[Menu][Display]")
{
	FRealFont Real;
	const FHdFont& Font = *Real.Hd.Font();
	FMenuOptionsView View = Page(10, 3, 0);
	std::vector<FDisplayHdQuad> Quads;
	std::optional<FDisplayHdRect> Picture;
	BuildMenuHdOptions(View, {}, Font, 1920.0f, 1080.0f, Quads, &Picture);
	CHECK_FALSE(Picture.has_value());
	View.bPicture = true;
	BuildMenuHdOptions(View, {}, Font, 1920.0f, 1080.0f, Quads, &Picture);
	REQUIRE(Picture.has_value());
	CHECK(Picture->Width > 100.0f);
	CHECK(Picture->Width == Catch::Approx(Picture->Height));
	CHECK(Picture->Y > 1080.0f * 0.7f);
	CHECK(Picture->Y + Picture->Height < 1080.0f);

	// The caret blinks: shown, then not.
	View = Page(10, 3, 0);
	View.Rows[3].bTyping = true;
	FMenuHdOptionsMotion Shown;
	Shown.Seconds = 0.1f;
	FMenuHdOptionsMotion Hidden;
	Hidden.Seconds = 0.8f;
	std::vector<FDisplayHdQuad> On;
	std::vector<FDisplayHdQuad> Off;
	BuildMenuHdOptions(View, Shown, Font, 1920.0f, 1080.0f, On);
	BuildMenuHdOptions(View, Hidden, Font, 1920.0f, 1080.0f, Off);
	CHECK(On.size() == Off.size() + 1);
}

TEST_CASE("The HD options screen leaves to the game a page with a letter its font does not have", "[Menu][Display]")
{
	FRealFont Real;
	const FHdFont& Font = *Real.Hd.Font();
	FMenuOptionsView View = Page(10, 0, 0);
	CHECK(MenuHdOptionsDrawable(View, Font));
	// Cyrillic is in the font, its title's face too; Japanese is not.
	View.Title = "ЗВУК И ЯЗЫК";
	View.Rows[3].Value = "Вкл";
	View.Help[0] = "Громкость, ёЁ, Ґґ, №";
	CHECK(MenuHdOptionsDrawable(View, Font));
	View = Page(10, 0, 0);
	View.Help[1] = "日本語";
	CHECK_FALSE(MenuHdOptionsDrawable(View, Font));
}

TEST_CASE("The HD options screen can draw every settings page in each language of Latin or Cyrillic letters", "[Menu][Display]")
{
	FRealFont Real;
	const FHdFont& Font = *Real.Hd.Font();
	const FPlayerSettings Settings;
	for (const EMenuLanguage Language : {EMenuLanguage::English, EMenuLanguage::French, EMenuLanguage::Italian, EMenuLanguage::Spanish, EMenuLanguage::Portuguese,
			 EMenuLanguage::German, EMenuLanguage::Russian})
	{
		SetMenuLanguage(Language);
		for (const ESettingsPage Page : {ESettingsPage::Display, ESettingsPage::Sound, ESettingsPage::Camera, ESettingsPage::Fixes, ESettingsPage::Custom,
				 ESettingsPage::Crt, ESettingsPage::Modding})
		{
			FMenuOptionsView View;
			View.bShown = true;
			View.Title = std::string(FSettingsPages::Title(Page));
			const int32 Count = FSettingsPages::RowCount(Page);
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FSettingsRow Row = FSettingsPages::Row(Page, Index, Settings);
				View.Rows.push_back({Row.Label, Row.Value, Row.bHeading, Row.bReadOnly});
				// Each row's help, cut to the HD help's room, fits it.
				std::string Help;
				for (const std::string& Piece : Row.Help)
				{
					Help += (Help.empty() ? "" : " ") + Piece;
				}
				INFO("language " << static_cast<int32>(Language) << ", page " << static_cast<int32>(Page) << ", row " << Index << ": " << Row.Label);
				CHECK(MenuHdWrap(Font, 0, 25.0f, 1280.0f - 2.0f * 40.0f, Help).size() <= 4);
			}
			std::string Missing;
			for (const FMenuOptionsView::FRow& Row : View.Rows)
			{
				if (!Font.Has(Row.bHeading ? 1 : 0, Row.Label) || !Font.Has(0, Row.Value))
				{
					Missing += Row.Label + " = " + Row.Value + "; ";
				}
			}
			INFO("language " << static_cast<int32>(Language) << ", page " << static_cast<int32>(Page) << ", missing in: " << Missing);
			CHECK(MenuHdOptionsDrawable(View, Font));
		}
	}
	SetMenuLanguage(EMenuLanguage::English);
}

TEST_CASE("The menu's display draws the options screen in HD, the game's own pieces of it left out", "[Display][Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRealFont Real;
	FKeptSettings Settings;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	FMenuDisplay Display(Real.Device);
	FFieldRenderOptions Options;
	Options.bHdMenus = true;
	struct FSeen
	{
		bool bPanel = false;
		bool bGamePieces = false;
	};
	const auto Step = [&](FPadState Pad, float Alpha = 1.0f)
	{
		REQUIRE(Menu.Frame(Pad));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		FDisplayFrame Frame;
		Display.Capture(Options, nullptr, Alpha, Real.Hd, Frame);
		FSeen Seen;
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			if (std::holds_alternative<FDisplayHdPanel>(Layer))
			{
				// The title screen has no first screen: an HD panel is the options screen.
				Seen.bPanel = true;
			}
			else if (const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer))
			{
				for (const FDrawPrimitive& Primitive : Part->List->Latest.Primitives)
				{
					const uint32 Key = Primitive.BlendKey;
					Seen.bGamePieces = Seen.bGamePieces || (Key >= FMenuOptionsView::FirstKey && Key < FMenuOptionsView::KeyEnd) ||
						(Key >= FMenuOptionsView::FirstWindowKey && Key < FMenuOptionsView::WindowKeyEnd);
				}
			}
		}
		// Never the game's own text, cursor or windows under the HD screen.
		CHECK_FALSE((Seen.bPanel && Seen.bGamePieces));
		return Seen;
	};
	const auto View = [&]() -> const FMenuOptionsView& { return Menu.Menu().Snapshot().OptionsView; };
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		Step({});
	}
	Step(FPadState{FPadState::Bit(EPadButton::Down)});
	for (int32 Frame = 0; Frame < 8; ++Frame)
	{
		Step({});
	}
	Step(FPadState{FPadState::Bit(EPadButton::Cross)});

	// It opens with the game's layer, from away to open.
	bool bShown = false;
	float Open = -1.0f;
	bool bRising = true;
	for (int32 Frame = 0; Frame < 60 && !(bShown && View().Open >= 1.0f); ++Frame)
	{
		const FSeen Seen = Step({});
		if (View().bShown)
		{
			CHECK(Seen.bPanel);
			bShown = true;
			bRising = bRising && View().Open >= Open;
			Open = View().Open;
			const FMenuHdOptionsMotion Motion = Display.HdOptionsMotion(0.5f);
			CHECK(Motion.Open >= 0.0f);
			CHECK(Motion.Open <= 1.0f);
		}
	}
	REQUIRE(bShown);
	CHECK(bRising);
	CHECK(View().Open == 1.0f);
	CHECK(View().Pages >= TurnedSettingsPages);
	CHECK_FALSE(View().Rows.empty());

	// Down: the cursor's row moves on, the band gliding to it.
	const int32 Was = View().Row;
	Step(FPadState{FPadState::Bit(EPadButton::Down)});
	for (int32 Frame = 0; Frame < 20 && View().Row == Was; ++Frame)
	{
		Step({});
	}
	REQUIRE(View().Row != Was);
	const float Gliding = Display.HdOptionsMotion(0.0f).Band;
	CHECK(Gliding != static_cast<float>(View().Row));
	for (int32 Frame = 0; Frame < 12; ++Frame)
	{
		Step({});
	}
	CHECK(Display.HdOptionsMotion(1.0f).Band == Catch::Approx(static_cast<float>(View().Row)));

	// R1: the next page, its title and place.
	const std::string Title = View().Title;
	Step(FPadState{FPadState::Bit(EPadButton::R1)});
	for (int32 Frame = 0; Frame < 12; ++Frame)
	{
		Step({});
	}
	CHECK(View().Title != Title);
	CHECK(View().Page == 1);

	// Every page L1 and R1 turn (here no Controls page: the play has no keys), the saves' included, in HD.
	for (int32 Page = 2; Page < View().Pages; ++Page)
	{
		Step(FPadState{FPadState::Bit(EPadButton::R1)});
		for (int32 Frame = 0; Frame < 12; ++Frame)
		{
			Step({});
		}
		INFO("page " << Page << ": " << View().Title);
		CHECK(View().Page == Page);
		CHECK(Step({}).bPanel);
	}

	// The HD menus off: the game's own screen, its pieces there.
	Options.bHdMenus = false;
	CHECK_FALSE(Step({}).bPanel);
	Options.bHdMenus = true;

	// Closed, it goes.
	Step(FPadState{FPadState::Bit(EPadButton::Circle)});
	for (int32 Frame = 0; Frame < 40 && View().bShown; ++Frame)
	{
		Step({});
	}
	CHECK_FALSE(View().bShown);
	CHECK_FALSE(Step({}).bPanel);
}

TEST_CASE("The menu's display leaves out the Normal Menu's gold, time and arc under the HD options screen", "[Display][Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRealFont Real;
	FKeptSettings Settings;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::Normal, 0, false}, nullptr, &Settings);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	FMenuDisplay Display(Real.Device);
	FFieldRenderOptions Options;
	Options.bHdMenus = true;
	const auto Step = [&](FPadState Pad)
	{
		REQUIRE(Menu.Frame(Pad));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		FDisplayFrame Frame;
		Display.Capture(Options, nullptr, 1.0f, Real.Hd, Frame);
		bool bMenuPieces = false;
		for (const FDisplayLayer& Layer : Frame.Layers)
		{
			if (const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer))
			{
				for (const FDrawPrimitive& Primitive : Part->List->Latest.Primitives)
				{
					const uint32 Key = Primitive.BlendKey;
					bMenuPieces = bMenuPieces || (Key >= FMenuOptionsView::FirstMenuWindowKey && Key < FMenuOptionsView::MenuWindowKeyEnd) ||
						(Key >= FMenuOptionsView::FirstMenuPieceKey && Key < FMenuOptionsView::MenuPieceKeyEnd);
				}
			}
		}
		return bMenuPieces;
	};
	const auto View = [&]() -> const FMenuOptionsView& { return Menu.Menu().Snapshot().OptionsView; };
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Step({});
	}
	// Up to Options, the arc's eighth orb.
	constexpr int32 OptionsCommand = 7;
	for (int32 Tries = 0; Tries < 40 && Menu.Menu().Snapshot().Root.Command != OptionsCommand; ++Tries)
	{
		Step(Tries % 4 == 0 ? FPadState{FPadState::Bit(EPadButton::Up)} : FPadState{});
	}
	REQUIRE(Menu.Menu().Snapshot().Root.Command == OptionsCommand);
	Step(FPadState{FPadState::Bit(EPadButton::Cross)});
	bool bShown = false;
	for (int32 Frame = 0; Frame < 80; ++Frame)
	{
		const bool bMenuPieces = Step({});
		if (View().bShown)
		{
			bShown = true;
			CHECK(View().bOverNormalMenu);
			CHECK_FALSE(bMenuPieces);
		}
	}
	REQUIRE(bShown);
	// The HD menus off, the game draws them there.
	Options.bHdMenus = false;
	CHECK(Step({}));
}

TEST_CASE("The menu's display draws the Controls page in HD, the game's pictures of keys in its rows", "[Display][Menu][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	FRealFont Real;
	FKeptSettings Settings;
	Testing::FPressedKeys Keys;
	auto Play = FMenuPlay::NewGame(Disc->Image(), *Executable, 1, {EMenuMode::LoadGame, 0, false}, nullptr, &Settings, &Keys);
	REQUIRE(Play);
	FMenuPlay& Menu = **Play;
	FMenuDisplay Display(Real.Device);
	FFieldRenderOptions Options;
	Options.bHdMenus = true;
	FDisplayFrame Frame;
	const auto Step = [&](FPadState Pad)
	{
		REQUIRE(Menu.Frame(Pad));
		REQUIRE_FALSE(Display.Follow(Menu.Menu(), Options).has_value());
		Frame = {};
		Display.Capture(Options, nullptr, 1.0f, Real.Hd, Frame);
	};
	const auto Press = [&](EPadButton Button)
	{
		Step(FPadState{FPadState::Bit(Button)});
		for (int32 Wait = 0; Wait < 12; ++Wait)
		{
			Step({});
		}
	};
	for (int32 Wait = 0; Wait < 30; ++Wait)
	{
		Step({});
	}
	Press(EPadButton::Down);
	Step(FPadState{FPadState::Bit(EPadButton::Cross)});
	for (int32 Wait = 0; Wait < 40; ++Wait)
	{
		Step({});
	}
	// L1 twice from Display: past Modding to Controls.
	Press(EPadButton::L1);
	Press(EPadButton::L1);
	const FMenuOptionsView& View = Menu.Menu().Snapshot().OptionsView;
	REQUIRE(View.bShown);
	REQUIRE(View.bCells);
	CHECK(MenuHdOptionsVisible(View) == MenuGameOptionsRows);
	const FDisplayHdPanel* Panel = nullptr;
	bool bGameCells = false;
	for (const FDisplayLayer& Layer : Frame.Layers)
	{
		if (const FDisplayHdPanel* Found = std::get_if<FDisplayHdPanel>(&Layer))
		{
			Panel = Found;
		}
		else if (const FDisplayListPart* Part = std::get_if<FDisplayListPart>(&Layer))
		{
			for (const FDrawPrimitive& Primitive : Part->List->Latest.Primitives)
			{
				bGameCells = bGameCells || (Primitive.BlendKey >= FMenuOptionsView::FirstKey && Primitive.BlendKey < FMenuOptionsView::KeyEnd);
			}
		}
	}
	REQUIRE(Panel != nullptr);
	CHECK_FALSE(bGameCells);
	// The help's picture, then the seven rows': the rows of keys have their pictures, all as wide.
	REQUIRE(Panel->Pictures.size() == 1 + MenuGameOptionsRows);
	int32 WithKeys = 0;
	float Wide = 0.0f;
	for (std::size_t Slot = 0; Slot < MenuGameOptionsRows; ++Slot)
	{
		const FDisplayHdPicture& Picture = Panel->Pictures[1 + Slot];
		const int32 Row = View.Top + static_cast<int32>(Slot);
		const bool bKeys = Row < static_cast<int32>(View.Rows.size()) && View.Rows[static_cast<std::size_t>(Row)].bCells;
		INFO("slot " << Slot);
		CHECK(Picture.List->Latest.Primitives.empty() == !bKeys);
		if (bKeys)
		{
			++WithKeys;
			CHECK(Picture.Bounds.Width > 0.0f);
			if (Wide > 0.0f)
			{
				CHECK(Picture.Bounds.Width == Catch::Approx(Wide));
			}
			Wide = Picture.Bounds.Width;
		}
	}
	CHECK(WithKeys >= 4);
	// Laid out, each row of keys has its place.
	FDisplayHdLaid Laid;
	Panel->Scene->Lay(1920.0f, 1080.0f, Laid);
	REQUIRE(Laid.Places.size() == 1 + MenuGameOptionsRows);
	for (std::size_t Slot = 0; Slot < MenuGameOptionsRows; ++Slot)
	{
		CHECK(Laid.Places[1 + Slot].has_value() == !Panel->Pictures[1 + Slot].List->Latest.Primitives.empty());
	}
}

TEST_CASE("The HD first screen names the commands as the game does, and leaves to the game names its font does not have", "[Menu][Display]")
{
	FRealFont Real;
	const FHdFont& Font = *Real.Hd.Font();
	FMenuRootView Root;
	Root.bShown = true;
	Root.Members[0].Character = 0;
	Root.Members[0].Name = "Fei";
	// Without the game's names, the port's English ones.
	CHECK(MenuHdCommandLabel(Root, 0) == "Exit");
	CHECK(MenuHdRootDrawable(Root, Font));
	// A translation's own, Cyrillic ones included.
	Root.Labels = {"Выход", "Файл", "Гир", "Навыки", "Вещи", "Снаряжение", "Статус", "Options"};
	Root.Members[0].Name = "Фей";
	CHECK(MenuHdCommandLabel(Root, 1) == "Файл");
	CHECK(MenuHdRootDrawable(Root, Font));
	// Japanese is not in the font: the game draws the screen.
	Root.Members[0].Name = "フェイ";
	CHECK_FALSE(MenuHdRootDrawable(Root, Font));
	Root.Members[0].Character = FMenuRootView::NoMember;
	CHECK(MenuHdRootDrawable(Root, Font));
}
