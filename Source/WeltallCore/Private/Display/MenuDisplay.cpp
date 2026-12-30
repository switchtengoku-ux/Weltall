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
		}
		FMenuFrame& Kept = Frames[static_cast<std::size_t>(Next)];
		Kept.Primitives.assign(Snapshot.Primitives.begin(), Snapshot.Primitives.end());
		AddStorePairHint(Snapshot.Stores, Menu.Resources().Sheet(), Kept.Primitives);
		Kept.Layer = Snapshot.Layer;
		Kept.Gear = Snapshot.Gear;
		Kept.Keys = Snapshot.Keys;
		Kept.Root = Snapshot.Root;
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
		if (ShowsHdRoot(Options, Hd))
		{
			AddHdRoot(Frames[Now], *List, Hd, Frame);
			return;
		}
		Frame.Layers.emplace_back(FDisplayListPart(List));
	}

	bool FMenuDisplay::ShowsHdRoot(const FFieldRenderOptions& Options, const FHdPanels& Hd) const
	{
		return Options.bHdMenus && Latest >= 0 && Frames[static_cast<std::size_t>(Latest)].Root.bShown && !bGearScene && Hd.Font() != nullptr;
	}

	void FMenuDisplay::AddHdRoot(const FMenuFrame& Shown, const FDisplayList& List, const FHdPanels& Hd, FDisplayFrame& Frame)
	{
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
		// The game's shading of the world stays, as it darkens it before the menu opens and until it ends.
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
			if (Primitive.BlendKey == FMenuRootView::BackdropKey)
			{
				Backdrop->Latest.Primitives.push_back(Primitive);
			}
		}
		Frame.Layers.emplace_back(FDisplayListPart(Backdrop));
		// It shows once every portrait is there, all of it at once; a portrait the game never draws holds it back a while only.
		// Closing, it goes at once, the game's own menu left out until it ends.
		if (!bRootReady && (bComplete || Shown.Number - RootSince >= HdWaitFrames))
		{
			bRootReady = true;
		}
		if (!bRootReady || Root.bClosing)
		{
			return;
		}
		FDisplayHdPanel Panel{std::make_shared<FMenuHdRootScene>(Root, Hd.SharedFont()), Hd.Atlas(), {}};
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
