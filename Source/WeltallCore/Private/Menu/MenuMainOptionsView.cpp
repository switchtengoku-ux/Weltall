#include "Menu/MenuMain.h"

namespace Weltall
{
	static_assert(FMenuOptionsView::FirstKey == MenuBlendKey::Options && FMenuOptionsView::KeyEnd == MenuBlendKey::Options + 0x100 &&
		FMenuOptionsView::FirstWindowKey == MenuBlendKey::Windows + 3 * 0x10 && FMenuOptionsView::WindowKeyEnd == MenuBlendKey::Windows + 5 * 0x10,
		"The options view names the pieces the screen keys, and its list and help windows (3 and 4).");
	static_assert(FMenuOptionsView::FirstMenuWindowKey == MenuBlendKey::Windows && FMenuOptionsView::MenuWindowKeyEnd == MenuBlendKey::Windows + 2 * 0x10 &&
		FMenuOptionsView::FirstMenuPieceKey == MenuBlendKey::Resources && FMenuOptionsView::MenuPieceKeyEnd == MenuBlendKey::Arc + 0x100,
		"The options view names the Normal Menu's gold and time windows (0 and 1), its gold and time, and its arc.");

	void FMenuMain::FillOptionsView()
	{
		FMenuOptionsView& View = Drawn.OptionsView;
		const FMenuOptionsState& State = OptionsState;
		View.bShown = false;
		// A page of plain rows: the pages with pictures, keys or saves of their own, and a value being typed, stay the game's.
		if (!Options.bShown || OnSavesPages() || OnControlsPage() || OnAchievementsPages() || OnAssetsPage())
		{
			return;
		}
		for (const FSettingsRow& Row : State.Rows)
		{
			if (!Row.Cells.empty() || Row.bTyping)
			{
				return;
			}
		}
		View.bShown = true;
		View.bOverNormalMenu = Request.Mode == EMenuMode::Normal;
		View.Open = LayerOpenness();
		View.Title = State.Title;
		View.Page = State.bSinglePage ? 0 : State.Turned;
		View.Pages = State.bSinglePage ? 0 : TurnedPages();
		View.Rows.resize(State.Rows.size());
		for (std::size_t Index = 0; Index < State.Rows.size(); ++Index)
		{
			const FSettingsRow& Row = State.Rows[Index];
			View.Rows[Index] = {Row.Label, Row.Value, Row.bHeading, Row.bReadOnly};
		}
		View.Row = State.Row;
		View.Top = State.Top;
		View.Help = State.Row >= 0 && State.Row < static_cast<int32>(State.Rows.size()) ? State.Rows[static_cast<std::size_t>(State.Row)].Help
																						 : std::array<std::string, 3>{};
	}
}
