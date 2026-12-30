#include "Rendering/HdPanelRenderer.h"

#include "HdPanelMainPS.h"
#include "Kit/Gpu/FullscreenPipeline.h"
#include "Kit/Gpu/GpuTextures.h"
#include "Kit/Gpu/RenderPass.h"
#include "Rendering/BlendState.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace Weltall::Sdl
{
	namespace
	{
		/** HdPanel.hlsl's uniforms: the quad, then where the picture area lies, padded to the 16 bytes uniform buffers are counted in. */
		struct FParameters
		{
			FDisplayHdQuad Quad;
			float Origin[2] = {};
			float Padding[2] = {};
		};
		static_assert(sizeof(FParameters) == 112);

		/** The number of sizes of a texture Width x Height, down to one texel across or down. */
		uint32 LevelsOf(int32 Width, int32 Height)
		{
			uint32 Levels = 1;
			while (Width > 1 && Height > 1)
			{
				Width /= 2;
				Height /= 2;
				++Levels;
			}
			return Levels;
		}
	}

	FHdAtlasTexture::FHdAtlasTexture(int32 InWidth, int32 InHeight, std::vector<uint8> InCoverage)
		: Width(InWidth), Height(InHeight), Coverage(std::move(InCoverage))
	{
	}

	void FHdAtlasTexture::Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy)
	{
		if (Placed || Coverage.empty() || Width <= 0 || Height <= 0)
		{
			return;
		}
		// Each size the average of four texels of the one before, all in one transfer, the full size first.
		const uint32 Levels = LevelsOf(Width, Height);
		std::vector<std::vector<uint8>> Sizes{Coverage};
		for (uint32 Level = 1; Level < Levels; ++Level)
		{
			const int32 LargerWidth = std::max(Width >> (Level - 1), 1);
			const int32 SmallerWidth = std::max(Width >> Level, 1);
			const int32 SmallerHeight = std::max(Height >> Level, 1);
			const std::vector<uint8>& Larger = Sizes.back();
			std::vector<uint8> Smaller(static_cast<std::size_t>(SmallerWidth) * static_cast<std::size_t>(SmallerHeight));
			for (int32 Y = 0; Y < SmallerHeight; ++Y)
			{
				for (int32 X = 0; X < SmallerWidth; ++X)
				{
					const auto At = [&](int32 DX, int32 DY) { return static_cast<int32>(Larger[static_cast<std::size_t>((Y * 2 + DY) * LargerWidth + X * 2 + DX)]); };
					Smaller[static_cast<std::size_t>(Y * SmallerWidth + X)] = static_cast<uint8>((At(0, 0) + At(1, 0) + At(0, 1) + At(1, 1) + 2) / 4);
				}
			}
			Sizes.push_back(std::move(Smaller));
		}
		std::size_t Bytes = 0;
		for (const std::vector<uint8>& Size : Sizes)
		{
			Bytes += Size.size() * 4;
		}
		SDL_GPUTextureCreateInfo Info{};
		Info.type = SDL_GPU_TEXTURETYPE_2D;
		Info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
		Info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
		Info.width = static_cast<Uint32>(Width);
		Info.height = static_cast<Uint32>(Height);
		Info.layer_count_or_depth = 1;
		Info.num_levels = Levels;
		Info.sample_count = SDL_GPU_SAMPLECOUNT_1;
		SdlKit::FGpuTexture Made(Device, SDL_CreateGPUTexture(Device, &Info));
		const SdlKit::FGpuTransferBuffer Transfer = Made ? SdlKit::MakeFilledTransfer(Device, Bytes, [&Sizes](std::span<std::byte> Into)
		{
			std::size_t At = 0;
			for (const std::vector<uint8>& Size : Sizes)
			{
				for (const uint8 Covered : Size)
				{
					const std::byte Texel = static_cast<std::byte>(Covered);
					Into[At++] = Texel;
					Into[At++] = Texel;
					Into[At++] = Texel;
					Into[At++] = Texel;
				}
			}
		}) : SdlKit::FGpuTransferBuffer();
		if (!Transfer)
		{
			return;
		}
		Uint32 Offset = 0;
		for (uint32 Level = 0; Level < Levels; ++Level)
		{
			const int32 LevelWidth = std::max(Width >> Level, 1);
			const int32 LevelHeight = std::max(Height >> Level, 1);
			SDL_GPUTextureTransferInfo From{};
			From.transfer_buffer = Transfer.Get();
			From.offset = Offset;
			From.pixels_per_row = static_cast<Uint32>(LevelWidth);
			From.rows_per_layer = static_cast<Uint32>(LevelHeight);
			SDL_GPUTextureRegion Region{};
			Region.texture = Made.Get();
			Region.mip_level = Level;
			Region.w = static_cast<Uint32>(LevelWidth);
			Region.h = static_cast<Uint32>(LevelHeight);
			Region.d = 1;
			SDL_UploadToGPUTexture(Copy, &From, &Region, false);
			Offset += static_cast<Uint32>(Sizes[Level].size() * 4);
		}
		Placed = std::move(Made);
		Coverage = {};
	}

	std::unique_ptr<FHdPanelRenderer> FHdPanelRenderer::Create(SDL_GPUDevice* Device, SDL_GPUTextureFormat TargetFormat, SDL_GPUTexture* Clear)
	{
		SdlKit::FShaderBindings Bindings;
		Bindings.Samplers = 1;
		Bindings.UniformBuffers = 1;
		std::unique_ptr<FHdPanelRenderer> Renderer(new FHdPanelRenderer());
		Renderer->Pipeline = SdlKit::MakeFullscreenPipeline(Device, {HdPanelMainPSSpirv, HdPanelMainPSMsl, "MainPS"}, Bindings, TargetFormat,
			BlendState(EBlendState::Premultiplied));
		SDL_GPUSamplerCreateInfo Sampler{};
		Sampler.min_filter = SDL_GPU_FILTER_LINEAR;
		Sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
		Sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
		Sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		Sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		Sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
		Sampler.max_lod = 1000.0f;
		Renderer->Smooth = SdlKit::FGpuSampler(Device, SDL_CreateGPUSampler(Device, &Sampler));
		Renderer->ClearTexture = Clear;
		return Renderer->Pipeline && Renderer->Smooth ? std::move(Renderer) : nullptr;
	}

	void FHdPanelRenderer::Draw(const SdlKit::FRenderPass& Pass, const std::vector<FDisplayHdQuad>& Quads, float OriginX, float OriginY,
		const FHdAtlasTexture* Atlas) const
	{
		if (Quads.empty())
		{
			return;
		}
		SDL_BindGPUGraphicsPipeline(Pass.Handle(), Pipeline.Get());
		SDL_GPUTexture* Glyphs = Atlas != nullptr && Atlas->Texture() != nullptr ? Atlas->Texture() : ClearTexture;
		const SDL_GPUTextureSamplerBinding Binding{Glyphs, Smooth.Get()};
		SDL_BindGPUFragmentSamplers(Pass.Handle(), 0, &Binding, 1);
		for (const FDisplayHdQuad& Quad : Quads)
		{
			// The quad's pixels, and one more about those drawn from distances for their smoothed edges.
			const float Room = Quad.Shape[2] == static_cast<float>(EDisplayHdShape::Glyph) ? 0.0f : 1.0f;
			const int Left = static_cast<int>(std::floor(OriginX + Quad.Rect[0] - Room));
			const int Top = static_cast<int>(std::floor(OriginY + Quad.Rect[1] - Room));
			const int Right = static_cast<int>(std::ceil(OriginX + Quad.Rect[2] + Room));
			const int Bottom = static_cast<int>(std::ceil(OriginY + Quad.Rect[3] + Room));
			if (Right <= Left || Bottom <= Top || !Pass.SetArea({Left, Top, Right - Left, Bottom - Top}))
			{
				continue;
			}
			const FParameters Parameters{Quad, {OriginX, OriginY}, {}};
			SDL_PushGPUFragmentUniformData(Pass.Commands(), 0, &Parameters, sizeof(Parameters));
			SDL_DrawGPUPrimitives(Pass.Handle(), 3, 1, 0, 0);
		}
	}
}
