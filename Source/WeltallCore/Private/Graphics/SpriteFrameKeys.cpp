#include "Graphics/SpriteFrameKeys.h"

#include "Foundation/AssetKey.h"
#include "Graphics/SpriteCells.h"
#include "Graphics/SpriteDrawing.h"
#include "Graphics/TextureRegion.h"

#include <algorithm>
#include <vector>

namespace Weltall
{
	namespace
	{
		constexpr uint32 FlipFlags = 0x30;

		struct FPartLook
		{
			uint64 Cell = 0;
			uint64 Indices = 0;
			int32 X = 0;
			int32 Y = 0;
			int32 Width = 0;
			int32 Height = 0;
			uint32 Flips = 0;
		};

		constexpr uint32 PartGroupMask = 0x7;

		bool AnchorStill(const FSpriteAnchor& Anchor)
		{
			return Anchor.OffsetX == 0 && Anchor.OffsetY == 0 && Anchor.RotationZ == 0;
		}

		bool SameAnchor(const FSpriteAnchor& A, const FSpriteAnchor& B)
		{
			return A.OffsetX == B.OffsetX && A.OffsetY == B.OffsetY && A.RotationX == B.RotationX && A.RotationY == B.RotationY
				&& A.RotationZ == B.RotationZ;
		}

		/** How the anchors the parts are drawn by move them, for a picture of the whole frame. */
		enum class EAnchorsMove : uint8
		{
			/** None moves its parts away from where the sprite's own matrix puts them (one turned only about x or y is
			 * drawn with the sprite's matrix, DrawSpriteParts's GroupMatrix). */
			Still,
			/** They all move their parts alike (the whole figure moved or turned as one, a lunge's step): the frame is
			 * drawn whole with that anchor's matrix. */
			Together,
			/** They move their parts apart (an arm or a weapon turned about its own joint): the frame is drawn whole with the
			 * sprite's own matrix, the part's turn left out (SpriteFrameQuad). */
			Apart,
		};

		EAnchorsMove AnchorsMove(const FSprite& Sprite, uint32& Group)
		{
			if (!Sprite.bHasAnchors) return EAnchorsMove::Still;
			bool bMoved = false;
			bool bStillPart = false;
			for (int32 Index = 0; Index < Sprite.PartCount(); ++Index)
			{
				const uint32 PartGroup = Sprite.Parts[static_cast<std::size_t>(Index)].Flags & PartGroupMask;
				const FSpriteAnchor& Anchor = Sprite.Anchors[PartGroup];
				if (AnchorStill(Anchor))
				{
					bStillPart = true;
					continue;
				}
				if (!bMoved)
				{
					bMoved = true;
					Group = PartGroup;
				}
				else if (!SameAnchor(Anchor, Sprite.Anchors[Group]))
				{
					return EAnchorsMove::Apart;
				}
			}
			if (!bMoved) return EAnchorsMove::Still;
			return bStillPart ? EAnchorsMove::Apart : EAnchorsMove::Together;
		}

		/** FNV-1a, 64 bits. */
		void Mix(uint64& Hash, uint64 Value)
		{
			for (int32 Byte = 0; Byte < 8; ++Byte)
			{
				Hash ^= (Value >> (Byte * 8)) & 0xFF;
				Hash *= 0x100000001B3ull;
			}
		}
	}

