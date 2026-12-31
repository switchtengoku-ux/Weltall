#pragma once

#include "Display/DisplayFrame.h"
#include "Display/DisplayPool.h"
#include "Field/FieldFrame.h"
#include "Field/FieldGearDrawing.h"
#include "Field/FieldRenderOptions.h"
#include "Field/FieldScene.h"
#include "Foundation/Result.h"
#include "Menu/MenuButtonIcons.h"
#include "Menu/MenuDrawing.h"
#include "Menu/MenuHdOptions.h"
#include "Menu/MenuHdScene.h"
#include "Menu/MenuPrimitive.h"
#include "Scene/FieldSceneDraw.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Weltall
{
	class FGearModels;
	class FHdPanels;
	class FGearShopModel;
	class FMenuProgram;
	class FMenuSpriteSheet;
	class IButtonGlyphs;
	class IDisplayDevice;

	/**
	 * The Menu program shown at the display's rate: its 2D layer and 3D layer drawn between its latest two frames
	 * (FMenuDrawBuilder: the layer's turn and flight in floating point, what moves by its blend key), over the picture it was
	 * opened over, textured from the menu's own VRAM. The gear shop's screen is black instead, its gear drawn under the menu as
	 * the field draws its gears (under the field's options), between the same two frames. Its button pictures show the player's
	 * own buttons (FMenuButtonIcons).
	 */
	class FMenuDisplay
	{
	public:
		WELTALLCORE_API explicit FMenuDisplay(IDisplayDevice& InDevice);
		WELTALLCORE_API ~FMenuDisplay();

		/**
		 * After each of the menu's frames: its latest frame and VRAM. A menu opened afresh starts a new pair of frames. The
		 * reason where the gear shop's gear cannot be drawn: the frame is without it.
		 */
		WELTALLCORE_API std::optional<FError> Follow(const FMenuProgram& Menu, const FFieldRenderOptions& Options);

		/** No menu runs: the next one starts afresh. */
		WELTALLCORE_API void Reset();

		/** Whether the menus draw past the 320 x 224 screen's edges where the display shows them (FMenuDrawBuilder::bWideDrawingArea). */
		void SetWideDrawingArea(bool bWide) { Builder.bWideDrawingArea = bWide; }

		/** Whether the game has the Japanese commands (FKernelPad::HasJapaneseCommands): its roles' buttons and its sheet's pictures. */
		void SetJapaneseCommands(bool bInJapaneseCommands)
		{
			bJapaneseCommands = bInJapaneseCommands;
			Icons.SetJapaneseCommands(bInJapaneseCommands);
		}

		/** Whether its latest frame shows the Normal Menu's first screen in HD (Capture): the picture under it then leaves out the compass. */
		WELTALLCORE_API bool ShowsHdRoot(const FFieldRenderOptions& Options, const FHdPanels& Hd) const;

		/** The menu's frames the HD first screen waits for a portrait the game does not draw before it shows without it. */
		static constexpr uint32 HdWaitFrames = 30;
		/** The menu's frames the gold and time take to fade in, and the cursor's band to glide to a command. */
		static constexpr float HdFadeFrames = 8.0f;
		static constexpr float HdBandFrames = 5.0f;

		/** Where the first screen's parts stand Alpha of the way from the frame before the latest to the latest (it has a frame). */
		WELTALLCORE_API FMenuHdMotion HdMotion(float Alpha) const;

		/** Whether its latest frame shows the options screen in HD: a page of plain rows whose every letter the font has. */
		WELTALLCORE_API bool ShowsHdOptions(const FFieldRenderOptions& Options, const FHdPanels& Hd) const;
		/** Where the options screen's parts stand Alpha of the way from the frame before the latest to the latest (it has a frame). */
		WELTALLCORE_API FMenuHdOptionsMotion HdOptionsMotion(float Alpha) const;

		/** Whether it has a frame to show. */
		bool HasFrame() const { return Latest >= 0; }
		/** Whether it is drawn over the picture it was opened over: the gear shop's screen is all its own. */
		bool IsOverPicture() const { return !bGearScene || !GearMesh; }

		/**
		 * Adds to Frame what the display shows Alpha of the way from the menu's frame before its latest to the latest, the
		 * player's buttons as Glyphs shows them (none: the game's pictures); nothing before its first. With the HD menus on
		 * and a font in Hd, the Normal Menu's first screen is drawn in HD instead (FMenuHdRootScene), the game's portraits in it.
		 */
		WELTALLCORE_API void Capture(const FFieldRenderOptions& Options, const IButtonGlyphs* Glyphs, float Alpha, const FHdPanels& Hd, FDisplayFrame& Frame);

	private:
		/** The gear shop's gear in the frame kept at Next: its drawing evaluated, the mesh made again when its models change. */
		/**
		 * The latest frame's first screen in HD over Frame, List's backdrop and portraits taken apart, the rest of it left out.
		 * Moving with the game's (FFieldRenderOptions::bHdMenuMotion), Alpha of the way from the frame before; else still, once the
		 * game draws every member's portrait and until it closes.
		 */
		void AddHdRoot(const FFieldRenderOptions& Options, float Alpha, const FDisplayList& List, const FHdPanels& Hd, FDisplayFrame& Frame, bool bHdOptions);
		/** The Controls page's pictures of keys from List, one picture a row of the game's seven, after the help's in Panel. */
		void AddHdOptionsCells(const FMenuOptionsView& View, const FDisplayList& List, FDisplayHdPanel& Panel);
		/** List without the pieces the HD options screen draws itself, as a list of its own. */
		std::shared_ptr<FDisplayList> WithoutHdOptions(const FDisplayList& List);
		/** Whether a piece of the game's menu, by its key, is one the HD options screen draws itself: its windows, text, cursor and knob. */
		static bool IsHdOptionsPiece(const FMenuOptionsView& View, uint32 Key);
		/** Whether a piece of the game's menu, by its key, is one the HD first screen draws itself: a panel's, the gold's or time's. */
		static bool IsHdRootPiece(const FMenuRootView& Root, uint32 Key);
		/** The command the cursor's band stands on, Since frames after it set out for BandTo. */
		float BandAt(float Since) const;
		/** From From to To, Since frames after it set out: out a little past To and back, as it settles. */
		static float Glide(float From, int32 To, float Since);
		std::optional<FError> FollowGear(const FGearShopModel& Model, const FMenuFrame& Snapshot, const FFieldRenderOptions& Options, std::size_t Next);

		IDisplayDevice& Device;
		std::shared_ptr<IDisplayVram> Vram;
		const FVram* SourceVram = nullptr;
		/** The last two frames: the latest, and the one before it the display draws from. */
		std::array<FMenuFrame, 2> Frames;
		int32 Latest = -1;
		bool bPrevious = false;
		/** The number of the menu's frame from which the first screen has been shown (FMenuRootView::bShown) without a break. */
		uint32 RootSince = 0;
		/** Every portrait has been there, for the first screen shown since RootSince: it shows from then. */
		bool bRootReady = false;
		/** The cursor's band glides from BandFrom to BandTo's command from the menu's frame BandSince. */
		float BandFrom = 0.0f;
		int32 BandTo = 0;
		uint32 BandSince = 0;
		/** The gold and time shown since the menu's frame ResourcesSince, as the latest frame had them. */
		uint32 ResourcesSince = 0;
		bool bResourcesWere = false;
		/** The options screen shown since the menu's frame OptionsSince; its band glides from OptionsBandFrom to OptionsBandTo's row from OptionsBandSince. */
		uint32 OptionsSince = 0;
		float OptionsBandFrom = 0.0f;
		int32 OptionsBandTo = 0;
		uint32 OptionsBandSince = 0;
		FMenuDrawBuilder Builder;
		/** The player's button icons: the menus' sheet they swap the game's own symbols from, the port's pictures and their VRAM on the GPU. */
		bool bJapaneseCommands = false;
		const FMenuSpriteSheet* Sheet = nullptr;
		FMenuButtonIcons Icons;
		std::shared_ptr<IDisplayVram> IconVram;
		/** The gear shop's gear in the same two frames, and the mesh of its models (no scenery), which the display frames share. */
		bool bGearScene = false;
		std::array<FFieldFrame, 2> GearFrames;
		FFieldScene NoScenery;
		std::shared_ptr<const IDisplaySceneMesh> GearMesh;
		const FGearModels* MeshModels = nullptr;
		std::vector<FFieldGearLayoutItem> GearLayout;
		TDisplayPool<FDisplayList> Lists;
		TDisplayPool<FFieldSceneDraw> Draws;
	};
}
