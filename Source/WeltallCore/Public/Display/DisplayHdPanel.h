#pragma once

#include "Foundation/Types.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace Weltall
{
	struct FDisplayList;
	struct FDrawList;

	/** What a quad of an HD panel is drawn as (HdPanelRules.ush). */
	enum class EDisplayHdShape : uint32
	{
		/** A box with rounded corners and a border, its fill a gradient. */
		Box = 0,
		/** A glyph of the panel's atlas, in the quad's first colour. */
		Glyph = 1,
		/** A triangle pointing right, filling the quad. */
		Pointer = 2,
		/** A diamond filling the quad. */
		Diamond = 3,
	};

	/**
	 * A quad an HD panel draws, in the display's own pixels from the picture area's top left, as the shaders read it: four
	 * floats a field. Colours are premultiplied RGBA from 0 to 1.
	 */
	struct FDisplayHdQuad
	{
		/** Left, top, right, bottom. */
		std::array<float, 4> Rect{};
		/** The atlas's UVs at the left top and right bottom (glyphs only). */
		std::array<float, 4> Uv{};
		/** The fill's top (or left) colour, and its bottom (or right) one. */
		std::array<float, 4> Color0{};
		std::array<float, 4> Color1{};
		std::array<float, 4> BorderColor{};
		/** Corner radius, border width, EDisplayHdShape, and 1 for a gradient from left to right. */
		std::array<float, 4> Shape{};
	};
	static_assert(sizeof(FDisplayHdQuad) == 96, "The shaders read a quad as six float4s.");

	/** A picture of glyphs on a frontend's GPU, white with their coverage in alpha (IDisplayDevice::MakeHdAtlas). */
	class IDisplayHdAtlas
	{
	public:
		virtual ~IDisplayHdAtlas() = default;
	};

	/** A rectangle in the display's own pixels from the picture area's top left, or in a screen's pixels. */
	struct FDisplayHdRect
	{
		float X = 0.0f;
		float Y = 0.0f;
		float Width = 0.0f;
		float Height = 0.0f;
	};

	/**
	 * A picture the game drew, which an HD panel shows in a place of its own: a list of the game's primitives (its portraits),
	 * Bounds the part of its screen they cover, fitted into the place keeping their shape, centred across it, standing on its
	 * bottom.
	 */
	struct FDisplayHdPicture
	{
		std::shared_ptr<const FDisplayList> List;
		FDisplayHdRect Bounds;
	};

	/** An HD panel laid out over a picture area. */
	struct FDisplayHdLaid
	{
		/** The quads, in the order they are drawn. */
		std::vector<FDisplayHdQuad> Quads;
		/** The quads before this one are drawn under the panel's pictures, the rest over them. */
		std::size_t UnderPictures = 0;
		/** Where each of the panel's pictures is shown, by their order; none: it is not. */
		std::vector<std::optional<FDisplayHdRect>> Places;
	};

	/**
	 * What an HD panel shows, laid out when it is drawn: in the display's own pixels, so that it is sharp at any size. It
	 * stays as it is once captured, as the frame holding it, and may be laid out on another thread.
	 */
	class IDisplayHdScene
	{
	public:
		virtual ~IDisplayHdScene() = default;

		/** Laid out over a picture area Width x Height pixels (Laid emptied first). */
		virtual void Lay(float Width, float Height, FDisplayHdLaid& Laid) const = 0;
	};

	/** A layer the port draws in the display's own pixels over the picture's area, rather than in the game's: its HD menus. */
	struct FDisplayHdPanel
	{
		std::shared_ptr<const IDisplayHdScene> Scene;
		/** The glyphs its quads draw; null: it draws no glyph. */
		std::shared_ptr<IDisplayHdAtlas> Atlas;
		/** The game's pictures it shows (FDisplayHdLaid::Places). */
		std::vector<FDisplayHdPicture> Pictures;
	};

	/**
	 * Where a picture's list is drawn for it to show in Place (FDisplayHdPicture): the rectangle its whole screen, Screen
	 * pixels, then covers, in the same pixels as Place; none where the picture or the place is empty.
	 */
	WELTALLCORE_API std::optional<FDisplayHdRect> HdPictureScreenRect(const FDisplayHdRect& Place, const FDisplayHdRect& Bounds, float ScreenWidth,
		float ScreenHeight);

	/** The part of their screen Primitives cover; none for no primitive. */
	WELTALLCORE_API std::optional<FDisplayHdRect> HdPictureBounds(const FDrawList& Primitives);
}
