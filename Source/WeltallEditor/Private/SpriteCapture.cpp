#include "SpriteCapture.h"

#include "Graphics/SpriteCells.h"
#include "Graphics/SpriteFrameKeys.h"
#include "Graphics/TextureRegion.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

#include <vector>

namespace
{
	bool SavePng(const FString& Path, int32 Width, int32 Height, const std::vector<uint8>& Rgba)
	{
		IImageWrapperModule& Wrappers = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
		const TSharedPtr<IImageWrapper> Png = Wrappers.CreateImageWrapper(EImageFormat::PNG);
		Png->SetRaw(Rgba.data(), Rgba.size(), Width, Height, ERGBFormat::RGBA, 8);
		return FFileHelper::SaveArrayToFile(Png->GetCompressed(), *Path);
	}

	/** A part's texels as the frame shows them: its cell decoded from VRAM, flipped as its flags say. */
	std::vector<uint8> PartTexels(const Weltall::FVram& Vram, const Weltall::FSpritePart& Part)
	{
		const Weltall::FTextureRegion Cell = Weltall::SpritePartCell(Part);
		const Weltall::FImageRgba8 Picture = Weltall::DecodeTextureRegion(Vram, Cell);
		const int32 FromU = Cell.U - Cell.PictureFirstU();
		const int32 FromV = Cell.V - Cell.PictureFirstV();
		std::vector<uint8> Out(static_cast<std::size_t>(Part.Width) * Part.Height * 4, 0);
		for (int32 Y = 0; Y < Part.Height; ++Y)
		{
			for (int32 X = 0; X < Part.Width; ++X)
			{
				const int32 SourceX = FromU + ((Part.Flags & 0x10) != 0 ? Part.Width - 1 - X : X);
				const int32 SourceY = FromV + ((Part.Flags & 0x20) != 0 ? Part.Height - 1 - Y : Y);
				if (SourceX < 0 || SourceY < 0 || SourceX >= Picture.Width || SourceY >= Picture.Height)
				{
					continue;
				}
				const std::size_t From = (static_cast<std::size_t>(SourceY) * Picture.Width + SourceX) * 4;
				const std::size_t To = (static_cast<std::size_t>(Y) * Part.Width + X) * 4;
				for (int32 Channel = 0; Channel < 4; ++Channel)
				{
					Out[To + Channel] = Picture.Pixels[From + Channel];
				}
			}
		}
		return Out;
	}
}

FSpriteCapture::~FSpriteCapture()
{
	if (List != nullptr)
	{
		fclose(List);
	}
}

bool FSpriteCapture::Open(const FString& InFolder)
{
	Folder = InFolder;
	IFileManager::Get().MakeDirectory(*Folder, true);
	const FString Listing = FPaths::Combine(Folder, TEXT("sprites.tsv"));
	const bool bNew = !FPaths::FileExists(Listing);
	if (_wfopen_s(&List, *Listing, L"a") != 0 || List == nullptr)
	{
		return false;
	}
	if (bNew)
	{
		fputs("key\tshape\tloose\tx\ty\twidth\theight\tparts\n", List);
	}
	TArray<FString> Existing;
	IFileManager::Get().FindFiles(Existing, *FPaths::Combine(Folder, TEXT("f*.png")), true, false);
	for (const FString& File : Existing)
	{
		if (!File.Contains(TEXT("-p")))
		{
			Written.insert(FCString::Strtoui64(*File.Mid(1, File.Len() - 5), nullptr, 16));
		}
	}
	return true;
}

void FSpriteCapture::Write(const Weltall::FVram& Vram, uint64 Key, uint64 Shape, uint64 Loose, std::span<const Weltall::FSpritePart> Parts)
{
	if (List == nullptr || Parts.empty() || !Written.insert(Key).second)
	{
		return;
	}
	int32 Left = Parts[0].X, Top = Parts[0].Y, Right = Left, Bottom = Top;
	for (const Weltall::FSpritePart& Part : Parts)
	{
		Left = FMath::Min<int32>(Left, Part.X);
		Top = FMath::Min<int32>(Top, Part.Y);
		Right = FMath::Max<int32>(Right, Part.X + Part.Width);
		Bottom = FMath::Max<int32>(Bottom, Part.Y + Part.Height);
	}
	const int32 Width = Right - Left;
	const int32 Height = Bottom - Top;
	if (Width <= 0 || Height <= 0 || Width > 1024 || Height > 1024)
	{
		return;
	}
	const FString Name = UTF8_TO_TCHAR(Weltall::SpriteFrameKeyName(Key).c_str());
	std::vector<uint8> Frame(static_cast<std::size_t>(Width) * Height * 4, 0);
	for (std::size_t Index = 0; Index < Parts.size(); ++Index)
	{
		const Weltall::FSpritePart& Part = Parts[Index];
		if (Part.Width == 0 || Part.Height == 0)
		{
			continue;
		}
		const std::vector<uint8> Texels = PartTexels(Vram, Part);
		SavePng(FPaths::Combine(Folder, FString::Printf(TEXT("%s-p%02d.png"), *Name, static_cast<int32>(Index))), Part.Width, Part.Height, Texels);
		for (int32 Y = 0; Y < Part.Height; ++Y)
		{
			for (int32 X = 0; X < Part.Width; ++X)
			{
				const std::size_t From = (static_cast<std::size_t>(Y) * Part.Width + X) * 4;
				if (Texels[From + 3] == 0)
				{
					continue;
				}
				const std::size_t To = (static_cast<std::size_t>(Part.Y - Top + Y) * Width + (Part.X - Left + X)) * 4;
				for (int32 Channel = 0; Channel < 4; ++Channel)
				{
					Frame[To + Channel] = Texels[From + Channel];
				}
			}
		}
	}
	SavePng(FPaths::Combine(Folder, Name + TEXT(".png")), Width, Height, Frame);
	fprintf(List, "%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\n", TCHAR_TO_UTF8(*Name), Weltall::SpriteFrameShapeName(Shape).c_str(),
		Weltall::SpriteFrameLooseName(Loose).c_str(), Left, Top, Width, Height, static_cast<int32>(Parts.size()));
	fflush(List);
}
