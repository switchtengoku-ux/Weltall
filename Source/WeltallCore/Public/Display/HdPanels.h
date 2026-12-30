#pragma once

#include "Display/DisplayFrame.h"
#include "Display/HdFont.h"
#include "Foundation/Result.h"

#include <memory>
#include <optional>

namespace Weltall
{
	class IDisplayDevice;
	class IGameContent;

	/**
	 * What the HD panels share: their font, and its atlas on the frontend's GPU. A panel is a layer drawn in the display's
	 * own pixels (FDisplayHdPanel); without the font, panels draw their shapes but no text.
	 */
	class FHdPanels
	{
	public:
		/** The font in the port's content: its text, and its picture (white glyphs, coverage in alpha). */
		static constexpr const char* FontText = "HdPanels/font.txt";
		static constexpr const char* FontPicture = "HdPanels/font.png";

		/** The device must outlive the panels and their frames. */
		WELTALLCORE_API explicit FHdPanels(IDisplayDevice& InDevice);

		/** Reads the font of the port's content (FontText, FontPicture) and gives its atlas to the device; the panels keep none on an error. */
		WELTALLCORE_API std::optional<FError> UseFont(const IGameContent& Content);

		/** Null while there is none. */
		const FHdFont* Font() const { return KeptFont.get(); }
		/** The font, for scenes that keep it as long as their frames. */
		std::shared_ptr<const FHdFont> SharedFont() const { return KeptFont; }
		const std::shared_ptr<IDisplayHdAtlas>& Atlas() const { return SharedAtlas; }

		/**
		 * A panel that tries out the layer, drawn over Frame where the environment's WELTALL_HD_PANEL_TRIAL is set: a box, the
		 * shapes and a line of text in the middle of the picture.
		 */
		WELTALLCORE_API void AddTrial(FDisplayFrame& Frame) const;

	private:
		IDisplayDevice& Device;
		std::shared_ptr<const FHdFont> KeptFont;
		std::shared_ptr<IDisplayHdAtlas> SharedAtlas;
		bool bTrial = false;
	};
}
