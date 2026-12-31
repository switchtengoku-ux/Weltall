#pragma once

#include "Display/DisplayHdPanel.h"
#include "Display/HdFont.h"
#include "Menu/MenuHdScene.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>

namespace Weltall
{
	/** What the HD menus' scenes draw with: the theme, the faces, panels and text, and parts moved as a whole. */
	namespace MenuHd
	{
		using FColor = std::array<float, 4>;

		/** A colour of the theme (#RRGGBB as one number) at Opacity, premultiplied. */
		constexpr FColor Rgb(uint32 Hex, float Opacity = 1.0f)
		{
			return {static_cast<float>(Hex >> 16 & 0xFF) / 255.0f * Opacity, static_cast<float>(Hex >> 8 & 0xFF) / 255.0f * Opacity,
				static_cast<float>(Hex & 0xFF) / 255.0f * Opacity, Opacity};
		}

		/** The overlay's theme (spec/theme.json): colours, the panels' opacity, the text's sizes for 1080 rows. */
		namespace Theme
		{
			constexpr float PanelOpacity = 0.86f;
			constexpr uint32 Panel = 0x0E1017;
			constexpr uint32 PanelTop = 0x1A1D27;
			constexpr uint32 Edge = 0xABA69B;
			constexpr uint32 Brass = 0xC7A66A;
			constexpr uint32 Text = 0xFFF2D8;
			constexpr uint32 Selection = 0x591727;
			constexpr uint32 SelectionDark = 0x2E0C15;
			constexpr uint32 Cursor = 0xEC2440;
			constexpr uint32 Hp = 0x39D5BF;
			constexpr uint32 Ep = 0xFFB53D;
			constexpr uint32 Track = 0x05060A;
			constexpr float Title = 44.0f;
			constexpr float Body = 30.0f;
			constexpr float Secondary = 25.0f;
		}

		/** The font's faces: an italic serif for words, capitals for numbers and short labels. */
		constexpr int32 WordFace = 0;
		constexpr int32 NumberFace = 1;

		enum class EAlign : uint8
		{
			Left,
			Centre,
			Right,
		};

		/** Draws the scene's pieces, sizes given for 1080 rows. */
		class FSceneDrawing
		{
		public:
			FSceneDrawing(const FHdFont& InFont, float InScale, FMenuHdScene& InScene) : Font(InFont), Scale(InScale), Front(InScene.Front) {}
			FSceneDrawing(const FHdFont& InFont, float InScale, std::vector<FDisplayHdQuad>& InFront) : Font(InFont), Scale(InScale), Front(InFront) {}

			float Px(float Design) const { return Design * Scale; }

			void Box(std::vector<FDisplayHdQuad>& Into, const FDisplayHdRect& Rect, const FColor& Top, const FColor& Bottom, const FColor& Border, float BorderWidth,
				float Radius, bool bLeftToRight = false) const
			{
				FDisplayHdQuad& Quad = Into.emplace_back();
				Quad.Rect = {Rect.X, Rect.Y, Rect.X + Rect.Width, Rect.Y + Rect.Height};
				Quad.Color0 = Top;
				Quad.Color1 = Bottom;
				Quad.BorderColor = Border;
				Quad.Shape = {Radius, BorderWidth, static_cast<float>(EDisplayHdShape::Box), bLeftToRight ? 1.0f : 0.0f};
			}

			void Shape(std::vector<FDisplayHdQuad>& Into, EDisplayHdShape Kind, const FDisplayHdRect& Rect, const FColor& Color) const
			{
				FDisplayHdQuad& Quad = Into.emplace_back();
				Quad.Rect = {Rect.X, Rect.Y, Rect.X + Rect.Width, Rect.Y + Rect.Height};
				Quad.Color0 = Color;
				Quad.Color1 = Color;
				Quad.Shape = {0.0f, 0.0f, static_cast<float>(Kind), 0.0f};
			}

