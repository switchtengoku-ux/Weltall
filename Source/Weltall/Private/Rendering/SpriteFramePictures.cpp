#include "SpriteFramePictures.h"

#include "Foundation/AssetKey.h"
#include "Graphics/SpriteFrameKeys.h"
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
	constexpr int64 MaxFramePictureBytes = 64LL * 1024 * 1024;

	FCriticalSection FramePicturesLock;
	TMap<uint64, FString> FramePictureFiles;
	TMap<uint64, TSharedPtr<const FTextureModImage>> FramePicturesLoaded;
	bool bFramePicturesHidden = false;
	FString FramePack;
	bool bFramePackRead = false;

	/** The whole-frame pictures under Folder, added to FramePictureFiles over the ones already there; the packs' folder
	 * left out when looking through the base. */
	void ScanFramePictures(const FString& Folder, const FString& SkippedFolder)
	{
		const auto Kept = [&SkippedFolder](TArray<FString>& Files)
		{
			if (!SkippedFolder.IsEmpty())
			{
				Files.RemoveAll([&SkippedFolder](const FString& File) { return FPaths::IsUnderDirectory(File, SkippedFolder); });
			}
		};
		TArray<FString> Found;
		IFileManager::Get().FindFilesRecursive(Found, *Folder, TEXT("f*.png"), true, false);
		TArray<FString> Shapes;
		IFileManager::Get().FindFilesRecursive(Shapes, *Folder, TEXT("s*.png"), true, false);
		Found.Append(Shapes);
		TArray<FString> Loose;
		IFileManager::Get().FindFilesRecursive(Loose, *Folder, TEXT("l*.png"), true, false);
		Found.Append(Loose);
		TArray<FString> Sides;
		IFileManager::Get().FindFilesRecursive(Sides, *Folder, TEXT("m*.png"), true, false);
		Found.Append(Sides);
		Kept(Found);
		TArray<FString> Afters;
		IFileManager::Get().FindFilesRecursive(Afters, *Folder, TEXT("r*.png"), true, false);
		Kept(Afters);
		for (const FString& File : Afters)
		{
			const FString Name = FPaths::GetBaseFilename(File);
			if (Name.Len() != 34 || Name[17] != TEXT('-')) continue;
			const auto Key = Weltall::AssetKeyOfName(TCHAR_TO_UTF8(*Name.Mid(1, 16)));
			const auto Before = Weltall::AssetKeyOfName(TCHAR_TO_UTF8(*Name.Mid(18, 16)));
			if (Key && Before) FramePictureFiles.Add(FSpriteFramePictures::Following(*Key, *Before), File);
		}
		for (const FString& File : Found)
		{
			const FString Name = FPaths::GetBaseFilename(File);
			if (Name.Len() != 17) continue;
			const uint64 Side = Name[0] == TEXT('m') ? FSpriteFramePictures::MirroredSide : 0;
			if (const auto Key = Weltall::AssetKeyOfName(TCHAR_TO_UTF8(*Name.RightChop(1)))) FramePictureFiles.Add(*Key ^ Side, File);
		}
	}

	TSharedPtr<const FTextureModImage> ReadFramePicture(const FString& File, bool bTurnOver)
	{
		IImageWrapperModule& Wrappers = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		TArray<uint8> Compressed;
		if (IFileManager::Get().FileSize(*File) > MaxFramePictureBytes || !FFileHelper::LoadFileToArray(Compressed, *File)) return nullptr;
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
		// A mirrored side's picture (m<key>.png), drawn as it is seen: read turned over, the mirrored quad turns it back.
		if (bTurnOver)
		{
			const int32 Row = Picture->Width * 4;
			for (int32 Y = 0; Y < Picture->Height; ++Y)
			{
				uint8* Line = Picture->Rgba.GetData() + static_cast<int64>(Y) * Row;
				for (int32 Left = 0, Right = Picture->Width - 1; Left < Right; ++Left, --Right)
				{
					for (int32 Byte = 0; Byte < 4; ++Byte) Swap(Line[Left * 4 + Byte], Line[Right * 4 + Byte]);
				}
			}
		}
		return Picture;
	}
}

void FSpriteFramePictures::Configure(const FString& TexturesFolder, bool bEnabled)
{
	FScopeLock Guard(&FramePicturesLock);
	FramePictureFiles.Empty();
	FramePicturesLoaded.Empty();
	if (!bEnabled || TexturesFolder.IsEmpty()) return;
	const FString Packs = TexturesFolder / PacksFolder;
	if (!bFramePackRead)
	{
		// The pack chosen last (F9), if it is still there.
		bFramePackRead = true;
		FString Chosen;
		if (FFileHelper::LoadFileToString(Chosen, *(Packs / TEXT("current.txt"))))
		{
			Chosen.TrimStartAndEndInline();
			if (!Chosen.IsEmpty() && IFileManager::Get().DirectoryExists(*(Packs / Chosen))) FramePack = Chosen;
		}
	}
	ScanFramePictures(TexturesFolder, Packs);
	if (!FramePack.IsEmpty()) ScanFramePictures(Packs / FramePack, FString());
	if (!FramePictureFiles.IsEmpty())
	{
		UE_LOG(LogWeltall, Display, TEXT("Whole-frame sprite pictures: %d (sprite pack: %s)"), FramePictureFiles.Num(),
			FramePack.IsEmpty() ? TEXT("base") : *FramePack);
	}
}

const TCHAR* FSpriteFramePictures::PacksFolder = TEXT("Packs");

FString FSpriteFramePictures::Pack()
{
	FScopeLock Guard(&FramePicturesLock);
	return FramePack;
}

void FSpriteFramePictures::SetPack(const FString& TexturesFolder, const FString& Name)
{
	{
		FScopeLock Guard(&FramePicturesLock);
		FramePack = Name;
		bFramePackRead = true;
	}
	// Remembered for the next game; the base alone empties the file.
	FFileHelper::SaveStringToFile(Name, *(TexturesFolder / PacksFolder / TEXT("current.txt")));
}

TArray<FString> FSpriteFramePictures::PackNames(const FString& TexturesFolder)
{
	TArray<FString> Names;
	IFileManager::Get().FindFiles(Names, *(TexturesFolder / PacksFolder / TEXT("*")), false, true);
	Names.Sort();
	return Names;
}

void FSpriteFramePictures::SetHidden(bool bHide)
{
	FScopeLock Guard(&FramePicturesLock);
	bFramePicturesHidden = bHide;
}

int32 FSpriteFramePictures::Count()
{
	FScopeLock Guard(&FramePicturesLock);
	return FramePictureFiles.Num();
}

bool FSpriteFramePictures::Has(uint64 Key)
{
	FScopeLock Guard(&FramePicturesLock);
	return !bFramePicturesHidden && FramePictureFiles.Contains(Key);
}

TSharedPtr<const FTextureModImage> FSpriteFramePictures::Find(uint64 Key)
{
	FScopeLock Guard(&FramePicturesLock);
	if (const TSharedPtr<const FTextureModImage>* Picture = FramePicturesLoaded.Find(Key)) return *Picture;
	const FString* File = FramePictureFiles.Find(Key);
	if (File == nullptr) return nullptr;
	TSharedPtr<const FTextureModImage> Picture = ReadFramePicture(*File, FPaths::GetBaseFilename(*File)[0] == TEXT('m'));
	FramePicturesLoaded.Add(Key, Picture);
	return Picture;
}

static_assert(Weltall::WholeFrameSlotTexels == FSpriteFramePictures::SlotTexels,
	"the whole-frame margin rule (WholeFrameMarginFor) is reckoned on the slot's size");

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
