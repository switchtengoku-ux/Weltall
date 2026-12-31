#include "Display/MenuDisplay.h"

#include "Display/DisplayDevice.h"
#include "Display/HdPanels.h"
#include "Gears/GearModels.h"
#include "Gears/GearShopModel.h"
#include "Input/ButtonGlyphs.h"
#include "Menu/MenuGearView.h"
#include "Menu/MenuHdScene.h"
#include "Menu/MenuProgram.h"
#include "Menu/MenuResources.h"
#include "Menu/MenuStoreHint.h"

#include <algorithm>
#include <limits>
#include <cstdlib>

namespace Weltall
{
	namespace
	{
		/** Glyphs that show no binding: without the player's, a menu's button pictures stay the game's and only a frame's own keys are drawn. */
		class FNoGlyphs final : public IButtonGlyphs
		{
		public:
			FButtonGlyph Glyph(EPadButton) const override { return {}; }
			uint32 Revision() const override { return 0; }
		};
	}

	FMenuDisplay::FMenuDisplay(IDisplayDevice& InDevice) : Device(InDevice), Vram(InDevice.MakeVram()), IconVram(InDevice.MakeVram())
	{
	}

	FMenuDisplay::~FMenuDisplay() = default;

	std::optional<FError> FMenuDisplay::Follow(const FMenuProgram& Menu, const FFieldRenderOptions& Options)
	{
		const FMenuFrame& Snapshot = Menu.Snapshot();
		if (Snapshot.Number == 0)
		{
			return std::nullopt;
		}
		if (Latest >= 0)
		{
			const uint32 LatestNumber = Frames[static_cast<std::size_t>(Latest)].Number;
			if (Snapshot.Number == LatestNumber)
			{
				return std::nullopt;
			}
			// A frame numbered before the latest kept is a new menu's: nothing blends across menus.
			if (Snapshot.Number < LatestNumber)
			{
				Reset();
			}
		}
		const int32 Next = Latest < 0 ? 0 : 1 - Latest;
		if (Snapshot.Root.bShown && (Latest < 0 || !Frames[static_cast<std::size_t>(Latest)].Root.bShown))
		{
			RootSince = Snapshot.Number;
			bRootReady = false;
			BandFrom = static_cast<float>(Snapshot.Root.Command);
			BandTo = Snapshot.Root.Command;
			BandSince = Snapshot.Number;
			bResourcesWere = false;
		}
		if (Snapshot.Root.bShown)
		{
			if (Snapshot.Root.Command != BandTo)
			{
				// Across the arc's ends the band goes at once, as the cursor wraps.
				const bool bWraps = std::abs(Snapshot.Root.Command - BandTo) == FMenuRootView::CommandCount - 1;
				BandFrom = bWraps ? static_cast<float>(Snapshot.Root.Command) : BandAt(static_cast<float>(Snapshot.Number - BandSince));
				BandTo = Snapshot.Root.Command;
				BandSince = Snapshot.Number;
			}
			if (Snapshot.Root.bResourcesShown && !bResourcesWere)
			{
				ResourcesSince = Snapshot.Number;
			}
			bResourcesWere = Snapshot.Root.bResourcesShown;
		}
		const FMenuOptionsView& View = Snapshot.OptionsView;
		const FMenuOptionsView* Before = Latest >= 0 ? &Frames[static_cast<std::size_t>(Latest)].OptionsView : nullptr;
		if (View.bShown)
		{
			// A new page, or a jump of more than a few rows (the cursor wrapping), puts the band there at once.
			const bool bFresh = Before == nullptr || !Before->bShown || Before->Title != View.Title || Before->Page != View.Page;
			if (bFresh)
			{
				if (Before == nullptr || !Before->bShown)
				{
					OptionsSince = Snapshot.Number;
				}
				OptionsBandFrom = static_cast<float>(View.Row);
				OptionsBandTo = View.Row;
				OptionsBandSince = Snapshot.Number;
			}
			else if (View.Row != OptionsBandTo)
			{
				const bool bJumps = std::abs(View.Row - OptionsBandTo) > 3;
				OptionsBandFrom = bJumps ? static_cast<float>(View.Row) : Glide(OptionsBandFrom, OptionsBandTo, static_cast<float>(Snapshot.Number - OptionsBandSince));
				OptionsBandTo = View.Row;
				OptionsBandSince = Snapshot.Number;
			}
		}
		FMenuFrame& Kept = Frames[static_cast<std::size_t>(Next)];
		Kept.Primitives.assign(Snapshot.Primitives.begin(), Snapshot.Primitives.end());
		AddStorePairHint(Snapshot.Stores, Menu.Resources().Sheet(), Kept.Primitives);
		Kept.Layer = Snapshot.Layer;
		Kept.Gear = Snapshot.Gear;
		Kept.Keys = Snapshot.Keys;
		Kept.Root = Snapshot.Root;
		Kept.OptionsView = Snapshot.OptionsView;
		Kept.Number = Snapshot.Number;
		std::optional<FError> Error;
		const FGearShopModel* Model = Menu.GearModel();
		bGearScene = Model != nullptr;
		if (Model != nullptr)
		{
			Error = FollowGear(*Model, Snapshot, Options, static_cast<std::size_t>(Next));
		}
		bPrevious = Latest >= 0;
		Latest = Next;
		Vram->SetUpscaled(UpscalesTextures(Options.Filter, Options.SpriteFilter));
		Vram->Follow(Menu.Vram());
		SourceVram = &Menu.Vram();
		Sheet = &Menu.Resources().Sheet();
		return Error;
	}