			/** A panel: a dark fill lighter at its top, a brass rim, a faint inner line and a diamond at each corner. */
			void Panel(std::vector<FDisplayHdQuad>& Into, const FDisplayHdRect& Rect) const
			{
				Box(Into, Rect, Rgb(Theme::PanelTop, Theme::PanelOpacity), Rgb(Theme::Panel, Theme::PanelOpacity), Rgb(Theme::Brass), Px(2.0f), Px(10.0f));
				const float Inset = Px(7.0f);
				Box(Into, {Rect.X + Inset, Rect.Y + Inset, Rect.Width - 2.0f * Inset, Rect.Height - 2.0f * Inset}, {}, {}, Rgb(Theme::Edge, 0.35f), Px(1.0f), Px(6.0f));
				const float Size = Px(12.0f);
				for (const float X : {Rect.X, Rect.X + Rect.Width})
				{
					for (const float Y : {Rect.Y, Rect.Y + Rect.Height})
					{
						Shape(Into, EDisplayHdShape::Diamond, {X - Size * 0.5f, Y - Size * 0.5f, Size, Size}, Rgb(Theme::Brass));
					}
				}
			}

			/** Text on a baseline, with a soft shadow under it. */
			void Text(int32 FaceIndex, float Design, float X, float Baseline, EAlign Align, std::string_view Line, const FColor& Color) const
			{
				const float Pixels = Px(Design);
				const float Width = Font.Measure(FaceIndex, Pixels, Line);
				const float Left = Align == EAlign::Left ? X : Align == EAlign::Right ? X - Width : X - Width * 0.5f;
				const float Shadow = std::max(1.0f, Px(2.0f));
				Glyphs(FaceIndex, Pixels, Left + Shadow, Baseline + Shadow, Line, {0.0f, 0.0f, 0.0f, 0.6f * Color[3]});
				Glyphs(FaceIndex, Pixels, Left, Baseline, Line, Color);
			}

		private:
			void Glyphs(int32 FaceIndex, float Pixels, float Left, float Baseline, std::string_view Line, const FColor& Color) const
			{
				Font.AddText(Front, FaceIndex, Pixels, Left, Baseline, Line, Color);
			}

			const FHdFont& Font;
			float Scale;
			std::vector<FDisplayHdQuad>& Front;
		};

		/** A zone rectangle of the specification (fractions of the useful frame) in pixels. */
		inline FDisplayHdRect InFrame(const FDisplayHdRect& Frame, float X, float Y, float Width, float Height)
		{
			return {Frame.X + Frame.Width * X, Frame.Y + Frame.Height * Y, Frame.Width * Width, Frame.Height * Height};
		}

		/** Where the scene's two lists stood before a part was drawn, to move that part as a whole afterwards (Move). */
		struct FMark
		{
			std::size_t Back = 0;
			std::size_t Front = 0;
		};

		inline FMark MarkOf(const FMenuHdScene& Scene)
		{
			return {Scene.Back.size(), Scene.Front.size()};
		}

		/** The quads drawn since Mark moved by Dx, Dy and faded to Kept, premultiplied. */
		inline void Move(FMenuHdScene& Scene, const FMark& Mark, float Dx, float Dy, float Kept)
		{
			Kept = std::clamp(Kept, 0.0f, 1.0f);
			const auto Apply = [&](std::vector<FDisplayHdQuad>& Quads, std::size_t From)
			{
				for (std::size_t Index = From; Index < Quads.size(); ++Index)
				{
					FDisplayHdQuad& Quad = Quads[Index];
					Quad.Rect[0] += Dx;
					Quad.Rect[2] += Dx;
					Quad.Rect[1] += Dy;
					Quad.Rect[3] += Dy;
					if (Kept < 1.0f)
					{
						for (std::array<float, 4>* Color : {&Quad.Color0, &Quad.Color1, &Quad.BorderColor})
						{
							for (float& Channel : *Color)
							{
								Channel *= Kept;
							}
						}
					}
				}
			};
			Apply(Scene.Back, Mark.Back);
			Apply(Scene.Front, Mark.Front);
		}

		/** Slow at both ends. */
		inline float Smooth(float Value)
		{
			Value = std::clamp(Value, 0.0f, 1.0f);
			return Value * Value * (3.0f - 2.0f * Value);
		}
	}
}
