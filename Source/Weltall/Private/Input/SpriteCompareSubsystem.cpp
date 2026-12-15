#include "Input/SpriteCompareSubsystem.h"

#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Engine/Engine.h"
#include "Rendering/TextureModLibrary.h"
#include "WeltallLog.h"

/**
 * Hears F8, F9 and F10 before the game does: F8 switches between the replaced sprites and the game's own, F9 goes to
 * the next sprite pack (the textures folder's Packs/<name>/, drawn over the base; after the last, the base alone), F10
 * looks the textures folder through again for whole-frame pictures, so that pictures installed while the game runs show
 * at once.
 */
class FSpriteCompareProcessor final : public IInputProcessor
{
public:
	virtual void Tick(const float DeltaTime, FSlateApplication& Application, TSharedRef<ICursor> Cursor) override {}

	virtual bool HandleKeyDownEvent(FSlateApplication& Application, const FKeyEvent& Event) override
	{
		if (Event.IsRepeat()) return false;
		if (Event.GetKey() == EKeys::F10)
		{
			const int32 Found = FTextureModLibrary::ReloadFramePictures();
			UE_LOG(LogWeltall, Display, TEXT("Sprite reload: %d whole-frame pictures"), Found);
			return true;
		}
		if (Event.GetKey() == EKeys::F9)
		{
			const FString Pack = FTextureModLibrary::NextSpritePack();
			const FString Shown = Pack.IsEmpty() ? FString(TEXT("base")) : Pack;
			UE_LOG(LogWeltall, Display, TEXT("Sprite pack: %s"), *Shown);
			if (GEngine != nullptr) GEngine->AddOnScreenDebugMessage(-1, 3.0f, FColor::White, FString::Printf(TEXT("Sprite pack: %s"), *Shown));
			return true;
		}
		if (Event.GetKey() != EKeys::F8) return false;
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
