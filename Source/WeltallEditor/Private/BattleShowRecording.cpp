#include "BattleShowRecording.h"

#include "Battle/Show/BattleShowFrame.h"
#include "Battle/Show/BattleShowWatch.h"
#include "Graphics/SpriteCells.h"
#include "Graphics/SpriteFrameKeys.h"
#include "Graphics/TextureRegion.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

#include <cstdio>
#include <memory>
#include <set>

namespace
{
	struct FRecording
	{
		FILE* File = nullptr;
		/** Each part's quad as drawn (<path>.parts.tsv): a part an anchor group moves or turns (a sword about a hand). */
		FILE* Parts = nullptr;
		int64 Frame = 0;
		/** Where each sprite frame seen is written once as a picture (f<key>.png, its parts f<key>-pNN.png). */
		FString Sprites;
		std::set<uint64> Written;
		FILE* SpriteList = nullptr;
		~FRecording()
		{
			if (File != nullptr)
			{
				fclose(File);
			}
			if (Parts != nullptr)
			{
				fclose(Parts);
			}
			if (SpriteList != nullptr)
			{
				fclose(SpriteList);
			}
		}
	};

	std::shared_ptr<FRecording> Recording;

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

	/**
	 * A frame not written yet: its picture (its parts at their places in its box, in the order they are drawn) and each
	 * part alone (unflipped by the frame's quad, flipped as the part's flags say), listed in sprites.tsv with its box.
	 */
	void WriteSprite(FRecording& Made, const Weltall::FVram& Vram, const Weltall::FBattleShowDrawer& Drawer)
	{
		if (Made.Sprites.IsEmpty() || Drawer.FrameParts.empty() || !Made.Written.insert(Drawer.FrameKey).second)
		{
			return;
		}
		int32 Left = Drawer.FrameParts[0].X, Top = Drawer.FrameParts[0].Y, Right = Left, Bottom = Top;
		for (const Weltall::FSpritePart& Part : Drawer.FrameParts)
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
		const FString Name = UTF8_TO_TCHAR(Weltall::SpriteFrameKeyName(Drawer.FrameKey).c_str());
		std::vector<uint8> Frame(static_cast<std::size_t>(Width) * Height * 4, 0);
		for (std::size_t Index = 0; Index < Drawer.FrameParts.size(); ++Index)
		{
			const Weltall::FSpritePart& Part = Drawer.FrameParts[Index];
			if (Part.Width == 0 || Part.Height == 0)
			{
				continue;
			}
			const std::vector<uint8> Texels = PartTexels(Vram, Part);
			SavePng(FPaths::Combine(Made.Sprites, FString::Printf(TEXT("%s-p%02d.png"), *Name, static_cast<int32>(Index))), Part.Width, Part.Height, Texels);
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
		SavePng(FPaths::Combine(Made.Sprites, Name + TEXT(".png")), Width, Height, Frame);
		fprintf(Made.SpriteList, "%s\t%s\t%s\t%d\t%d\t%d\t%d\t%d\n", TCHAR_TO_UTF8(*Name),
			Weltall::SpriteFrameShapeName(Drawer.FrameShape).c_str(), Weltall::SpriteFrameLooseName(Drawer.FrameLoose).c_str(),
			Left, Top, Width, Height, static_cast<int32>(Drawer.FrameParts.size()));
		fflush(Made.SpriteList);
	}

	/**
	 * Where a frame that cannot be drawn whole stands (a sprite stretched or turned in a swing): the box of its parts'
	 * quads in view space, the whole-frame margin around it, its left and right swapped when the parts are mirrored, as
	 * the frame's quad would have them. False when the drawer has no part.
	 */
	bool PartsBox(const Weltall::FBattleShowFrame& Shown, std::size_t Index, std::array<std::array<float, 3>, 4>& Corners)
	{
		float Left = 0.0f, Right = 0.0f, Top = 0.0f, Bottom = 0.0f, Depth = 0.0f, Unit = 0.0f;
		int32 Parts = 0;
		bool bMirrored = false;
		for (const Weltall::FBattleShowQuad& Quad : Shown.Quads)
		{
			if (Quad.Drawer != Index)
			{
				continue;
			}
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				const std::array<float, 3> At = Quad.Quad.ViewCorner(Corner);
				Left = Parts == 0 && Corner == 0 ? At[0] : FMath::Min(Left, At[0]);
				Right = Parts == 0 && Corner == 0 ? At[0] : FMath::Max(Right, At[0]);
				Top = Parts == 0 && Corner == 0 ? At[1] : FMath::Min(Top, At[1]);
				Bottom = Parts == 0 && Corner == 0 ? At[1] : FMath::Max(Bottom, At[1]);
				Depth = At[2];
			}
			const std::array<float, 3> First = Quad.Quad.ViewCorner(0);
			const std::array<float, 3> Second = Quad.Quad.ViewCorner(1);
			const int32 Texels = Quad.Quad.U1 - Quad.Quad.U0;
			if (Parts == 0 && Texels != 0)
			{
				Unit = FMath::Abs((Second[0] - First[0]) / static_cast<float>(Texels));
				bMirrored = (Second[0] - First[0]) * static_cast<float>(Texels) < 0.0f;
			}
			++Parts;
		}
		if (Parts == 0)
		{
			return false;
		}
		// the margin the frame's picture has (WholeFrameMarginFor), from the box's size in texels
		const int32 BoxWide = Unit > 0.0f ? FMath::RoundToInt((Right - Left) / Unit) : 0;
		const int32 BoxHigh = Unit > 0.0f ? FMath::RoundToInt((Bottom - Top) / Unit) : 0;
		const float Margin = Weltall::WholeFrameMarginFor(BoxWide, BoxHigh) * Unit;
		Left -= Margin;
		Right += Margin;
		Top -= Margin;
		Bottom += Margin;
		const float Near = bMirrored ? Right : Left;
		const float Far = bMirrored ? Left : Right;
		Corners = {{{Near, Top, Depth}, {Far, Top, Depth}, {Near, Bottom, Depth}, {Far, Bottom, Depth}}};
		return true;
	}
}

