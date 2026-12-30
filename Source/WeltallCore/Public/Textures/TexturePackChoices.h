#pragma once

#include "Foundation/Types.h"

#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/**
	 * The pack a file found below a textures folder belongs to (FFoundTextureFile::Within): the folder or zip at the
	 * folder's top, a zip's ".zip" left out, as the list of mods names it (FModItem::Name). Empty for a file at the top
	 * itself, which belongs to no pack.
	 */
	WELTALLCORE_API std::string_view TexturePackOf(std::string_view Within);

	/** Names of packs as the settings keep them on one line: separated by "|", the spaces about each left out, empty ones dropped. */
	WELTALLCORE_API std::vector<std::string> ReadPackNames(std::string_view Text);
	WELTALLCORE_API std::string WritePackNames(std::span<const std::string> Names);

	/** Whether Name is among Names, the case of their letters aside, as Windows' folder names are. */
	WELTALLCORE_API bool HasPackName(std::span<const std::string> Names, std::string_view Name);

	/** Names with Name turned off or back on, the order of the others kept. */
	WELTALLCORE_API std::vector<std::string> SwitchPackName(std::vector<std::string> Names, std::string_view Name);

	/**
	 * Where a pack stands in the player's order (FPlayerSettings::PacksOrder): its place there, or past every listed one
	 * where it is not listed. Where two packs give the same picture, the one standing first is used.
	 */
	WELTALLCORE_API int32 PackRank(std::span<const std::string> Order, std::string_view Pack);

	/** Packs in the player's order: the listed ones first as listed, then the others in the order they came. */
	WELTALLCORE_API std::vector<std::string> RankedPacks(std::vector<std::string> Packs, std::span<const std::string> Order);

	/** Ranked with Name one place up (Direction -1) or down (1); the same where it cannot move. */
	WELTALLCORE_API std::vector<std::string> MovePackName(std::vector<std::string> Ranked, std::string_view Name, int32 Direction);

	/**
	 * The packs at the top of a textures folder, as TexturePackOf names them, sorted by name: its folders, but the
	 * originals and hidden ones, and its zips, linked ones too. A folder and a zip of the same name are one pack.
	 */
	WELTALLCORE_API std::vector<std::string> TexturePacksIn(const std::filesystem::path& Folder);
}
