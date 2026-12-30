#include "Rendering/DisplayFrameRendering.h"

#include "DisplayPictures.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "Rendering/BattleTransitionRendering.h"
#include "Rendering/DrawListRendering.h"
#include "Rendering/FieldPictureRendering.h"
#include "Rendering/FieldSceneRendering.h"
#include "Rendering/GameDisplayDevice.h"
#include "Rendering/HdPanelRendering.h"
#include "Rendering/MovieRendering.h"
#include "Rendering/ScreenBlurRendering.h"

namespace
{
	/** Where a display frame's layers are drawn. */
	struct FLayerTarget
	{
		FRDGBuilder& GraphBuilder;
		FRDGTextureRef Output;
		const FScreenArea& Area;
		/** The frame's screen, and the area as the core lays out in it. */
		Weltall::FScreenSize Screen;
		Weltall::FPictureArea Placed;
	};

	FIntRect ToRect(const Weltall::FDisplayRect& Rect)
	{
		return FIntRect(Rect.X, Rect.Y, Rect.X + Rect.Width, Rect.Y + Rect.Height);
	}

	/** Picture as Area shows it; none where there is none. */
	FRDGTextureRef PictureOf(const FLayerTarget& Target, const std::shared_ptr<Weltall::IDisplayPicture>& Picture, const FScreenArea& Area)
	{
		return Picture ? PictureTexturesOf(*Picture).OfArea(Target.GraphBuilder, Area) : nullptr;
	}

	/** Area of Source into the same place of the output. */
	void CopyArea(const FLayerTarget& Target, FRDGTextureRef Source, const FIntRect& Area)
	{
		FRHICopyTextureInfo Copy;
		Copy.SourcePosition = FIntVector(Area.Min.X, Area.Min.Y, 0);
		Copy.DestPosition = Copy.SourcePosition;
		Copy.Size = FIntVector(Area.Width(), Area.Height(), 1);
		AddCopyTexturePass(Target.GraphBuilder, Source, Target.Output, Copy);
	}

	/** Part drawn with its list's whole screen covering ScreenRect of the output. */
	void AddListPasses(const FLayerTarget& Target, const Weltall::FDisplayListPart& Part, const FIntRect& ScreenRect)
	{
		const Weltall::FDisplayList& List = *Part.List;
		FDrawListFrame Frame = Weltall::DisplayListFrame(Part, Target.Placed, Target.Area.bTouchOverlay);
		const std::size_t End = Frame.End;
		for (Weltall::FDisplayListStretch Stretch = Weltall::NextDisplayListStretch(List, Frame.First, End); Stretch.First < Stretch.End;
			 Stretch = Weltall::NextDisplayListStretch(List, Stretch.End, End))
		{
			Frame.First = Stretch.First;
			Frame.End = Stretch.End;
			AddDrawListPasses(Target.GraphBuilder, VramTextureOf(*Stretch.Vram), Frame, Target.Output, ScreenRect, List.Screen);
		}
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayListPart& Part)
	{
		AddListPasses(Target, Part, ToRect(Weltall::DisplayListRect(*Part.List, Target.Placed, Target.Screen)));
	}