	FSpriteFrameKey SpriteFrameKey(const FVram& Vram, std::span<const FSpritePart> Parts)
	{
		FSpriteFrameKey Frame;
		if (Parts.empty())
		{
			return Frame;
		}
		int32 Left = Parts[0].X;
		int32 Top = Parts[0].Y;
		int32 Right = Parts[0].X + Parts[0].Width;
		int32 Bottom = Parts[0].Y + Parts[0].Height;
		for (const FSpritePart& Part : Parts)
		{
			Left = std::min<int32>(Left, Part.X);
			Top = std::min<int32>(Top, Part.Y);
			Right = std::max<int32>(Right, Part.X + Part.Width);
			Bottom = std::max<int32>(Bottom, Part.Y + Part.Height);
		}
		std::vector<FPartLook> Looks;
		Looks.reserve(Parts.size());
		for (const FSpritePart& Part : Parts)
		{
			const FTextureRegion Cell = SpritePartCell(Part);
			const FTextureRegionTexels Texels = ReadTextureRegionTexels(Vram, Cell);
			uint64 Indices = 0xCBF29CE484222325ull;
			for (const uint8 Byte : Texels.Digest) Mix(Indices, Byte);
			Looks.push_back({TextureRegionKey(Vram, Cell, Texels), Indices, Part.X - Left, Part.Y - Top, Part.Width, Part.Height, Part.Flags & FlipFlags});
		}
		uint64 Hash = 0xCBF29CE484222325ull;
		uint64 Shape = 0xCBF29CE484222325ull;
		for (std::size_t Index = 0; Index < Looks.size(); ++Index)
		{
			// In the order the parts are built, which is the order they are drawn in: an arm over or under the body counts.
			const FPartLook& Look = Looks[Index];
			Mix(Hash, Look.Cell);
			Mix(Hash, static_cast<uint64>(static_cast<uint32>(Look.X)) | static_cast<uint64>(static_cast<uint32>(Look.Y)) << 32);
			Mix(Hash, static_cast<uint64>(Look.Width) | static_cast<uint64>(Look.Height) << 16 | static_cast<uint64>(Look.Flips) << 32);
			Mix(Shape, Look.Indices);
			Mix(Shape, static_cast<uint64>(static_cast<uint32>(Look.X)) | static_cast<uint64>(static_cast<uint32>(Look.Y)) << 32);
			Mix(Shape, static_cast<uint64>(Look.Width) | static_cast<uint64>(Look.Height) << 16 | static_cast<uint64>(Look.Flips) << 32);
		}
		Frame.Key = Hash;
		Frame.Shape = Shape;
		// The parts' cells and flips, in a fixed order, without their places.
		std::vector<std::pair<uint64, uint32>> Cells;
		Cells.reserve(Looks.size());
		for (const FPartLook& Look : Looks) Cells.emplace_back(Look.Cell, Look.Flips);
		std::sort(Cells.begin(), Cells.end());
		uint64 Loose = 0xCBF29CE484222325ull;
		for (const auto& [Cell, Flips] : Cells)
		{
			Mix(Loose, Cell);
			Mix(Loose, Flips);
		}
		Frame.Loose = Loose;
		Frame.X = static_cast<int16>(Left);
		Frame.Y = static_cast<int16>(Top);
		Frame.Width = static_cast<int16>(Right - Left);
		Frame.Height = static_cast<int16>(Bottom - Top);
		return Frame;
	}

