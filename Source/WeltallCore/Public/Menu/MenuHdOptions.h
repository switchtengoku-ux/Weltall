#pragma once

#include "Display/DisplayHdPanel.h"
#include "Display/HdFont.h"
#include "Foundation/Types.h"
#include "Menu/MenuOptionsView.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/** Where the options screen's parts stand as they move, between the menu's frames: by default, open and still. */
	struct FMenuHdOptionsMotion
	{
		/** The screen from away (0) to open (1). */
		float Open = 1.0f;
		/** The row the cursor's band stands on, between two as it glides; below 0, the view's own. */
		float Band = -1.0f;
		/** Seconds the screen has been shown, for the pointer's slow sway. */
		float Seconds = 0.0f;
	};

	/** The rows the HD options screen shows at once, and the first of them for View: the game's seven and some around them. */
	inline constexpr int32 MenuHdOptionsRows = 11;
	/** The rows the game's options screen shows at once. */
	inline constexpr int32 MenuGameOptionsRows = 7;
	/** The rows the HD screen shows for View: the game's seven on a page of keys, whose pictures the game draws for those only. */
	WELTALLCORE_API int32 MenuHdOptionsVisible(const FMenuOptionsView& View);
	WELTALLCORE_API int32 MenuHdOptionsTop(const FMenuOptionsView& View);

	/** Whether Font has every character the view shows, in the faces the scene draws it with. */
	WELTALLCORE_API bool MenuHdOptionsDrawable(const FMenuOptionsView& View, const FHdFont& Font);

	/** Text cut into lines no wider than Width at Pixels high in a face of Font, at spaces (a word longer than a line alone). */
	WELTALLCORE_API std::vector<std::string> MenuHdWrap(const FHdFont& Font, int32 FaceIndex, float Pixels, float Width, std::string_view Text);

	/**
	 * The options screen in HD over a picture area Width x Height pixels: a header with the page's title and its place among
	 * the pages, its rows in two columns with the cursor's band, a scroll bar, and the help of the cursor's row. Where the view
	 * has a picture beside the help, Picture (if given) gets its place, at the help's left; on a page of keys, Cells gets
	 * each of the game's seven rows' place for its pictures of keys.
	 */
	WELTALLCORE_API void BuildMenuHdOptions(const FMenuOptionsView& View, const FMenuHdOptionsMotion& Motion, const FHdFont& Font, float Width, float Height,
		std::vector<FDisplayHdQuad>& Quads, std::optional<FDisplayHdRect>* Picture = nullptr,
		std::array<std::optional<FDisplayHdRect>, MenuGameOptionsRows>* Cells = nullptr);

	/** The options screen as an HD panel lays it out (FDisplayHdPanel), the help's picture its one picture. */
	class FMenuHdOptionsScene final : public IDisplayHdScene
	{
	public:
		FMenuHdOptionsScene(const FMenuOptionsView& InView, std::shared_ptr<const FHdFont> InFont, const FMenuHdOptionsMotion& InMotion)
			: View(InView), Font(std::move(InFont)), Motion(InMotion)
		{
		}

		WELTALLCORE_API void Lay(float Width, float Height, FDisplayHdLaid& Laid) const override;

	private:
		FMenuOptionsView View;
		std::shared_ptr<const FHdFont> Font;
		FMenuHdOptionsMotion Motion;
	};
}
