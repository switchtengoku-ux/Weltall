#pragma once

#include "Commandlets/Commandlet.h"
#include "CoreMinimal.h"

#include "RecordBattleMovesCommandlet.generated.h"

/**
 * Plays a character's attack moves one battle each, without a window, and records what each move's show draws
 * (BattleShowRecording.h): the frames of the body, its weapon and its effects, together, as the battle displays them.
 *
 *   UnrealEditor-Cmd Weltall.uproject -run=RecordBattleMoves -Character=c -Moves=W;WS;WSF;... -Out=Folder
 *       [-Map=15 -Battle=1 -State=Strong -PartyAp=N -Party=c,a,b -AllDeathblows] -unattended
 *
 * A move is the attack buttons pressed in a turn: W the Weak attack, S the Strong one, F the Fierce one (the US
 * release's Triangle, Square and Cross). The game is a new one on the map, the battle the map's formation; the
 * character's turn comes, the buttons are pressed in turn and the show is recorded until the turn is over. The enemies
 * keep their HP (a move is never cut short by a knock-out); the other members attack at their turns. Out gets a
 * recording per move (<moves>.tsv) and moves.tsv: each move's attacks in order (the party turn's current attack and
 * whether a Deathblow was made after each press) and its frames.
 */
UCLASS()
class URecordBattleMovesCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	URecordBattleMovesCommandlet();

	virtual int32 Main(const FString& Params) override;
};
