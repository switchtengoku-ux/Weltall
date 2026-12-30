#pragma once

#include "CoreMinimal.h"
#include "Display/DisplayHdPanel.h"
#include "RenderGraphFwd.h"
#include "RenderResource.h"
#include "RHIResources.h"

#include <vector>

/**
 * An HD panels' atlas on the GPU: white texels premultiplied by their coverage, with its smaller sizes (mipmaps) made once so
 * that text stays smooth however small it is drawn.
 */
class WELTALL_API FHdPanelAtlas final : public FRenderResource
{
public:
	/** Coverage: one byte a texel, Width x Height, rows down. */
	FHdPanelAtlas(int32 InWidth, int32 InHeight, const std::vector<uint8>& Coverage);

	virtual void InitRHI(FRHICommandListBase& RHICmdList) override;
	virtual void ReleaseRHI() override;

	FRHITexture* Texture() const { return Atlas; }

private:
	int32 Width = 0;
	int32 Height = 0;
	/** Each mipmap's RGBA texels, the full size first. */
	TArray<TArray<uint8>> Mips;
	FTextureRHIRef Atlas;
};

/** An HD panels' atlas as the display's device makes it. */
class FDisplayHdAtlas final : public Weltall::IDisplayHdAtlas
{
public:
	explicit FDisplayHdAtlas(TSharedRef<FHdPanelAtlas> InTexture) : Texture(MoveTemp(InTexture)) {}

	const TSharedRef<FHdPanelAtlas> Texture;
};

/** Adds the pass that draws Quads over Output, their pixel (0, 0) at Offset, glyphs from Atlas where there is one (HdPanel.usf). */
WELTALL_API void AddHdPanelPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, FIntPoint Offset, const std::vector<Weltall::FDisplayHdQuad>& Quads,
	const Weltall::IDisplayHdAtlas* Atlas);
