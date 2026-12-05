#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "SpriteCompareSubsystem.generated.h"

class FSpriteCompareProcessor;

/**
 * F8 shows the game's own character sprites in place of the replaced ones, and F8 again shows the replacements: the
 * whole-frame pictures, the texture packs' character pictures and the pictures named by their region's key, to compare
 * them at a glance. Scenery, text and music stay as they are. Nothing is saved: each start shows the replacements.
 * F10 finds the whole-frame pictures again, so that pictures installed while the game runs show without restarting it.
 */
UCLASS()
class WELTALL_API USpriteCompareSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	TSharedPtr<FSpriteCompareProcessor> Processor;
};
