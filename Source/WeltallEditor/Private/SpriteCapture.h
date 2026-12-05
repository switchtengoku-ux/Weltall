#pragma once

#include "CoreMinimal.h"
#include "Graphics/Sprite.h"

#include <cstdio>
#include <set>
#include <span>

namespace Weltall
{
	class FVram;
}

/**
 * Every sprite frame a recording sees, written once as a picture from VRAM (f<key>.png: its parts at their places in its
 * box, in the order they are drawn) and each part alone (f<key>-pNN.png, flipped as the part's flags say), listed in
 * sprites.tsv with its box and its number of parts. A folder shared by recordings: what is there is not written again.
 */
class FSpriteCapture
{
public:
	FSpriteCapture() = default;
	FSpriteCapture(const FSpriteCapture&) = delete;
	FSpriteCapture& operator=(const FSpriteCapture&) = delete;
	~FSpriteCapture();

	bool Open(const FString& InFolder);
	void Write(const Weltall::FVram& Vram, uint64 Key, uint64 Shape, uint64 Loose, std::span<const Weltall::FSpritePart> Parts);

private:
	FString Folder;
	std::set<uint64> Written;
	FILE* List = nullptr;
};
