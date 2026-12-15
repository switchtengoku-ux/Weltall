#pragma once

#include "Foundation/Types.h"
#include "Graphics/Sprite.h"
#include "Graphics/SpriteDrawing.h"
#include "Graphics/Vram.h"

#include <span>
#include <string>

namespace Weltall
{
	/**
	 * A frame of a sprite as it looks: a name made of what its parts show (each part's cell, by its texels and palette,
	 * where it lies and how it is flipped), and the box its parts cover around the sprite's origin. The same frame keeps
	 * its name wherever and whenever the game shows it, so a picture of the whole frame can stand in for its parts.
	 */
	struct FSpriteFrameKey
	{
		uint64 Key = 0;
		/**
		 * The frame's shape: the same, its parts' colours left out (their texels' indices only). A frame the game shows
		 * through other colours (a flash as the sprite is hit, a recoloured member) finds the picture of its shape when
		 * none was made for its own colours.
		 */
		uint64 Shape = 0;
		/**
		 * The frame by its parts alone, their places left out: the game sometimes shows a frame with a mirrored part a
		 * texel or two off where the sprite file has it (a facing's own rounding), which this still finds.
		 */
		uint64 Loose = 0;
		int16 X = 0;
		int16 Y = 0;
		int16 Width = 0;
		int16 Height = 0;

		bool IsEmpty() const { return Width <= 0 || Height <= 0; }
	};

	/**
	 * The texels a picture of the whole frame is bound in, each way (FSpriteFramePictures::SlotTexels, which checks it):
	 * the frame's box and its margin must fit.
	 */
	inline constexpr int32 WholeFrameSlotTexels = 128;
	inline constexpr int32 WholeFrameMarginMax = 24;

	/**
	 * Texels of room around a frame's box in a picture of the whole frame, for what a redrawing lets reach past it (a
	 * shoe's tip in a long stride, a lock, a figure redrawn a little larger than the sprite): as much as the frame's
	 * slot leaves, up to WholeFrameMarginMax. A small frame gets the whole margin; a large one (a giant's battle frame)
	 * keeps less rather than not fitting, and a frame larger than the slot gets none (it is not drawn whole). The
	 * pictures are made with the same rule (version 2 of Docs/Weltall-frames.txt).
	 */
	inline constexpr int32 WholeFrameMarginFor(int32 Width, int32 Height)
	{
		const int32 Side = Width > Height ? Width : Height;
		const int32 Room = (WholeFrameSlotTexels - Side) / 2;
		return Room < 0 ? 0 : (Room > WholeFrameMarginMax ? WholeFrameMarginMax : Room);
	}

	WELTALLCORE_API FSpriteFrameKey SpriteFrameKey(const FVram& Vram, std::span<const FSpritePart> Parts);

	/**
	 * The quad a picture of the whole frame is drawn on: the frame's box widened by Margin texels each way, placed,
	 * scaled and mirrored as the sprite's parts are (DrawSpriteParts), its texels 0 to the box's size. False for a
	 * sprite drawn otherwise than as one flat group (anchored groups, hidden groups, flipped upside down), which keeps its
	 * parts.
	 */
	WELTALLCORE_API bool SpriteFrameQuad(const FSprite& Sprite, const FGteMatrix& Matrix, int32 OtIndex, const FSpriteFrameKey& Frame, int32 Margin,
		FSpriteQuad& Quad);

	/**
	 * The same quad cut at a line as DrawSpritePartsClipped cuts the parts (a character drawn in two passes about the
	 * scenery it walks by): its texels too, at whole texels. CellV0 and CellV1 keep the whole picture's rows. False when
	 * the sprite cannot be drawn whole, or nothing of the quad is on the kept side.
	 */
	WELTALLCORE_API bool SpriteFrameQuadClipped(const FSprite& Sprite, const FGteMatrix& Matrix, int32 OtIndex, const FSpriteFrameKey& Frame,
		int32 Margin, ESpriteClip Clip, int32 Line, FSpriteQuad& Quad);

	/** The file name of a frame's picture: the key in hexadecimal, as Weltall::AssetKeyName writes it, with an "f" before. */
	WELTALLCORE_API std::string SpriteFrameKeyName(uint64 Key);
	/** The file name of a frame's picture by its shape: "s" and the shape in hexadecimal. */
	WELTALLCORE_API std::string SpriteFrameShapeName(uint64 Shape);
	/** The file name of a frame's picture by its parts alone: "l" and the loose key in hexadecimal. */
	WELTALLCORE_API std::string SpriteFrameLooseName(uint64 Loose);
}