	std::optional<FError> FMenuDisplay::FollowGear(const FGearShopModel& Model, const FMenuFrame& Snapshot, const FFieldRenderOptions& Options, std::size_t Next)
	{
		const FGearModels& Models = Model.Models();
		if (!GearMesh || MeshModels != &Models || GearMesh->Mesh().GearLayout() != Models.Revision)
		{
			LayOutFieldGears(Models, GearLayout);
			GearMesh = Device.MakeSceneMesh(FFieldSceneMesh(NoScenery, GearLayout, Models.Revision));
			MeshModels = &Models;
		}
		FFieldFrame& Frame = GearFrames[Next];
		std::optional<FError> Error = EvaluateGearShopFrame(Model, Snapshot.Gear, Snapshot.Number, Options.Culling, Frame);
		if (Error)
		{
			Frame.bSceneDrawn = false;
			Frame.Order.clear();
		}
		return Error;
	}

	void FMenuDisplay::Reset()
	{
		Latest = -1;
		bPrevious = false;
		Sheet = nullptr;
		bGearScene = false;
		GearMesh.reset();
		MeshModels = nullptr;
		SourceVram = nullptr;
		bRootReady = false;
	}

	void FMenuDisplay::Capture(const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, const FHdPanels& Hd, FDisplayFrame& Frame)
	{
		if (Latest < 0)
		{
			return;
		}
		const std::size_t Now = static_cast<std::size_t>(Latest);
		std::shared_ptr<FFieldSceneDraw> Gear;
		if (!IsOverPicture())
		{
			// The screen's rows black, the gear drawn on the field's widened screen.
			Gear = Draws.Take();
			BuildFieldFrameDraw(NoScenery, GearFrames[Now], bPrevious ? &GearFrames[1 - Now] : nullptr, Alpha, GearMesh->Mesh(), Options, *Gear);
			Frame.Layers.emplace_back(FDisplayScene{MenuScreenSize, false, GearMesh, Vram, Gear});
		}
		// The menu's frame is drawn between two of its frames already: one list, drawn as it is.
		const std::shared_ptr<FDisplayList> List = Lists.Take();
		List->Screen = MenuScreenSize;
		List->Vram = Vram;
		List->IconVram = IconVram;
		Builder.Build(Frames[Now], bPrevious ? &Frames[1 - Now] : nullptr, Alpha, List->Latest);
		if (Sheet != nullptr && !Builder.Icons.empty())
		{
			static const FNoGlyphs NoGlyphs;
			Icons.Apply(List->Latest, Builder.Icons, Glyphs != nullptr ? *Glyphs : NoGlyphs, *Sheet, MenuSheetButtonPicturesOf(bJapaneseCommands), Frames[Now].Keys);
			IconVram->Follow(Icons.Pictures());
		}
		if (SourceVram != nullptr)
		{
			Vram->FollowPictures(*SourceVram, {Gear ? &GearMesh->Mesh() : nullptr, {Gear.get()}, {&List->Latest},
				Gear ? std::span<const FTexturePictureSeed>(GearFrames[Now].Gears.TextureSeeds) : std::span<const FTexturePictureSeed>(), {}});
		}
		const bool bHdOptions = ShowsHdOptions(Options, Hd);
		if (ShowsHdRoot(Options, Hd))
		{
			AddHdRoot(Options, Alpha, *List, Hd, Frame, bHdOptions);
		}
		else if (bHdOptions)
		{
			Frame.Layers.emplace_back(FDisplayListPart(WithoutHdOptions(*List)));
		}
		else
		{
			Frame.Layers.emplace_back(FDisplayListPart(List));
		}
		if (bHdOptions)
		{
			const FMenuOptionsView& View = Frames[Now].OptionsView;
			FDisplayHdPanel Panel{std::make_shared<FMenuHdOptionsScene>(View, Hd.SharedFont(), HdOptionsMotion(Alpha)), Hd.Atlas(), {}};
			// The help's picture as the game draws it, shown in the HD help's place.
			const std::shared_ptr<FDisplayList> Picture = Lists.Take();
			Picture->Screen = List->Screen;
			Picture->Vram = List->Vram;
			Picture->IconVram = List->IconVram;
			Picture->Compass.reset();
			Picture->bPrevious = false;
			Picture->Previous.Primitives.clear();
			Picture->Latest.Primitives.clear();
			for (const FDrawPrimitive& Primitive : List->Latest.Primitives)
			{
				if (View.bPicture && Primitive.BlendKey == FMenuOptionsView::PictureKey)
				{
					Picture->Latest.Primitives.push_back(Primitive);
				}
			}
			const std::optional<FDisplayHdRect> Bounds = HdPictureBounds(Picture->Latest);
			Panel.Pictures.push_back({Picture, Bounds.value_or(FDisplayHdRect{})});
			AddHdOptionsCells(View, *List, Panel);
			Frame.Layers.emplace_back(std::move(Panel));
		}
	}

