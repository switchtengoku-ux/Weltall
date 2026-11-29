#include "Input/SpriteCompareSubsystem.h"

#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Rendering/TextureModLibrary.h"
#include "WeltallLog.h"

/** Hears F8 before the game does, and switches between the replaced sprites and the game's own. */
class FSpriteCompareProcessor final : public IInputProcessor
{
public:
	virtual void Tick(const float DeltaTime, FSlateApplication& Application, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& Application, const FKeyEvent& Event) override
	{
		if (Event.GetKey() != EKeys::F8 || Event.IsRepeat()) return false;
		const bool bOriginals = !FTextureModLibrary::IsComparing();
		FTextureModLibrary::SetComparing(bOriginals);
		UE_LOG(LogWeltall, Display, TEXT("Sprite compare: %s"), bOriginals ? TEXT("the game's own sprites") : TEXT("replaced sprites"));
		return true;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("SpriteCompare"); }
};

void USpriteCompareSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (FSlateApplication::IsInitialized())
	{
		Processor = MakeShared<FSpriteCompareProcessor>();
		FSlateApplication::Get().RegisterInputPreProcessor(Processor);
	}
}

void USpriteCompareSubsystem::Deinitialize()
{
	if (Processor.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Processor);
	}
	Processor.Reset();
	FTextureModLibrary::SetComparing(false);
	Super::Deinitialize();
}
