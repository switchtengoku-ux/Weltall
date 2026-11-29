#include "Rendering/VramTexture.h"

#include "Graphics/TextureRegion.h"
#include "Rendering/TextureModLibrary.h"
#include "TextureReplacementBindings.h"
#include "TextureReplacementGpu.h"
#include "HAL/PlatformMisc.h"
#include "Rendering/TextureModLibrary.h"
#include "WeltallLog.h"

FVramTexture::FVramTexture()
	: ReplacementBindings(MakeUnique<FTextureReplacementBindings>()), ReplacementGpu(MakeUnique<FTextureReplacementGpu>())
{
}

FVramTexture::~FVramTexture() = default;

const FTextureReplacementResources& FVramTexture::Replacements() const
{
	return ReplacementGpu->Resources();
}

void FVramTexture::FollowReplacements(const Weltall::FVram& Vram, std::span<const Weltall::FTextureRegion> Regions, std::span<const Weltall::FTexturePictureSeed> Seeds,
	std::span<const FDirectPicture> Direct)
{
	if (!FTextureModLibrary::IsActive())
	{
		if (!bReplacementsBound) return;
		ReplacementBindings->Reset();
		ReplacementGpu->Update({});
		bReplacementsBound = false;
		return;
	}
	TArray<FBoundTextureRegion> Pictures;
	for (const FDirectPicture& Picture : Direct)
	{
		if (Picture.Image) Pictures.Add({Picture.Region, Picture.Image, nullptr});
	}
	static const bool bFrameDiag = !FPlatformMisc::GetEnvironmentVariable(TEXT("WELTALL_FRAME_DIAG")).IsEmpty();
	static int32 ToldStraight = 0;
	if (bFrameDiag && !Pictures.IsEmpty() && ToldStraight++ < 6)
	{
		UE_LOG(LogWeltall, Display, TEXT("FrameDiag: %d whole-frame pictures bound straight, first %dx%d on view %08x"), Pictures.Num(),
			Pictures[0].Image->Width, Pictures[0].Image->Height, Pictures[0].Region.View);
	}
	ReplacementBindings->SetDirect(MoveTemp(Pictures));
	const bool bChanged = ReplacementBindings->Follow(Vram, Regions, Seeds, [this](const Weltall::FTextureRegion& Region, bool bOwnColours) { return IsReplacementExcluded(Region, bOwnColours); });
	if (bChanged)
	{
		static int32 ToldBound = 0;
		int32 Straight = 0;
		for (const FBoundTextureRegion& Bound : ReplacementBindings->Bound()) Straight += (Bound.Region.View >> 14 & 0x3FF) >= 1000 ? 1 : 0;
		if (bFrameDiag && Straight > 0 && ToldBound++ < 6)
		{
			UE_LOG(LogWeltall, Display, TEXT("FrameDiag: bound %d regions, %d of them whole frames"), ReplacementBindings->Bound().Num(), Straight);
		}
		ReplacementGpu->Update(ReplacementBindings->Bound());
	}
	bReplacementsBound = !ReplacementBindings->Bound().IsEmpty();
}