	bool SpriteFrameQuad(const FSprite& Sprite, const FGteMatrix& Matrix, int32 OtIndex, const FSpriteFrameKey& Frame, int32 Margin, FSpriteQuad& Quad)
	{
		constexpr uint32 HiddenGroupsMask = 0xFF;
		if (Frame.IsEmpty() || Sprite.PartCount() == 0) return false;
		uint32 MovedGroup = 0;
		// A part turned apart from the others (an arm about its shoulder) cannot follow one picture; the picture, drawn
		// from the frame as the sprite file holds it, is placed with the sprite's own matrix as for a still frame. The
		// part's turn is lost for that frame, which shows the drawing rather than the sprite's low-resolution parts.
		const EAnchorsMove Move = AnchorsMove(Sprite, MovedGroup);
		if ((Sprite.DrawFlags >> SpriteDrawFlags::HiddenGroupsShift & HiddenGroupsMask) != 0) return false;
		if ((Sprite.DrawFlags & SpriteDrawFlags::FlippedVertically) != 0) return false;
		// As DrawSpriteParts places a part, for a part as large as the frame's box and its margin.
		const int32 Shift = Sprite.SizeShift();
		int32 PivotX = static_cast<int32>(Sprite.PivotX) << Shift;
		if (Sprite.IsMirroredFacing()) PivotX = -PivotX;
		const int32 PivotY = static_cast<int32>(Sprite.PivotY) << Shift;
		const int32 Across = (Frame.Width + 2 * Margin) << Shift;
		const int32 Down = (Frame.Height + 2 * Margin) << Shift;
		int32 Left = (Frame.X - Margin) << Shift;
		int32 Width = Across;
		if ((Sprite.DrawFlags & SpriteDrawFlags::Mirrored) != 0)
		{
			Left = -Left;
			Width = -Width;
		}
		const int32 Top = (Frame.Y - Margin) << Shift;
		const auto At = [PivotX, PivotY](int32 X, int32 Y)
		{
			return FGteVector{static_cast<int16>(X - PivotX), static_cast<int16>(Y - PivotY), 0};
		};
		// The kernel's corners v0 to v3 go to the GPU as its corners 0, 1, 3 and 2.
		Quad = FSpriteQuad{};
		// Every part moved alike by one anchor: the whole frame is drawn with that anchor's matrix, as its parts are.
		Quad.Matrix = Move == EAnchorsMove::Together ? SpriteAnchorMatrix(Sprite, Matrix, MovedGroup) : Matrix;
		Quad.Corners = {At(Left, Top), At(Left + Width, Top), At(Left, Top + Down), At(Left + Width, Top + Down)};
		Quad.U0 = 0;
		Quad.U1 = static_cast<int16>(Frame.Width + 2 * Margin);
		Quad.V0 = 0;
		Quad.V1 = static_cast<int16>(Frame.Height + 2 * Margin);
		Quad.CellV0 = Quad.V0;
		Quad.CellV1 = Quad.V1;
		Quad.ColorCode = Sprite.Parts[0].ColorCode;
		Quad.OtIndex = OtIndex;
		return true;
	}

	bool SpriteFrameQuadClipped(const FSprite& Sprite, const FGteMatrix& Matrix, int32 OtIndex, const FSpriteFrameKey& Frame, int32 Margin,
		ESpriteClip Clip, int32 Line, FSpriteQuad& Quad)
	{
		if (!SpriteFrameQuad(Sprite, Matrix, OtIndex, Frame, Margin, Quad)) return false;
		if (Clip == ESpriteClip::None) return true;
		// As DrawSpritePartsClipped: the line in the sprite's own units, against the rows the quad covers (upright: the
		// first corners are its top).
		const int32 Shift = Sprite.SizeShift();
		const int32 LineY = Line << Shift;
		const int32 Top = (Frame.Y - Margin) << Shift;
		const int32 Rows = Frame.Height + 2 * Margin;
		const int32 Bottom = Top + (Rows << Shift);
		int32 FirstRow = 0;
		int32 LastRow = Rows;
		if (Clip == ESpriteClip::KeepAbove)
		{
			if (Top > LineY) return false;
			if (LineY < Bottom) LastRow = (LineY - Top) >> Shift;
		}
		else
		{
			if (LineY > Bottom) return false;
			if (LineY > Top) FirstRow = (LineY - Top) >> Shift;
		}
		if (LastRow <= FirstRow) return false;
		// Corners 0 and 1 are the quad's top, 2 and 3 its bottom; y is a corner's second coordinate.
		const int16 FirstY = static_cast<int16>(Quad.Corners[0][1] + (FirstRow << Shift));
		const int16 LastY = static_cast<int16>(Quad.Corners[0][1] + (LastRow << Shift));
		Quad.Corners[0][1] = Quad.Corners[1][1] = FirstY;
		Quad.Corners[2][1] = Quad.Corners[3][1] = LastY;
		Quad.V0 = static_cast<int16>(FirstRow);
		Quad.V1 = static_cast<int16>(LastRow);
		return true;
	}

	std::string SpriteFrameKeyName(uint64 Key)
	{
		return "f" + AssetKeyName(Key);
	}

	std::string SpriteFrameShapeName(uint64 Shape)
	{
		return "s" + AssetKeyName(Shape);
	}

	std::string SpriteFrameLooseName(uint64 Loose)
	{
		return "l" + AssetKeyName(Loose);
	}
}