	bool FMenuDisplay::ShowsHdOptions(const FFieldRenderOptions& Options, const FHdPanels& Hd) const
	{
		if (!Options.bHdMenus || Latest < 0 || bGearScene || Hd.Font() == nullptr)
		{
			return false;
		}
		const FMenuOptionsView& View = Frames[static_cast<std::size_t>(Latest)].OptionsView;
		return View.bShown && MenuHdOptionsDrawable(View, *Hd.Font());
	}

	bool FMenuDisplay::IsHdOptionsPiece(const FMenuOptionsView& View, uint32 Key)
	{
		if ((Key >= FMenuOptionsView::FirstKey && Key < FMenuOptionsView::KeyEnd) || (Key >= FMenuOptionsView::FirstWindowKey && Key < FMenuOptionsView::WindowKeyEnd))
		{
			return true;
		}
		// Over the Normal Menu, its gold, time and arc would show through the HD panels.
		return View.bOverNormalMenu && ((Key >= FMenuOptionsView::FirstMenuWindowKey && Key < FMenuOptionsView::MenuWindowKeyEnd) ||
			(Key >= FMenuOptionsView::FirstMenuPieceKey && Key < FMenuOptionsView::MenuPieceKeyEnd));
	}

	std::shared_ptr<FDisplayList> FMenuDisplay::WithoutHdOptions(const FDisplayList& List)
	{
		const std::shared_ptr<FDisplayList> Kept = Lists.Take();
		Kept->Screen = List.Screen;
		Kept->Place = List.Place;
		Kept->Vram = List.Vram;
		Kept->IconVram = List.IconVram;
		Kept->Compass = List.Compass;
		Kept->bPrevious = false;
		Kept->Previous.Primitives.clear();
		Kept->Latest.Primitives.clear();
		for (const FDrawPrimitive& Primitive : List.Latest.Primitives)
		{
			if (!IsHdOptionsPiece(Frames[static_cast<std::size_t>(Latest)].OptionsView, Primitive.BlendKey))
			{
				Kept->Latest.Primitives.push_back(Primitive);
			}
		}
		return Kept;
	}