bool StartBattleShowRecording(const FString& Path)
{
	auto Made = std::make_shared<FRecording>();
	if (_wfopen_s(&Made->File, *Path, L"w") != 0 || Made->File == nullptr)
	{
		return false;
	}
	fputs("frame\tdrawer\tblend\tkey\tshape\tloose\tx0\ty0\tx1\ty1\tx2\ty2\tx3\ty3\tz\tot\twx\twy\twz\tquad\tpx0\tpy0\tpx3\tpy3\n", Made->File);
	if (_wfopen_s(&Made->Parts, *(Path + TEXT(".parts.tsv")), L"w") != 0 || Made->Parts == nullptr)
	{
		return false;
	}
	fputs("frame\tdrawer\tpart\tu0\tv0\tu1\tv1\tx0\ty0\tx1\ty1\tx2\ty2\tx3\ty3\n", Made->Parts);
	// The sprites seen, beside the recording: one folder for every recording made into the same folder.
	Made->Sprites = FPaths::Combine(FPaths::GetPath(Path), TEXT("sprites"));
	IFileManager::Get().MakeDirectory(*Made->Sprites, true);
	const FString List = FPaths::Combine(Made->Sprites, TEXT("sprites.tsv"));
	const bool bNewList = !FPaths::FileExists(List);
	if (_wfopen_s(&Made->SpriteList, *List, L"a") != 0 || Made->SpriteList == nullptr)
	{
		return false;
	}
	if (bNewList)
	{
		fputs("key\tshape\tloose\tx\ty\twidth\theight\tparts\n", Made->SpriteList);
	}
	// The pictures already there are not written again.
	TArray<FString> Existing;
	IFileManager::Get().FindFiles(Existing, *FPaths::Combine(Made->Sprites, TEXT("f*.png")), true, false);
	for (const FString& File : Existing)
	{
		if (!File.Contains(TEXT("-p")))
		{
			Made->Written.insert(FCString::Strtoui64(*File.Mid(1, File.Len() - 5), nullptr, 16));
		}
	}
	Recording = Made;
	Weltall::WatchBattleShowFrames([Made](const Weltall::FBattleShowFrame& Shown)
	{
		for (std::size_t Index = 0; Index < Shown.Drawers.size(); ++Index)
		{
			const Weltall::FBattleShowDrawer& Drawer = Shown.Drawers[Index];
			if (Drawer.Kind != Weltall::EBattleShowDrawer::Sprite || Drawer.FrameKey == 0)
			{
				continue;
			}
			std::array<std::array<float, 3>, 4> Corners;
			for (std::size_t Corner = 0; Corner < 4; ++Corner)
			{
				Corners[Corner] = Drawer.FrameQuad.ViewCorner(Corner);
			}
			if (Shown.Vram != nullptr)
			{
				WriteSprite(*Made, *Shown.Vram, Drawer);
			}
			// Each part's quad, in the order the frame draws its parts.
			int32 PartIndex = 0;
			for (const Weltall::FBattleShowQuad& Quad : Shown.Quads)
			{
				if (Quad.Drawer != Index)
				{
					continue;
				}
				std::array<std::array<float, 3>, 4> At;
				for (std::size_t Corner = 0; Corner < 4; ++Corner)
				{
					At[Corner] = Quad.Quad.ViewCorner(Corner);
				}
				fprintf(Made->Parts, "%lld\t%zu\t%d\t%d\t%d\t%d\t%d\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\n",
					static_cast<long long>(Made->Frame), Index, PartIndex++, Quad.Quad.U0, Quad.Quad.V0, Quad.Quad.U1, Quad.Quad.V1,
					At[0][0], At[0][1], At[1][0], At[1][1], At[2][0], At[2][1], At[3][0], At[3][1]);
			}
			// The box of the frame's parts as they are drawn, beside the frame's quad: the two checked against each other.
			std::array<std::array<float, 3>, 4> Parts = Corners;
			const bool bParts = PartsBox(Shown, Index, Parts);
			if (!Drawer.bFrameQuad)
			{
				if (!bParts)
				{
					continue;
				}
				Corners = Parts;
			}
			const float Depth = (Corners[0][2] + Corners[1][2] + Corners[2][2] + Corners[3][2]) / 4.0f;
			fprintf(Made->File, "%lld\t%zu\t%u\t%s\t%s\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%d\t%d\t%d\t%d\t%.2f\t%.2f\t%.2f\t%.2f\n",
				static_cast<long long>(Made->Frame), Index, Drawer.BlendKey,
				Weltall::SpriteFrameKeyName(Drawer.FrameKey).c_str(), Weltall::SpriteFrameShapeName(Drawer.FrameShape).c_str(),
				Weltall::SpriteFrameLooseName(Drawer.FrameLoose).c_str(),
				Corners[0][0], Corners[0][1], Corners[1][0], Corners[1][1], Corners[2][0], Corners[2][1], Corners[3][0], Corners[3][1],
				Depth, Drawer.FrameQuad.OtIndex, Drawer.World[0], Drawer.World[1], Drawer.World[2], Drawer.bFrameQuad ? 1 : 0,
				Parts[0][0], Parts[0][1], Parts[3][0], Parts[3][1]);
		}
		++Made->Frame;
	});
	return true;
}

int64 BattleShowRecordedFrames()
{
	return Recording ? Recording->Frame : -1;
}

void StopBattleShowRecording()
{
	Weltall::WatchBattleShowFrames({});
	Recording.reset();
}
