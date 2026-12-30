#include "Menu/MenuMain.h"

#include "Input/ButtonGlyphs.h"
#include "Menu/MenuAssetPages.h"
#include "Menu/MenuButtonIcons.h"
#include "Menu/OptionsText.h"
#include "Textures/TexturePackChoices.h"

namespace Weltall
{
	bool FMenuMain::OnAssetsPage() const
	{
		return OptionsState.bAssetsOpened;
	}

	namespace
	{
		/** The menus' logical Triangle and Square, which move a texture pack up and down the order. */
		constexpr uint16 PackUpRole = 0x10;
		constexpr uint16 PackDownRole = 0x80;
	}

	std::string FMenuMain::MenuRoleKey(uint16 Role) const
	{
		// What the player presses for it on the device they used last: the key's label, or the controller's symbol.
		const IMenuKeys* Keys = Services.Keys;
		const bool bKeyboard = Keys == nullptr || Keys->LastFamily() == EInputFamily::KeyboardAndMouse;
		const EButtonIconSet Set = bKeyboard ? EButtonIconSet::Keyboard : ControllerIconSet(OptionsState.Settings.Controls.ControllerIcons, Keys->GamepadIcons());
		return ButtonGlyph(MenuRoleButton(Role, false), OptionsState.Settings.Controls, Set).Icon;
	}

	void FMenuMain::FillAssetRows()
	{
		const FMenuAssetProgress Progress = Services.Settings->Assets()->Progress();
		OptionsState.AssetRevision = Progress.Revision;
		OptionsState.Title = std::string(OptionsText::Titles::Assets);
		OptionsState.AssetPacks = RankedPacks(Services.Settings->Assets()->TexturePacks(), ReadPackNames(OptionsState.Settings.PacksOrder));
		OptionsState.Rows = AssetSettingsRows(OptionsState.Settings, Progress, OptionsState.AssetPacks, MenuRoleKey(PackUpRole), MenuRoleKey(PackDownRole));
	}

	bool FMenuMain::RefreshAssetProgress()
	{
		if (OptionsState.AssetRevision == Services.Settings->Assets()->Progress().Revision) { return false; }
		FillAssetRows();
		return true;
	}

	bool FMenuMain::StepAssetOption()
	{
		FMenuOptionsState& State = OptionsState;
		if (State.Row == AssetRow::External) { State.Settings.bExternalAssets = !State.Settings.bExternalAssets; }
		else if (State.Row == AssetRow::Capture) { State.Settings.bCaptureTextures = !State.Settings.bCaptureTextures; }
		else if (bool* Shown = AssetRowPackKind(State.Settings.PackKinds, State.Row)) { *Shown = !*Shown; }
		else if (const std::optional<std::string> Pack = AssetRowPack(State.AssetPacks, State.Row))
		{
			State.Settings.PacksOff = WritePackNames(SwitchPackName(ReadPackNames(State.Settings.PacksOff), *Pack));
		}
		else { return false; }
		Services.Settings->Change(State.Settings);
		FillAssetRows();
		return true;
	}

	bool FMenuMain::MoveAssetPack(int32 Direction)
	{
		FMenuOptionsState& State = OptionsState;
		const std::optional<std::string> Pack = AssetRowPack(State.AssetPacks, State.Row);
		if (!Pack) { return false; }
		std::vector<std::string> Moved = MovePackName(State.AssetPacks, *Pack, Direction);
		if (Moved == State.AssetPacks) { return false; }
		// The whole order is kept, so a pack added later comes after the ones the player placed.
		State.Settings.PacksOrder = WritePackNames(Moved);
		Services.Settings->Change(State.Settings);
		FillAssetRows();
		State.Row += Direction;
		return true;
	}

	bool FMenuMain::ActivateAssetOption()
	{
		const int32 Row = OptionsState.Row;
		if (Row == AssetRow::External || Row == AssetRow::Capture || AssetRowPackKind(OptionsState.Settings.PackKinds, Row) != nullptr
			|| AssetRowPack(OptionsState.AssetPacks, Row)) { return StepAssetOption(); }
		const std::optional<EAssetExportKind> Kind = AssetRowExport(Row);
		if (!Kind) { return false; }
		IMenuAssets& Assets = *Services.Settings->Assets();
		const FMenuAssetProgress Progress = Assets.Progress();
		if (Progress.State == EAssetExportState::Running)
		{
			if (Progress.Kind != *Kind) { return false; }
			Assets.CancelExport();
			FillAssetRows();
			return true;
		}
		const bool bStarted = Assets.StartExport(*Kind);
		FillAssetRows();
		return bStarted;
	}
}
