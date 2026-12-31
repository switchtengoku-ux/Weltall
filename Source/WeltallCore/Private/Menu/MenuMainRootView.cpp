#include "Foundation/LittleEndian.h"
#include "Game/GameState.h"
#include "Game/GameStateLayout.h"
#include "Menu/MenuMain.h"
#include "Text/MesCharacters.h"
#include "Text/MesFont.h"
#include "Text/MesText.h"

namespace Weltall
{
	static_assert(FMenuRootView::BackdropKey == MenuBlendKey::Background && FMenuRootView::FirstPortraitKey(0) == MenuBlendKey::Panels &&
			FMenuRootView::FirstPanelKey == MenuBlendKey::Panels && FMenuRootView::FirstGoldKey == MenuBlendKey::Resources &&
			FMenuRootView::FirstGoldWindowKey == MenuBlendKey::Windows && FMenuRootView::FirstArcKey == MenuBlendKey::Arc,
		"A display keeps the backdrop and the portraits by the keys the menu gives them.");

	void FMenuMain::FillRootView()
	{
		FMenuRootView& Root = Drawn.Root;
		// The screen standing still, its commands lit and its panels in, or the menu opening onto it: anything else is drawn as
		// the game draws it.
		const bool bFirst = bOpening || bClosing || (bAtRoot && Flags[MenuFlag::Commands] != 0 && !Arc.bDimmed);
		// Going into a command or back, the panels slide over its screen while the game draws them; not as the party is arranged.
		const bool bPanels = Flags[0] != 0 || Flags[1] != 0 || Flags[2] != 0;
		Root.bShown = Request.Mode == EMenuMode::Normal && (bFirst || (bPanels && !bArranging));
		Root.bFirstScreen = bFirst;
		Root.bOpening = Root.bShown && bOpening;
		Root.bClosing = Root.bShown && bClosing;
		if (!Root.bShown)
		{
			return;
		}
		const FGameState& Game = *Services.Game;
		Root.CommandsShown = bOpening && bRevealingCommands ? CommandsRevealed : FMenuRootView::CommandCount;
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			// Still revealing the arc, the panels have not set out: their slides stand as they were left.
			Root.PanelsIn[static_cast<std::size_t>(Slot)] = bOpening && bRevealingCommands ? 0.0f : PartyPanelIn(Slot);
		}
		Root.bResourcesShown = Flags[MenuFlag::Gold] != 0;
		Root.Command = Command;
		Root.bGearCommand = MembersWithGears != 0;
		Root.bFrench = Resources.IsFrench();
		// The game's own names of its commands, in its language (the arc's labels); the port's Options is drawn as "Options" in each.
		const FMesCharacters& Characters = FMesCharacters::Of(Services.Text.Font->Encoding());
		const std::array<uint8, 8>& Labels = Resources.Main().MainLabels;
		for (int32 Shown = 0; Shown + 1 < FMenuRootView::CommandCount; ++Shown)
		{
			Root.Labels[static_cast<std::size_t>(Shown)] = MesTextOfCodes(Resources.Text().String(Labels[static_cast<std::size_t>(Shown)]), Characters);
		}
		Root.Labels[FMenuRootView::CommandCount - 1] = "Options";
		Root.Gold = Game.Gold();
		Root.PlayTime = Game.PlayTime();
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			FMenuRootView::FMember& Shown = Root.Members[static_cast<std::size_t>(Slot)];
			const uint8 Character = Member(Slot);
			// Opening or closing, the panels slide: their members are shown all the same.
			if (Character == FGameState::EmptySlot || (Flags[static_cast<std::size_t>(Slot)] == 0 && !bOpening && !bClosing))
			{
				Shown = {};
				continue;
			}
			// The panel's own numbers (DrawPartyPanel).
			const std::span<const uint8> Record =
				Game.Block().subspan(GameStateLayout::CharactersOffset + static_cast<std::size_t>(Character) * GameStateLayout::CharacterSize, GameStateLayout::CharacterSize);
			Shown.Character = Character;
			Shown.Name = MesTextOfCodes(ShownName(Character));
			Shown.Level = Record[GameStateLayout::Character::Level];
			Shown.Hp = LittleEndian::ReadU16(Record, GameStateLayout::Character::Hp);
			Shown.MaxHp = LittleEndian::ReadU16(Record, GameStateLayout::Character::MaxHp);
			Shown.Ep = LittleEndian::ReadU16(Record, GameStateLayout::Character::Ep);
			Shown.MaxEp = LittleEndian::ReadU16(Record, GameStateLayout::Character::MaxEp);
			Shown.ExpToNext = LittleEndian::ReadU32(Record, GameStateLayout::Character::ExpToNext);
		}
	}
}
