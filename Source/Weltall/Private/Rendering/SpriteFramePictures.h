#pragma once

#include "CoreMinimal.h"

#include "Graphics/TextureRegion.h"

#include <array>

struct FTextureModImage;

/**
 * Pictures of whole sprite frames (named f<key>.png after Weltall::SpriteFrameKeyName) found anywhere in the textures
 * folder: a frame with one is drawn as that one picture instead of its parts (FieldFrameGeometry). Their alpha is read as
 * drawn (one half and above) or not, as the texels' kinds.
 */
class FSpriteFramePictures
{
public:
	/** Looks the textures folder through again; none are used while texture replacement is off. */
	static void Configure(const FString& TexturesFolder, bool bEnabled);
	/** While hidden, no frame has a picture: the game's own sprites show (USpriteCompareSubsystem's F8). */
	static void SetHidden(bool bHidden);
	/**
	 * Sprite packs: the pictures under the textures folder's Packs/<name>/ are a pack, drawn over the others (the base)
	 * while it is chosen; a frame the pack has no picture for keeps the base's. Packs/current.txt holds the pack chosen
	 * last. Pack() is "" for the base alone; PackNames lists the packs found, sorted.
	 */
	static const TCHAR* PacksFolder;
	static FString Pack();
	static void SetPack(const FString& TexturesFolder, const FString& Name);
	static TArray<FString> PackNames(const FString& TexturesFolder);
	static bool Has(uint64 Key);
	/** How many pictures were found (their names, f, s and l, counted each). */
	static int32 Count();
	/** The frame's picture, read the first time it is asked for. */
	static TSharedPtr<const FTextureModImage> Find(uint64 Key);
	/**
	 * The picture of the frame's own colours (f<key>.png), else of its shape (s<shape>.png), else of its parts alone
	 * (l<loose>.png); 0 when there is none.
	 */
	static uint64 PictureFor(uint64 Key, uint64 Shape, uint64 Loose = 0)
	{
		return Has(Key) ? Key : Has(Shape) ? Shape : Loose != 0 && Has(Loose) ? Loose : 0;
	}

	/**
	 * For a frame the game shows mirrored, the picture drawn for that side (m<key>.png) when there is one, else Picture
	 * itself: a face that differs from one side to the other (a scar, an eye patch) cannot be the other side's drawing
	 * turned over. Such a picture is read turned over, so that the mirrored quad shows it as it was drawn.
	 */
	static uint64 ForSide(uint64 Picture, bool bMirrored)
	{
		return bMirrored && Picture != 0 && Has(Picture ^ MirroredSide) ? Picture ^ MirroredSide : Picture;
	}
	/**
	 * The picture for a frame shown right after another one (r<key>-<before>.png) when there is one, else Picture
	 * itself. An animation the game plays forward then backward shows the same frames on its way back: such a picture
	 * lets the way back be drawn as the other half of a full cycle.
	 */
	static uint64 AfterFrame(uint64 Picture, uint64 Key, uint64 Before)
	{
		return Picture != 0 && Before != 0 && Has(Following(Key, Before)) ? Following(Key, Before) : Picture;
	}
	static uint64 Following(uint64 Key, uint64 Before) { return Key ^ (Before * 0x9E3779B97F4A7C15ULL) ^ 0x72657475726E0000ULL; }

	/** Whether a quad (FrameQuad) runs right to left: the sprite drawn mirrored. */
	static bool IsMirrored(const std::array<std::array<int16, 3>, 4>& Corners) { return Corners[1][0] < Corners[0][0]; }
	static constexpr uint64 MirroredSide = 0x6D69727265640000ULL;

	/**
	 * Where the Slot-th whole frame a frame draws is bound: a region of 128 x 128 texels, four to a view, in views of a
	 * 15-bit page whose CLUT rows (1000 and on) no console has, so that no polygon of the game ever reads them.
	 */
	static Weltall::FTextureRegion Slot(int32 Index, int32 Width, int32 Height);
	static constexpr int32 SlotsAcross = 2;
	static constexpr int32 SlotTexels = 256 / SlotsAcross;
	static constexpr int32 Slots = SlotsAcross * SlotsAcross * 48;
};