	void FMenuDisplay::AddHdOptionsCells(const FMenuOptionsView& View, const FDisplayList& List, FDisplayHdPanel& Panel)
	{
		// Each of the game's seven rows' pictures of keys, the arrow with those of the cursor's row: all of them as wide, so that
		// every row's keys come out the same size and in line.
		std::array<std::shared_ptr<FDisplayList>, MenuGameOptionsRows> Rows;
		std::array<std::optional<FDisplayHdRect>, MenuGameOptionsRows> Spans;
		float Left = std::numeric_limits<float>::max();
		float Right = std::numeric_limits<float>::lowest();
		const int32 CursorSlot = View.Row - View.Top;
		const bool bCursorOnCells = View.bCells && View.Row >= 0 && View.Row < static_cast<int32>(View.Rows.size()) &&
			View.Rows[static_cast<std::size_t>(View.Row)].bCells && CursorSlot >= 0 && CursorSlot < MenuGameOptionsRows;
		for (int32 Slot = 0; Slot < MenuGameOptionsRows; ++Slot)
		{
			const std::shared_ptr<FDisplayList> Row = Lists.Take();
			Row->Screen = List.Screen;
			Row->Vram = List.Vram;
			Row->IconVram = List.IconVram;
			Row->Compass.reset();
			Row->bPrevious = false;
			Row->Previous.Primitives.clear();
			Row->Latest.Primitives.clear();
			const uint32 First = FMenuOptionsView::FirstCellKey + static_cast<uint32>(Slot) * FMenuOptionsView::CellRowKeys;
			// The row's keys alone give its height, so that the arrow, taller, does not make the cursor's row smaller than the others.
			for (const FDrawPrimitive& Primitive : List.Latest.Primitives)
			{
				if (View.bCells && Primitive.BlendKey >= First && Primitive.BlendKey < First + FMenuOptionsView::CellRowKeys)
				{
					Row->Latest.Primitives.push_back(Primitive);
				}
			}
			Spans[static_cast<std::size_t>(Slot)] = HdPictureBounds(Row->Latest);
			if (bCursorOnCells && Slot == CursorSlot)
			{
				for (const FDrawPrimitive& Primitive : List.Latest.Primitives)
				{
					if (Primitive.BlendKey == FMenuOptionsView::CursorKey)
					{
						Row->Latest.Primitives.push_back(Primitive);
					}
				}
			}
			// Every row as wide, the arrow included.
			if (const std::optional<FDisplayHdRect> Wide = HdPictureBounds(Row->Latest))
			{
				Left = std::min(Left, Wide->X);
				Right = std::max(Right, Wide->X + Wide->Width);
				if (!Spans[static_cast<std::size_t>(Slot)])
				{
					Spans[static_cast<std::size_t>(Slot)] = Wide;
				}
			}
			Rows[static_cast<std::size_t>(Slot)] = Row;
		}
		for (int32 Slot = 0; Slot < MenuGameOptionsRows; ++Slot)
		{
			const std::optional<FDisplayHdRect>& Span = Spans[static_cast<std::size_t>(Slot)];
			Panel.Pictures.push_back({Rows[static_cast<std::size_t>(Slot)], Span ? FDisplayHdRect{Left, Span->Y, Right - Left, Span->Height} : FDisplayHdRect{}});
		}
	}

	FMenuHdOptionsMotion FMenuDisplay::HdOptionsMotion(float Alpha) const
	{
		const FMenuFrame& Shown = Frames[static_cast<std::size_t>(Latest)];
		const FMenuFrame& Before = Frames[static_cast<std::size_t>(1 - Latest)];
		const FMenuOptionsView& View = Shown.OptionsView;
		const FMenuOptionsView& From = bPrevious && Before.OptionsView.bShown ? Before.OptionsView : View;
		const float Elapsed = static_cast<float>(Shown.Number) - 1.0f + Alpha;
		FMenuHdOptionsMotion Motion;
		Motion.Open = From.Open + (View.Open - From.Open) * std::clamp(Alpha, 0.0f, 1.0f);
		Motion.Band = Glide(OptionsBandFrom, OptionsBandTo, Elapsed - static_cast<float>(OptionsBandSince) + 1.0f);
		Motion.Seconds = std::max(0.0f, Elapsed - static_cast<float>(OptionsSince)) / 60.0f;
		return Motion;
	}

