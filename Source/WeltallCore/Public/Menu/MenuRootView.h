#pragma once

#include "Foundation/Types.h"

#include <array>
#include <string>

namespace Weltall
{
	/**
	 * What the Normal Menu's first screen shows while it waits on its commands, read after the frame's
	 * update for a display that draws the screen in its own way (FMenuHdScene): nothing here changes what
	 * the menu does. Shown too while the menu opens onto it (bOpening) and closes from it (bClosing), not while it arranges the
	 * party or runs a command.
	 */
	struct FMenuRootView
	{
		static constexpr uint8 NoMember = 0xFF;
		/** Exit, File, Gear, Abilities, Items, Equip, Status and the port's Options, from the bottom. */
		static constexpr int32 CommandCount = 8;

		struct FMember
		{
			uint8 Character = NoMember;
			/** As the menu shows it ("Id" when Fei is drawn so). */
			std::string Name;
			uint8 Level = 0;
			uint16 Hp = 0;
			uint16 MaxHp = 0;
			uint16 Ep = 0;
			uint16 MaxEp = 0;
			uint32 ExpToNext = 0;
		};

		/** The blend keys of the menu's backdrop and of a member's portrait pieces, which a display that draws the screen tells apart (MenuBlendKey). */
		static constexpr uint32 BackdropKey = 1;
		static constexpr uint32 PortraitKeyCount = 0x10;
		static constexpr uint32 FirstPortraitKey(uint8 Character) { return 0x1000 + static_cast<uint32>(Character) * 0x100; }
		/**
		 * Every key of the members' panels, and of the gold and its window (the menu's first). The play time, which a command's
		 * screen may keep, follows the gold's keys.
		 */
		static constexpr uint32 FirstPanelKey = 0x1000;
		static constexpr uint32 PanelKeyEnd = 0x2000;
		static constexpr uint32 FirstGoldKey = 0x2000;
		static constexpr uint32 GoldKeyEnd = 0x2020;
		static constexpr uint32 FirstGoldWindowKey = 0x100;
		static constexpr uint32 GoldWindowKeyEnd = 0x110;
		/** Every key of the commands' arc: its labels and orbs. */
		static constexpr uint32 FirstArcKey = 0x2100;
		static constexpr uint32 ArcKeyEnd = 0x2200;

		bool bShown = false;
		/**
		 * The first screen itself, opening or closing: else the menu goes into a command or comes back from it, its panels sliding
		 * over the command's own screen, which stays the game's.
		 */
		bool bFirstScreen = true;
		/** The menu opens onto the screen: its commands and panels still coming in, as the game draws them. */
		bool bOpening = false;
		/** The menu closes from the screen: its panels going out, as the game draws them, until it ends. */
		bool bClosing = false;
		/** The commands revealed as the menu opens, from Exit up: all of them once it has. */
		int32 CommandsShown = CommandCount;
		/** How far each slot's panel stands in, as it slides: 0 out to the right, 1 in its place. */
		std::array<float, 3> PanelsIn{1.0f, 1.0f, 1.0f};
		/** The gold and the play time are shown: the panels are in. */
		bool bResourcesShown = true;
		/** The command under the cursor, 0 (Exit) to 7 (Options). */
		int32 Command = 0;
		/** Gear can be chosen: a member has a gear. */
		bool bGearCommand = true;
		/** The disc is the French translation: the labels follow it. */
		bool bFrench = false;
		/** The commands' names as the game shows them, Exit to Status, then the port's Options: empty without the game's. */
		std::array<std::string, CommandCount> Labels{};
		std::array<FMember, 3> Members{};
		uint32 Gold = 0;
		/** In vertical blanks, 60 a second. */
		uint32 PlayTime = 0;
	};
}
