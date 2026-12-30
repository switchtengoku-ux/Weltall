#include "Rendering/HdPanelRendering.h"

#include "CommonRenderResources.h"
#include "GlobalShader.h"
#include "PipelineStateCache.h"
#include "RHICommandList.h"
#include "RHIStaticStates.h"
#include "RHITextureInitializer.h"
#include "RenderUtils.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "ShaderParameterStruct.h"

namespace
{
	class FHdPanelVS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FHdPanelVS);
		SHADER_USE_PARAMETER_STRUCT(FHdPanelVS, FGlobalShader);

		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FHdQuad>, Quads)
			SHADER_PARAMETER(FVector2f, TargetSize)
			SHADER_PARAMETER(FVector2f, Offset)
		END_SHADER_PARAMETER_STRUCT()
	};

	class FHdPanelPS final : public FGlobalShader
	{
	public:
		DECLARE_GLOBAL_SHADER(FHdPanelPS);
		SHADER_USE_PARAMETER_STRUCT(FHdPanelPS, FGlobalShader);

		BEGIN_SHADER_PARAMETER_STRUCT(FParameters, )
			SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FHdQuad>, Quads)
			SHADER_PARAMETER_TEXTURE(Texture2D, Atlas)
			SHADER_PARAMETER_SAMPLER(SamplerState, AtlasSampler)
		END_SHADER_PARAMETER_STRUCT()
	};

	BEGIN_SHADER_PARAMETER_STRUCT(FHdPanelPassParameters, )
		SHADER_PARAMETER_RDG_BUFFER_SRV(StructuredBuffer<FHdQuad>, Quads)
		RENDER_TARGET_BINDING_SLOTS()
	END_SHADER_PARAMETER_STRUCT()
}

IMPLEMENT_GLOBAL_SHADER(FHdPanelVS, "/Weltall/Private/HdPanel.usf", "MainVS", SF_Vertex);
IMPLEMENT_GLOBAL_SHADER(FHdPanelPS, "/Weltall/Private/HdPanel.usf", "MainPS", SF_Pixel);

FHdPanelAtlas::FHdPanelAtlas(int32 InWidth, int32 InHeight, const std::vector<uint8>& Coverage) : Width(InWidth), Height(InHeight)
{
	check(Width > 0 && Height > 0 && Coverage.size() == static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height));
	// White premultiplied by coverage, then each smaller size the average of four texels of the one before.
	TArray<uint8>& Full = Mips.AddDefaulted_GetRef();
	Full.SetNumUninitialized(Width * Height * 4);
	for (int32 Texel = 0; Texel < Width * Height; ++Texel)
	{
		const uint8 Alpha = Coverage[static_cast<std::size_t>(Texel)];
		Full[Texel * 4 + 0] = Alpha;
		Full[Texel * 4 + 1] = Alpha;
		Full[Texel * 4 + 2] = Alpha;
		Full[Texel * 4 + 3] = Alpha;
	}
	int32 MipWidth = Width;
	int32 MipHeight = Height;
	while (MipWidth > 1 && MipHeight > 1)
	{
		const int32 NextWidth = MipWidth / 2;
		const int32 NextHeight = MipHeight / 2;
		const TArray<uint8>& Larger = Mips.Last();
		TArray<uint8> Smaller;
		Smaller.SetNumUninitialized(NextWidth * NextHeight * 4);
		for (int32 Y = 0; Y < NextHeight; ++Y)
		{
			for (int32 X = 0; X < NextWidth; ++X)
			{
				for (int32 Channel = 0; Channel < 4; ++Channel)
				{
					const auto At = [&](int32 DX, int32 DY) { return static_cast<int32>(Larger[((Y * 2 + DY) * MipWidth + X * 2 + DX) * 4 + Channel]); };
					Smaller[(Y * NextWidth + X) * 4 + Channel] = static_cast<uint8>((At(0, 0) + At(1, 0) + At(0, 1) + At(1, 1) + 2) / 4);
				}
			}
		}
		Mips.Add(MoveTemp(Smaller));
		MipWidth = NextWidth;
		MipHeight = NextHeight;
	}
}

void FHdPanelAtlas::InitRHI(FRHICommandListBase& RHICmdList)
{
	const FRHITextureCreateDesc Desc = FRHITextureCreateDesc::Create2D(TEXT("HdPanelAtlas"), FIntPoint(Width, Height), PF_R8G8B8A8)
		.SetNumMips(static_cast<uint8>(Mips.Num()))
		.SetFlags(ETextureCreateFlags::ShaderResource)
		.SetInitialState(ERHIAccess::SRVMask)
		.SetInitActionInitializer();
	FRHITextureInitializer Initializer = RHICmdList.CreateTextureInitializer(Desc);
	int32 MipWidth = Width;
	int32 MipHeight = Height;
	for (int32 Mip = 0; Mip < Mips.Num(); ++Mip)
	{
		const FRHITextureSubresourceInitializer Subresource = Initializer.GetTexture2DSubresource(Mip);
		for (int32 Row = 0; Row < MipHeight; ++Row)
		{
			FMemory::Memcpy(static_cast<uint8*>(Subresource.Data) + Row * Subresource.Stride, Mips[Mip].GetData() + Row * MipWidth * 4, MipWidth * 4);
		}
		MipWidth = FMath::Max(MipWidth / 2, 1);
		MipHeight = FMath::Max(MipHeight / 2, 1);
	}
	Atlas = Initializer.Finalize();
}