	void AddLayer(const FLayerTarget& Target, const std::shared_ptr<const Weltall::FDisplayMovie>& Movie)
	{
		if (Movie->Picture)
		{
			AddMoviePasses(Target.GraphBuilder, *MoviePictureTextureOf(*Movie->Picture), Target.Output, Target.Area.ScreenRect(Movie->Screen), Movie->Screen, Movie->Window);
		}
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayScene& Scene)
	{
		const auto AddPasses = Scene.bOver ? AddFieldSceneOverlayPasses : AddFieldScenePasses;
		AddPasses(Target.GraphBuilder, SceneMeshOf(*Scene.Mesh), VramTextureOf(*Scene.Vram), *Scene.Draw, Target.Output, Target.Area.Rows(Scene.Screen));
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayPicture& Picture)
	{
		if (Picture.bStill)
		{
			AddCopyTexturePass(Target.GraphBuilder, PictureTexturesOf(*Picture.Picture).OfOutput(Target.GraphBuilder, Target.Output, Target.Area), Target.Output);
			return;
		}
		Weltall::FFieldPictureDraw Over = Weltall::PictureOver(Target.Placed.Rect, Picture.Scale);
		Over.ColorScale = Picture.Brightness;
		Over.Blend = Picture.Blend;
		AddFieldPicturePass(Target.GraphBuilder, PictureOf(Target, Picture.Picture, Target.Area), Target.Output, Over);
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayBlurredPicture& Blurred)
	{
		const FScreenArea Rows = Target.Area.Rows(Blurred.Screen);
		const float Step = static_cast<float>(Rows.Height()) / static_cast<float>(Blurred.Screen.Height);
		FRDGTextureRef Source = PictureTexturesOf(*Blurred.Picture).OfOutput(Target.GraphBuilder, Target.Output, Target.Area);
		for (int32 Blur = 1; Blur <= Blurred.Blurs; ++Blur)
		{
			FRDGTextureRef Into = Blur == Blurred.Blurs ? Target.Output : Target.GraphBuilder.CreateTexture(Source->Desc, TEXT("DisplayPictureBlurred"));
			AddScreenBlurPass(Target.GraphBuilder, Source, Into, Rows, Step);
			Source = Into;
		}
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayTransition& Transition)
	{
		const FScreenArea Rows = Target.Area.Rows(Transition.Screen);
		AddBattleTransitionPasses(Target.GraphBuilder, PictureOf(Target, Transition.Picture, Rows), *Transition.Draw, Target.Output, Rows);
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayScreenWave& Wave)
	{
		const FScreenArea Rows = Target.Area.Rows(Wave.Screen);
		PictureBuffersOf(*Wave.Buffers).Wave->AddPasses(Target.GraphBuilder, PictureOf(Target, Wave.Picture, Rows), Wave.Draw, Target.Output, Rows);
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayTrails& Trails)
	{
		const Weltall::FDisplayScene& Scene = Trails.Scene;
		const FScreenArea Rows = Target.Area.Rows(Scene.Screen);
		// Drawn in the painter's order straight over the frame before, as the console draws; the display shows the latest.
		FRDGTextureRef Latest = PictureBuffersOf(*Trails.Buffers).Trails->Latest(Target.GraphBuilder, Target.Output, Rows, Trails.Pass, [&](FRDGTextureRef Into)
		{
			AddFieldSceneOverlayPasses(Target.GraphBuilder, SceneMeshOf(*Scene.Mesh), VramTextureOf(*Scene.Vram), *Scene.Draw, Into, Rows);
		});
		CopyArea(Target, Latest, Rows);
	}

	void AddLayer(const FLayerTarget& Target, const Weltall::FDisplayHdPanel& Panel)
	{
		if (Panel.Scene == nullptr)
		{
			return;
		}
		Weltall::FDisplayHdLaid Laid;
		Panel.Scene->Lay(static_cast<float>(Target.Area.Width()), static_cast<float>(Target.Area.Height()), Laid);
		const std::size_t Under = FMath::Min(Laid.UnderPictures, Laid.Quads.size());
		AddHdPanelPass(Target.GraphBuilder, Target.Output, Target.Area.Min, std::vector<Weltall::FDisplayHdQuad>(Laid.Quads.begin(), Laid.Quads.begin() + Under),
			Panel.Atlas.get());
		for (std::size_t Index = 0; Index < Panel.Pictures.size() && Index < Laid.Places.size(); ++Index)
		{
			const Weltall::FDisplayHdPicture& Picture = Panel.Pictures[Index];
			if (!Laid.Places[Index] || !Picture.List)
			{
				continue;
			}
			const std::optional<Weltall::FDisplayHdRect> Screen = Weltall::HdPictureScreenRect(*Laid.Places[Index], Picture.Bounds,
				static_cast<float>(Picture.List->Screen.Width), static_cast<float>(Picture.List->Screen.Height));
			if (Screen)
			{
				const FIntPoint Min = Target.Area.Min + FIntPoint(FMath::RoundToInt32(Screen->X), FMath::RoundToInt32(Screen->Y));
				AddListPasses(Target, Weltall::FDisplayListPart(Picture.List),
					FIntRect(Min, Min + FIntPoint(FMath::RoundToInt32(Screen->Width), FMath::RoundToInt32(Screen->Height))));
			}
		}
		AddHdPanelPass(Target.GraphBuilder, Target.Output, Target.Area.Min, std::vector<Weltall::FDisplayHdQuad>(Laid.Quads.begin() + Under, Laid.Quads.end()),
			Panel.Atlas.get());
	}
}

void AddDisplayLayerPasses(FRDGBuilder& GraphBuilder, const Weltall::FDisplayFrame& Frame, FRDGTextureRef Output, const FScreenArea& Area)
{
	const FLayerTarget Target{GraphBuilder, Output, Area, Frame.Screen, {{Area.Min.X, Area.Min.Y, Area.Width(), Area.Height()}, Area.WholeScale}};
	for (const Weltall::FDisplayLayer& Layer : Frame.Layers)
	{
		std::visit([&Target](const auto& Drawn) { AddLayer(Target, Drawn); }, Layer);
	}
}
