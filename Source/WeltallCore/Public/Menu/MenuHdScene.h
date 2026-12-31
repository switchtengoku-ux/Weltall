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
	 * Where the scene's parts stand as they move, between the menu's frames: by default, all of them still in their places.
	 */
	struct FMenuHdMotion
	{
		/** The commands revealed from Exit up, in part for the one coming in. */
		float Commands = static_cast<float>(FMenuRootView::CommandCount);
		/** How far each slot's panel stands in: 0 out past the right edge, 1 in its place. */
		std::array<float, 3> PanelsIn{1.0f, 1.0f, 1.0f};
		/** The gold and the play time from hidden (0) to shown (1). */
		float Resources = 1.0f;
		/** Going into a command and back, how far the commands have slid out left and the gold right: 0 in place, 1 off screen. */
		float Away = 0.0f;
		/** The play time drawn: going into a command and back, it stays the game's. */
		bool bPlayTime = true;
		/** The commands' panel, gold and time faded as the menu closes: 0 gone, 1 shown. */
		float Fade = 1.0f;
		/** The command the cursor's band stands on, between two as it glides; below 0, Root's own. */
		float Band = -1.0f;
		/** Seconds the screen has been shown, for the pointer's slow sway. */
		float Seconds = 0.0f;
	};

	/**
	 * The scene of Root over a picture area Width x Height pixels: a centred zone at most 2.4 times as wide as high, 3%
	 * margins, sizes for 1080 rows scaled to the area; its parts as Motion places them.
	 */
	WELTALLCORE_API void BuildMenuHdScene(const FMenuRootView& Root, const FMenuHdMotion& Motion, const FHdFont& Font, float Width, float Height,
		FMenuHdScene& Scene);
	inline void BuildMenuHdScene(const FMenuRootView& Root, const FHdFont& Font, float Width, float Height, FMenuHdScene& Scene)
	{
		BuildMenuHdScene(Root, FMenuHdMotion{}, Font, Width, Height, Scene);
	}

	/**
	 * The first screen as an HD panel lays it out (FDisplayHdPanel): its pictures are the members' portraits, by their slots.
	 * Opacity from 0 to 1 fades it in.
	 */
	class FMenuHdRootScene final : public IDisplayHdScene
	{
	public:
		FMenuHdRootScene(const FMenuRootView& InRoot, std::shared_ptr<const FHdFont> InFont, float InOpacity = 1.0f, const FMenuHdMotion& InMotion = {})
			: Root(InRoot), Font(std::move(InFont)), Opacity(InOpacity), Motion(InMotion)
		{
		}

		WELTALLCORE_API void Lay(float Width, float Height, FDisplayHdLaid& Laid) const override;

	private:
		FMenuRootView Root;
		std::shared_ptr<const FHdFont> Font;
		float Opacity = 1.0f;
		FMenuHdMotion Motion;
	};

	/** The menu's labels for the scene, in English or French (FMenuRootView::bFrench). */
	WELTALLCORE_API std::string_view MenuHdCommandLabel(int32 Command, bool bFrench);
	/** Command's name on Root's HD screen: the game's own, else MenuHdCommandLabel's. */
	WELTALLCORE_API std::string_view MenuHdCommandLabel(const FMenuRootView& Root, int32 Command);
	/** Font has every character of Root's commands and members' names: else the game draws the screen (Japanese). */
	WELTALLCORE_API bool MenuHdRootDrawable(const FMenuRootView& Root, const FHdFont& Font);
	/** Groups of three digits apart: "82,551" in English, "82 551" in French. */
	WELTALLCORE_API std::string MenuHdNumber(uint32 Number, bool bFrench);
	/** HHH:MM:SS, as the menu shows it. */
	WELTALLCORE_API std::string MenuHdPlayTime(uint32 Vblanks);
}
