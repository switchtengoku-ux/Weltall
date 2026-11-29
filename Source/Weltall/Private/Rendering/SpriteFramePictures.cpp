#include "SpriteFramePictures.h"

#include "Foundation/AssetKey.h"
#include "Graphics/TextureRegion.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "Rendering/TextureModLibrary.h"
#include "Rendering/VramTexture.h"
#include "WeltallLog.h"

namespace
{
	constexpr int64 MaxPictureBytes = 64LL * 1024 * 1024;

	FCriticalSection Lock;
	TMap<uint64, FString> Files;
	TMap<uint64, TSharedPtr<const FTextureModImage>> Loaded;
	bool bHidden = false;

	TSharedPtr<const FTextureModImage> Read(const FString& File)
	{
		IImageWrapperModule& Wrappers = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TArray<uint8> Compressed;
		if (IFileManager::Get().FileSize(*File) > MaxPictureBytes || !FFileHelper::LoadFileToArray(Compressed, *File)) return nullptr;
		const TSharedPtr<IImageWrapper> Wrapper = Wrappers.CreateImageWrapper(EImageFormat::PNG);
		TSharedRef<FTextureModImage> Picture = MakeShared<FTextureModImage>();
		if (!Wrapper.IsValid() || !Wrapper->SetCompressed(Compressed.GetData(), Compressed.Num()) || !Wrapper->GetRaw(ERGBFormat::RGBA, 8, Picture->Rgba))
		{
			UE_LOG(LogWeltall, Warning, TEXT("Cannot decode a whole-frame picture: %s"), *File);
			return nullptr;
		}
		Picture->Width = static_cast<int32>(Wrapper->GetWidth());
		Picture->Height = static_cast<int32>(Wrapper->GetHeight());
		// Drawn or not, as the texels' kinds: a soft edge's faint pixels would otherwise draw as semi-transparent.
		for (int32 At = 3; At < Picture->Rgba.Num(); At += 4)
		{
			Picture->Rgba[At] = Picture->Rgba[At] >= 128 ? Weltall::TexelKindAlpha::Plain : Weltall::TexelKindAlpha::Transparent;
		}
		Picture->bKindsFromAlpha = true;
		return Picture;
	}
}

void FSpriteFramePictures::Configure(const FString& TexturesFolder, bool bEnabled)
{
	FScopeLock Guard(&Lock);
	Files.Empty();
	Loaded.Empty();
	if (!bEnabled || TexturesFolder.IsEmpty()) return;
	TArray<FString> Found;
	IFileManager::Get().FindFilesRecursive(Found, *TexturesFolder, TEXT("f*.png"), true, false);
	TArray<FString> Shapes;
	IFileManager::Get().FindFilesRecursive(Shapes, *TexturesFolder, TEXT("s*.png"), true, false);
	Found.Append(Shapes);
	TArray<FString> Loose;
	IFileManager::Get().FindFilesRecursive(Loose, *TexturesFolder, TEXT("l*.png"), true, false);
	Found.Append(Loose);
	for (const FString& File : Found)
	{
		const FString Name = FPaths::GetBaseFilename(File);
		if (Name.Len() != 17) continue;
		if (const auto Key = Weltall::AssetKeyOfName(TCHAR_TO_UTF8(*Name.RightChop(1)))) Files.Add(*Key, File);
	}
	if (!Files.IsEmpty()) UE_LOG(LogWeltall, Display, TEXT("Whole-frame sprite pictures: %d"), Files.Num());
}

void FSpriteFramePictures::SetHidden(bool bHide)
{
	FScopeLock Guard(&Lock);
	bHidden = bHide;
}

bool FSpriteFramePictures::Has(uint64 Key)
{
	FScopeLock Guard(&Lock);
	return !bHidden && Files.Contains(Key);
}

TSharedPtr<const FTextureModImage> FSpriteFramePictures::Find(uint64 Key)
{
	FScopeLock Guard(&Lock);
	if (const TSharedPtr<const FTextureModImage>* Picture = Loaded.Find(Key)) return *Picture;
	const FString* File = Files.Find(Key);
	if (File == nullptr) return nullptr;
	TSharedPtr<const FTextureModImage> Picture = Read(*File);
	Loaded.Add(Key, Picture);
	return Picture;
}

Weltall::FTextureRegion FSpriteFramePictures::Slot(int32 Index, int32 Width, int32 Height)
{
	constexpr int32 Across = SlotsAcross;
	constexpr int32 PerView = Across * Across;
	constexpr int32 FirstClutRow = 1000;
	Weltall::FTexturePage Page;
	Page.Depth = Weltall::ETextureDepth::Direct15;
	Weltall::FClutPosition Clut;
	// Twenty-four rows (a view packs its CLUT's y in ten bits), each with as many CLUT columns as views need.
	constexpr int32 Rows = 24;
	const int32 View = Index / PerView;
	Clut.Y = FirstClutRow + View % Rows;
	Clut.X = View / Rows * 16;
	Weltall::FTextureRegion Region;
	Region.View = FVramTexture::Pack(Page, Clut);
	Region.U = static_cast<uint8>(Index % PerView % Across * SlotTexels);
	Region.V = static_cast<uint8>(Index % PerView / Across * SlotTexels);
	Region.Width = static_cast<uint16>(Width);
	Region.Height = static_cast<uint16>(Height);
	return Region;
}
