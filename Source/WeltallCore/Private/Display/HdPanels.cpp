#include "Display/HdPanels.h"

#include "Display/DisplayDevice.h"
#include "Graphics/Png.h"
#include "Host/GameContent.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>

namespace Weltall
{
	namespace
	{
		/** The largest atlas read: 4096 x 4096. */
		constexpr int64 MostAtlasPixels = 4096LL * 4096;

		using FColor = std::array<float, 4>;

		/** #RRGGBB as one number at Opacity, premultiplied. */
		constexpr FColor Rgb(uint32 Hex, float Opacity = 1.0f)
		{
			return {static_cast<float>(Hex >> 16 & 0xFF) / 255.0f * Opacity, static_cast<float>(Hex >> 8 & 0xFF) / 255.0f * Opacity,
				static_cast<float>(Hex & 0xFF) / 255.0f * Opacity, Opacity};
		}

		FDisplayHdQuad Quad(EDisplayHdShape Shape, float Left, float Top, float Right, float Bottom, const FColor& Color)
		{
			FDisplayHdQuad Made;
			Made.Rect = {Left, Top, Right, Bottom};
			Made.Color0 = Color;
			Made.Color1 = Color;
			Made.Shape = {0.0f, 0.0f, static_cast<float>(Shape), 0.0f};
			return Made;
		}

		/** The trial: a panel a third of the picture wide, its corners' diamonds, a pointer at its left and a line of text. */
		class FTrialScene final : public IDisplayHdScene
		{
		public:
			explicit FTrialScene(std::shared_ptr<const FHdFont> InFont) : Font(std::move(InFont)) {}

			void Lay(float Width, float Height, FDisplayHdLaid& Laid) const override
			{
				Laid = {};
				std::vector<FDisplayHdQuad>& Quads = Laid.Quads;
				const float Scale = Height / 1080.0f;
				const float PanelWidth = std::min(Width * 0.9f, 640.0f * Scale);
				const float PanelHeight = 160.0f * Scale;
				const float Left = (Width - PanelWidth) * 0.5f;
				const float Top = (Height - PanelHeight) * 0.5f;
				FDisplayHdQuad& Panel = Quads.emplace_back(Quad(EDisplayHdShape::Box, Left, Top, Left + PanelWidth, Top + PanelHeight, Rgb(0x1A1D27, 0.86f)));
				Panel.Color1 = Rgb(0x0E1017, 0.86f);
				Panel.BorderColor = Rgb(0xC7A66A);
				Panel.Shape[0] = 10.0f * Scale;
				Panel.Shape[1] = 2.0f * Scale;
				const float Diamond = 12.0f * Scale;
				for (const float X : {Left, Left + PanelWidth})
				{
					for (const float Y : {Top, Top + PanelHeight})
					{
						Quads.push_back(Quad(EDisplayHdShape::Diamond, X - Diamond * 0.5f, Y - Diamond * 0.5f, X + Diamond * 0.5f, Y + Diamond * 0.5f, Rgb(0xC7A66A)));
					}
				}
				const float Pointer = 40.0f * Scale;
				const float Middle = Top + PanelHeight * 0.5f;
				Quads.push_back(Quad(EDisplayHdShape::Pointer, Left - Pointer * 0.6f, Middle - Pointer * 0.5f, Left + Pointer * 0.3f, Middle + Pointer * 0.5f,
					Rgb(0xEC2440)));
				if (Font != nullptr)
				{
					constexpr std::string_view Line = "Weltall HD panel";
					const float Pixels = 56.0f * Scale;
					const float TextLeft = (Width - Font->Measure(0, Pixels, Line)) * 0.5f;
					Font->AddText(Quads, 0, Pixels, TextLeft, Middle + Pixels * 0.3f, Line, Rgb(0xFFF2D8));
				}
			}

		private:
			std::shared_ptr<const FHdFont> Font;
		};
	}

	FHdPanels::FHdPanels(IDisplayDevice& InDevice) : Device(InDevice)
	{
		constexpr const char* TrialVariable = "WELTALL_HD_PANEL_TRIAL";
#if defined(_WIN32)
		char* Trial = nullptr;
		std::size_t Length = 0;
		bTrial = _dupenv_s(&Trial, &Length, TrialVariable) == 0 && Trial != nullptr && *Trial != '\0';
		std::free(Trial);
#else
		const char* Trial = std::getenv(TrialVariable);
		bTrial = Trial != nullptr && *Trial != '\0';
#endif
	}

	std::optional<FError> FHdPanels::UseFont(const IGameContent& Content)
	{
		KeptFont.reset();
		SharedAtlas.reset();
		auto Text = Content.Read(FontText);
		if (!Text)
		{
			return Text.Error();
		}
		auto Font = FHdFont::Read({reinterpret_cast<const char*>(Text->data()), Text->size()});
		if (!Font)
		{
			return Font.Error();
		}
		auto Png = Content.Read(FontPicture);
		if (!Png)
		{
			return Png.Error();
		}
		auto Picture = ReadPng(*Png, MostAtlasPixels);
		if (!Picture)
		{
			return FError{"The HD font's picture cannot be read: " + Picture.Error().Message};
		}
		if (Picture->Width != Font->AtlasWidth() || Picture->Height != Font->AtlasHeight())
		{
			return FError{"The HD font's picture is not the size its text gives."};
		}
		std::vector<uint8> Coverage(static_cast<std::size_t>(Picture->Width) * static_cast<std::size_t>(Picture->Height));
		for (std::size_t Texel = 0; Texel < Coverage.size(); ++Texel)
		{
			Coverage[Texel] = Picture->Pixels[Texel * 4 + 3];
		}
		SharedAtlas = Device.MakeHdAtlas(Picture->Width, Picture->Height, std::move(Coverage));
		KeptFont = std::make_shared<const FHdFont>(std::move(*Font));
		return std::nullopt;
	}

	void FHdPanels::AddTrial(FDisplayFrame& Frame) const
	{
		if (bTrial)
		{
			Frame.Layers.emplace_back(FDisplayHdPanel{std::make_shared<FTrialScene>(KeptFont), SharedAtlas});
		}
	}
}
