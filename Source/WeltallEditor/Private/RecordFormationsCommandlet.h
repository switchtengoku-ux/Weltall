#pragma once

#include "Commandlets/Commandlet.h"
#include "CoreMinimal.h"

#include "RecordFormationsCommandlet.generated.h"

/**
 * Lists the battle formations of every field map of a disc, and records the battles of their enemies, one battle for
 * each different group of enemies, without a window (BattleShowRecording.h): what every enemy, its attacks and their
 * effects draw, frame by frame, and each sprite seen as a picture (sprites/).
 *
 *   UnrealEditor-Cmd Weltall.uproject -run=RecordFormations -Out=Folder [-ScanOnly] [-Seconds=60] [-First=N -Count=N]
 *       [-State=Strong -Party=0,1,2] -unattended
 *
 * Out gets formations.tsv: each map's formations (map, formation, scene, flags, enemy types), the first map holding a
 * group of enemies marked as the one recorded; then, unless -ScanOnly, a recording per group (scene-SSS-map-MMM-fF.tsv)
 * and recorded.tsv. Event battles (their own scripts) are listed, not fought. In a recorded battle the enemies keep
 * their HP and the party its HP: the enemies act turn after turn for the seconds asked; the party strikes once a turn
 * and ends its combo. -First and -Count record only part of the groups, in the list's order.
 */
UCLASS()
class URecordFormationsCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	URecordFormationsCommandlet();

	virtual int32 Main(const FString& Params) override;
};
