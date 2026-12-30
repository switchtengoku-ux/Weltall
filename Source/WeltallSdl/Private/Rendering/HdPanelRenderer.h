#pragma once

#include "Display/DisplayHdPanel.h"
#include "Foundation/Types.h"
#include "Kit/Gpu/GpuResource.h"

#include <SDL3/SDL_gpu.h>

#include <memory>
#include <vector>

namespace SdlKit
{
	class FRenderPass;
}

namespace Weltall::Sdl
{
	/**
	 * An HD panels' atlas, uploaded the first time a frame draws from it: white texels premultiplied by their coverage, with
	 * their smaller sizes (mipmaps) so that text stays smooth however small it is drawn.
	 */
	class FHdAtlasTexture final : public IDisplayHdAtlas
	{
	public:
		/** Coverage: one byte a texel, Width x Height, rows down. */
		FHdAtlasTexture(int32 InWidth, int32 InHeight, std::vector<uint8> InCoverage);

		/** Uploads it in Copy where it has not been. */
		void Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy);
		/** Null until it is uploaded, or where it cannot be. */
		SDL_GPUTexture* Texture() const { return Placed.Get(); }

	private:
		int32 Width = 0;
		int32 Height = 0;
		std::vector<uint8> Coverage;
		SdlKit::FGpuTexture Placed;
	};

	/** Draws an HD panel's quads over a target of one format, each by a pass over its own rectangle (HdPanel.hlsl). */
	class FHdPanelRenderer
	{
	public:
		/** Null when its shader, pipeline or sampler cannot be made (SDL_GetError says why). */
		static std::unique_ptr<FHdPanelRenderer> Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, SDL_GPUTexture* Clear);

		/** Quads, their pixel (0, 0) at OriginX, OriginY of the target, glyphs from Atlas where it is uploaded. */
		void Draw(const SdlKit::FRenderPass& Pass, const std::vector<FDisplayHdQuad>& Quads, float OriginX, float OriginY, const FHdAtlasTexture* Atlas) const;

	private:
		FHdPanelRenderer() = default;

		SdlKit::FGpuPipeline Pipeline;
		SdlKit::FGpuSampler Smooth;
		/** What stands for the atlas where there is none. */
		SDL_GPUTexture* ClearTexture = nullptr;
	};
}
