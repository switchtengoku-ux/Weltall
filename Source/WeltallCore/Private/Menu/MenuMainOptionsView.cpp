#include "Menu/MenuMain.h"

namespace Weltall
{
	static_assert(FMenuOptionsView::FirstKey == MenuBlendKey::Options && FMenuOptionsView::KeyEnd == MenuBlendKey::Options + 0x100 &&
		FMenuOptionsView::FirstWindowKey == MenuBlendKey::Windows + 3 * 0x10 && FMenuOptionsView::WindowKeyEnd == MenuBlendKey::Windows + 5 * 0x10,
		"The options view names the pieces the screen keys, and its list and help windows (3 and 4).");
	static_assert(FMenuOptionsView::PictureKey == MenuBlendKey::Options + 0x53 && FMenuOptionsView::CursorKey == MenuBlendKey::Options + 0x50,
		"The options view names the help's picture's key and the arrow's.");
	static_assert(FMenuOptionsView::FirstCellKey == MenuBlendKey::Options + 0x60 &&
			FMenuOptionsView::FirstCellKey + FMenuOptionsView::CellRowKeys * FMenuOptionsScreen::Rows <= FMenuOptionsView::KeyEnd,
		"The options view names its rows' pictures of keys' keys, within its own.");
	static_assert(FMenuOptionsView::FirstMenuWindowKey == MenuBlendKey::Windows && FMenuOptionsView::MenuWindowKeyEnd == MenuBlendKey::Windows + 2 * 0x10 &&
		FMenuOptionsView::FirstMenuPieceKey == MenuBlendKey::Resources && FMenuOptionsView::MenuPieceKeyEnd == MenuBlendKey::Arc + 0x100,
		"The options view names the Normal Menu's gold and time windows (0 and 1), its gold and time, and its arc.");

	void FMenuMain::FillOptionsView()
	{
		FMenuOptionsView& View = Drawn.OptionsView;
		const FMenuOptionsState& State = OptionsState;
		View.bShown = false;
		if (!Options.bShown)
		{
			return;
		}
		View.bShown = true;
		View.bCells = false;
		View.bOverNormalMenu = Request.Mode == EMenuMode::Normal;
		View.Open = LayerOpenness();
		View.Title = State.Title;
		View.Page = State.bSinglePage ? 0 : State.Turned;
		View.Pages = State.bSinglePage ? 0 : TurnedPages();
		View.Rows.resize(State.Rows.size());
		for (std::size_t Index = 0; Index < State.Rows.size(); ++Index)
		{
			const FSettingsRow& Row = State.Rows[Index];
			View.Rows[Index] = {Row.Label, Row.Value, Row.bHeading, Row.bReadOnly, Row.bTyping, !Row.Cells.empty()};
			View.bCells = View.bCells || !Row.Cells.empty();
		}
		View.bPicture = Options.bPictureShown;
		View.Row = State.Row;
		View.Top = State.Top;
		View.Help = State.Row >= 0 && State.Row < static_cast<int32>(State.Rows.size()) ? State.Rows[static_cast<std::size_t>(State.Row)].Help
																						 : std::array<std::string, 3>{};
	}
}
