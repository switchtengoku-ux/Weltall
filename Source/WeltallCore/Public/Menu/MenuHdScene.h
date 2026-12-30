#pragma once

#include "Display/DisplayHdPanel.h"
#include "Display/HdFont.h"
#include "Foundation/Types.h"
#include "Menu/MenuRootView.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/**
	 * The Normal Menu's first screen drawn in HD over the game's world: its commands, its party's panels, its gold and
	 * time, in the display's own pixels. Back lies under the portraits, which the game's own pictures fill (Portraits), and
	 * Front over them.
	 */
	struct FMenuHdScene
	{
		std::vector<FDisplayHdQuad> Back;
		std::vector<FDisplayHdQuad> Front;
		std::array<std::optional<FDisplayHdRect>, 3> Portraits{};
	};

	/**
	 * The scene of Root over a picture area Width x Height pixels: a centred zone at most 2.4 times as wide as high, 3%
	 * margins, sizes for 1080 rows scaled to the area.
	 */
	WELTALLCORE_API void BuildMenuHdScene(const FMenuRootView& Root, const FHdFont& Font, float Width, float Height, FMenuHdScene& Scene);

	/**
	 * The first screen as an HD panel lays it out (FDisplayHdPanel): its pictures are the members' portraits, by their slots.
	 * Opacity from 0 to 1 fades it in.
	 */
	class FMenuHdRootScene final : public IDisplayHdScene
	{
	public:
		FMenuHdRootScene(const FMenuRootView& InRoot, std::shared_ptr<const FHdFont> InFont, float InOpacity = 1.0f)
			: Root(InRoot), Font(std::move(InFont)), Opacity(InOpacity)
		{
		}

		WELTALLCORE_API void Lay(float Width, float Height, FDisplayHdLaid& Laid) const override;

	private:
		FMenuRootView Root;
		std::shared_ptr<const FHdFont> Font;
		float Opacity = 1.0f;
	};

	/** The menu's labels for the scene, in English or French (FMenuRootView::bFrench). */
	WELTALLCORE_API std::string_view MenuHdCommandLabel(int32 Command, bool bFrench);
	/** Groups of three digits apart: "82,551" in English, "82 551" in French. */
	WELTALLCORE_API std::string MenuHdNumber(uint32 Number, bool bFrench);
	/** HHH:MM:SS, as the menu shows it. */
	WELTALLCORE_API std::string MenuHdPlayTime(uint32 Vblanks);
}