	bool FMenuDisplay::ShowsHdRoot(const FFieldRenderOptions& Options, const FHdPanels& Hd) const
	{
		return Options.bHdMenus && Latest >= 0 && Frames[static_cast<std::size_t>(Latest)].Root.bShown && !bGearScene && Hd.Font() != nullptr &&
			MenuHdRootDrawable(Frames[static_cast<std::size_t>(Latest)].Root, *Hd.Font());
	}

	bool FMenuDisplay::IsHdRootPiece(const FMenuRootView& Root, uint32 Key)
	{
		// The gold's window only while it is shown: a command's screen may open a window of the same number after. The play time
		// stays the game's, as some commands' screens keep it.
		// The arc too, which the HD commands cover as they slide away and come back.
		return (Key >= FMenuRootView::FirstPanelKey && Key < FMenuRootView::PanelKeyEnd) ||
			(Key >= FMenuRootView::FirstGoldKey && Key < FMenuRootView::GoldKeyEnd) || (Key >= FMenuRootView::FirstArcKey && Key < FMenuRootView::ArcKeyEnd) ||
			(Root.bResourcesShown && Key >= FMenuRootView::FirstGoldWindowKey && Key < FMenuRootView::GoldWindowKeyEnd);
	}

	float FMenuDisplay::BandAt(float Since) const
	{
		return Glide(BandFrom, BandTo, Since);
	}

	float FMenuDisplay::Glide(float From, int32 To, float Since)
	{
		// Out a little past the row and back, as it settles.
		const float Time = std::clamp(Since / HdBandFrames, 0.0f, 1.0f) - 1.0f;
		constexpr float Overshoot = 1.2f;
		const float Eased = 1.0f + (Overshoot + 1.0f) * Time * Time * Time + Overshoot * Time * Time;
		return From + (static_cast<float>(To) - From) * Eased;
	}

	FMenuHdMotion FMenuDisplay::HdMotion(float Alpha) const
	{
		const FMenuFrame& Shown = Frames[static_cast<std::size_t>(Latest)];
		const FMenuRootView& Root = Shown.Root;
		const FMenuFrame& Before = Frames[static_cast<std::size_t>(1 - Latest)];
		// Between the frame before and the latest, as the rest of the menu is drawn; afresh, the latest as it stands.
		const FMenuRootView& From = bPrevious && Before.Root.bShown ? Before.Root : Root;
		const auto Between = [Alpha](float A, float B) { return A + (B - A) * std::clamp(Alpha, 0.0f, 1.0f); };
		FMenuHdMotion Motion;
		Motion.Commands = Between(static_cast<float>(From.CommandsShown), static_cast<float>(Root.CommandsShown));
		float Widest = 0.0f;
		bool bMembers = false;
		for (std::size_t Slot = 0; Slot < Motion.PanelsIn.size(); ++Slot)
		{
			Motion.PanelsIn[Slot] = Between(From.PanelsIn[Slot], Root.PanelsIn[Slot]);
			if (Root.Members[Slot].Character != FMenuRootView::NoMember)
			{
				Widest = std::max(Widest, Motion.PanelsIn[Slot]);
				bMembers = true;
			}
		}
		const float Elapsed = static_cast<float>(Shown.Number) - 1.0f + Alpha;
		Motion.Resources = Root.bResourcesShown ? std::clamp((Elapsed - static_cast<float>(ResourcesSince) + 1.0f) / HdFadeFrames, 0.0f, 1.0f) : 0.0f;
		// Closing, the commands, gold and time fade as the panels go; going into a command and back, they slide away and come back
		// with them, whole.
		Motion.Fade = Root.bClosing && bMembers ? Widest : 1.0f;
		Motion.Away = !Root.bFirstScreen && bMembers ? 1.0f - Widest : 0.0f;
		Motion.bPlayTime = Root.bFirstScreen;
		Motion.Band = BandAt(Elapsed - static_cast<float>(BandSince) + 1.0f);
		Motion.Seconds = std::max(0.0f, Elapsed - static_cast<float>(RootSince)) / 60.0f;
		return Motion;
	}

