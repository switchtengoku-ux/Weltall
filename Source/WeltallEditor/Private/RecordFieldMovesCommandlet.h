#pragma once

#include "Commandlets/Commandlet.h"
#include "CoreMinimal.h"

#include "RecordFieldMovesCommandlet.generated.h"

/**
 * Walks the party's leader about a field map without a window, in each of the d-pad's eight directions, and records the
 * frame every character shows on every field tick, with the buttons held at the time: which frames walking, running and
 * the face buttons really show, in which order, by the names the whole-frame pictures are looked up by.
 *
 *   UnrealEditor-Cmd Weltall.uproject -run=RecordFieldMoves -Out=Folder [-Map=15 -Party=c,a,b -State=Strong
 *       -LeaderAt=x,z,layer -Seconds=1.5] -unattended
 *
 * A new game on the map for each direction: standing, walking, standing, then each face button held with the direction
 * (one of them runs), then each tapped alone. Out gets field.tsv (a line a character a tick: the step and buttons held,
 * the character, its frame's key, shape and loose names, its place in the world, whether it can be drawn whole and why
 * not) and sprites\ (each frame seen, as SpriteCapture.h writes it).
 */
UCLASS()
class URecordFieldMovesCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	URecordFieldMovesCommandlet();

	virtual int32 Main(const FString& Params) override;
};
