#pragma once

#include "Foundation/Types.h"

#include <array>
#include <string>
#include <vector>

namespace Weltall
{
	/**
	 * What the options screen shows on a page of plain rows, read after the frame's update for a display that draws it in
	 * its own way (FMenuHdOptionsScene): nothing here changes what the menu does. Its pages of keys, saves, achievements and
	 * texture packs, and a value being typed, are left to the game's own drawing (bShown false).
	 */
	struct FMenuOptionsView
	{
		struct FRow
		{
			std::string Label;
			std::string Value;
			/** A heading over the rows after it, which the cursor passes over. */
			bool bHeading = false;
			/** A row shown as it is, which the cursor passes over too. */
			bool bReadOnly = false;
		};

		/** The keys of the game's own pieces the view stands for (its text, hints, cursor and knob), and of its two windows. */
		static constexpr uint32 FirstKey = 0x2200;
		static constexpr uint32 KeyEnd = 0x2300;
		static constexpr uint32 FirstWindowKey = 0x130;
		static constexpr uint32 WindowKeyEnd = 0x150;
		/** Over the Normal Menu, its gold and time windows, and its gold, time and arc (dimmed), which the HD screen covers. */
		static constexpr uint32 FirstMenuWindowKey = 0x100;
		static constexpr uint32 MenuWindowKeyEnd = 0x120;
		static constexpr uint32 FirstMenuPieceKey = 0x2000;
		static constexpr uint32 MenuPieceKeyEnd = 0x2200;

		bool bShown = false;
		/** The screen is open over the Normal Menu (its eighth orb), not the title's. */
		bool bOverNormalMenu = false;
		/** How far the screen's layer has turned in, from 0 (away) to 1 (open). */
		float Open = 0.0f;
		std::string Title;
		/** The page among those L1 and R1 turn, from 0; none for a page of its own. */
		int32 Page = 0;
		int32 Pages = 0;
		std::vector<FRow> Rows;
		/** The row under the cursor, and the first of the seven rows the game shows. */
		int32 Row = 0;
		int32 Top = 0;
		/** The cursor's row's help, in the game's three pieces. */
		std::array<std::string, 3> Help{};
	};
}
