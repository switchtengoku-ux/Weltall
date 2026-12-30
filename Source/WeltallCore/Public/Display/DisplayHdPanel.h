#pragma once

#include "Foundation/Types.h"

#include <array>
#include <memory>
#include <vector>

namespace Weltall
{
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

	/**
	 * What an HD panel shows, laid out when it is drawn: in the display's own pixels, so that it is sharp at any size. It
	 * stays as it is once captured, as the frame holding it, and may be laid out on another thread.
	 */
	class IDisplayHdScene
	{
	public:
		virtual ~IDisplayHdScene() = default;

		/** The quads over a picture area Width x Height pixels, in the order they are drawn. */
		virtual void Lay(float Width, float Height, std::vector<FDisplayHdQuad>& Quads) const = 0;
	};

	/** A layer the port draws in the display's own pixels over the picture's area, rather than in the game's: its HD menus. */
	struct FDisplayHdPanel
	{
		std::shared_ptr<const IDisplayHdScene> Scene;
		/** The glyphs its quads draw; null: it draws no glyph. */
		std::shared_ptr<IDisplayHdAtlas> Atlas;
	};
}