void FHdPanelAtlas::ReleaseRHI()
{
	Atlas.SafeRelease();
}

void AddHdPanelPass(FRDGBuilder& GraphBuilder, FRDGTextureRef Output, FIntPoint Offset, const std::vector<Weltall::FDisplayHdQuad>& Quads,
	const Weltall::IDisplayHdAtlas* Atlas)
{
	if (Quads.empty())
	{
		return;
	}
	// Without an atlas a panel draws no glyph; black stands for it.
	FRHITexture* AtlasTexture = Atlas != nullptr ? static_cast<const FDisplayHdAtlas*>(Atlas)->Texture->Texture() : nullptr;
	if (AtlasTexture == nullptr)
	{
		AtlasTexture = GBlackTexture->TextureRHI.GetReference();
	}
	const uint32 Count = static_cast<uint32>(Quads.size());
	Weltall::FDisplayHdQuad* Copied = GraphBuilder.AllocPODArray<Weltall::FDisplayHdQuad>(Count);
	FMemory::Memcpy(Copied, Quads.data(), Count * sizeof(Weltall::FDisplayHdQuad));
	FRDGBufferRef Buffer = CreateStructuredBuffer(GraphBuilder, TEXT("HdPanelQuads"), sizeof(Weltall::FDisplayHdQuad), Count, Copied,
		Count * sizeof(Weltall::FDisplayHdQuad), ERDGInitialDataFlags::NoCopy);
	FHdPanelPassParameters* PassParameters = GraphBuilder.AllocParameters<FHdPanelPassParameters>();
	PassParameters->Quads = GraphBuilder.CreateSRV(Buffer);
	PassParameters->RenderTargets[0] = FRenderTargetBinding(Output, ERenderTargetLoadAction::ELoad);

	const FGlobalShaderMap* ShaderMap = GetGlobalShaderMap(GMaxRHIFeatureLevel);
	TShaderMapRef<FHdPanelVS> VertexShader(ShaderMap);
	TShaderMapRef<FHdPanelPS> PixelShader(ShaderMap);
	const FIntPoint TargetSize = Output->Desc.Extent;
	GraphBuilder.AddPass(RDG_EVENT_NAME("HdPanel"), PassParameters, ERDGPassFlags::Raster,
		[PassParameters, VertexShader, PixelShader, TargetSize, Offset, Count, AtlasTexture](FRDGAsyncTask, FRHICommandList& RHICmdList)
		{
			RHICmdList.SetViewport(0.0f, 0.0f, 0.0f, static_cast<float>(TargetSize.X), static_cast<float>(TargetSize.Y), 1.0f);
			FGraphicsPipelineStateInitializer State;
			RHICmdList.ApplyCachedRenderTargets(State);
			State.BlendState = TStaticBlendState<CW_RGBA, BO_Add, BF_One, BF_InverseSourceAlpha, BO_Add, BF_One, BF_InverseSourceAlpha>::GetRHI();
			State.RasterizerState = TStaticRasterizerState<FM_Solid, CM_None>::GetRHI();
			State.DepthStencilState = TStaticDepthStencilState<false, CF_Always>::GetRHI();
			State.BoundShaderState.VertexDeclarationRHI = GEmptyVertexDeclaration.VertexDeclarationRHI;
			State.BoundShaderState.VertexShaderRHI = VertexShader.GetVertexShader();
			State.BoundShaderState.PixelShaderRHI = PixelShader.GetPixelShader();
			State.PrimitiveType = PT_TriangleList;
			SetGraphicsPipelineState(RHICmdList, State, 0);
			FHdPanelVS::FParameters VertexParameters;
			VertexParameters.Quads = PassParameters->Quads;
			VertexParameters.TargetSize = FVector2f(TargetSize.X, TargetSize.Y);
			VertexParameters.Offset = FVector2f(Offset.X, Offset.Y);
			SetShaderParameters(RHICmdList, VertexShader, VertexShader.GetVertexShader(), VertexParameters);
			FHdPanelPS::FParameters PixelParameters;
			PixelParameters.Quads = PassParameters->Quads;
			PixelParameters.Atlas = AtlasTexture;
			PixelParameters.AtlasSampler = TStaticSamplerState<SF_Trilinear, AM_Clamp, AM_Clamp, AM_Clamp>::GetRHI();
			SetShaderParameters(RHICmdList, PixelShader, PixelShader.GetPixelShader(), PixelParameters);
			RHICmdList.DrawPrimitive(0, Count * 2, 1);
		});
}