	void FMenuDisplay::AddHdRoot(const FFieldRenderOptions& Options, float Alpha, const FDisplayList& List, const FHdPanels& Hd, FDisplayFrame& Frame, bool bHdOptions)
	{
		const FMenuFrame& Shown = Frames[static_cast<std::size_t>(Latest)];
		const FMenuRootView& Root = Shown.Root;
		// Each member's portrait as the game draws it now.
		std::array<std::vector<FDrawPrimitive>, 3> Portraits;
		bool bComplete = true;
		for (std::size_t Slot = 0; Slot < Root.Members.size(); ++Slot)
		{
			const uint8 Character = Root.Members[Slot].Character;
			if (Character == FMenuRootView::NoMember)
			{
				continue;
			}
			const uint32 First = FMenuRootView::FirstPortraitKey(Character);
			for (const FDrawPrimitive& Primitive : List.Latest.Primitives)
			{
				if (Primitive.BlendKey >= First && Primitive.BlendKey < First + FMenuRootView::PortraitKeyCount)
				{
					Portraits[Slot].push_back(Primitive);
				}
			}
			bComplete = bComplete && !Portraits[Slot].empty();
		}
		// The game's shading of the world stays, as it darkens it before the menu opens and until it ends. Going into a command
		// or back, its screen stays too, all of it but the panels, gold and time drawn in HD over it.
		const std::shared_ptr<FDisplayList> Backdrop = Lists.Take();
		Backdrop->Screen = List.Screen;
		Backdrop->Place = List.Place;
		Backdrop->Vram = List.Vram;
		Backdrop->IconVram = List.IconVram;
		Backdrop->Compass.reset();
		Backdrop->bPrevious = false;
		Backdrop->Previous.Primitives.clear();
		Backdrop->Latest.Primitives.clear();
		for (const FDrawPrimitive& Primitive : List.Latest.Primitives)
		{
			if (bHdOptions && IsHdOptionsPiece(Frames[static_cast<std::size_t>(Latest)].OptionsView, Primitive.BlendKey))
			{
				continue;
			}
			if (Root.bFirstScreen ? Primitive.BlendKey == FMenuRootView::BackdropKey : !IsHdRootPiece(Root, Primitive.BlendKey))
			{
				Backdrop->Latest.Primitives.push_back(Primitive);
			}
		}
		Frame.Layers.emplace_back(FDisplayListPart(Backdrop));
		FMenuHdMotion Motion;
		if (Options.bHdMenuMotion)
		{
			// It moves as the game's does, from the opening's first frame to the closing's last: a panel comes in with its portrait.
			Motion = HdMotion(Alpha);
		}
		else
		{
			// Still, it shows once every portrait is there, all of it at once; a portrait the game never draws holds it back a while
			// only. Closing, it goes at once, the game's own menu left out until it ends.
			if (!bRootReady && (bComplete || Shown.Number - RootSince >= HdWaitFrames))
			{
				bRootReady = true;
			}
			if (!bRootReady || Root.bClosing)
			{
				return;
			}
			if (!Root.bFirstScreen)
			{
				// Going into a command and back, the panels are in or out, and the rest with them.
				const FMenuHdMotion Moving = HdMotion(Alpha);
				for (std::size_t Slot = 0; Slot < Motion.PanelsIn.size(); ++Slot)
				{
					Motion.PanelsIn[Slot] = Moving.PanelsIn[Slot] >= 0.5f ? 1.0f : 0.0f;
				}
				Motion.Away = Moving.Away >= 0.5f ? 1.0f : 0.0f;
				Motion.Resources = Root.bResourcesShown ? 1.0f : 0.0f;
				Motion.bPlayTime = false;
			}
		}
		FDisplayHdPanel Panel{std::make_shared<FMenuHdRootScene>(Root, Hd.SharedFont(), 1.0f, Motion), Hd.Atlas(), {}};
		for (std::vector<FDrawPrimitive>& Pieces : Portraits)
		{
			const std::shared_ptr<FDisplayList> Portrait = Lists.Take();
			Portrait->Screen = List.Screen;
			Portrait->Vram = List.Vram;
			Portrait->IconVram = List.IconVram;
			Portrait->Compass.reset();
			Portrait->bPrevious = false;
			Portrait->Previous.Primitives.clear();
			Portrait->Latest.Primitives = std::move(Pieces);
			const std::optional<FDisplayHdRect> Bounds = HdPictureBounds(Portrait->Latest);
			Panel.Pictures.push_back({Portrait, Bounds.value_or(FDisplayHdRect{})});
		}
		Frame.Layers.emplace_back(std::move(Panel));
	}
}
