#include "Menu/MenuHdScene.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	namespace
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
			FSceneDrawing(const FHdFont& InFont, float InScale, FMenuHdScene& InScene) : Font(InFont), Scale(InScale), Scene(InScene) {}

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
				Font.AddText(Scene.Front, FaceIndex, Pixels, Left, Baseline, Line, Color);
			}

			const FHdFont& Font;
			float Scale;
			FMenuHdScene& Scene;
		};

		/** A zone rectangle of the specification (fractions of the useful frame) in pixels. */
		FDisplayHdRect InFrame(const FDisplayHdRect& Frame, float X, float Y, float Width, float Height)
		{
			return {Frame.X + Frame.Width * X, Frame.Y + Frame.Height * Y, Frame.Width * Width, Frame.Height * Height};
		}

		/** Where the scene's two lists stood before a part was drawn, to move that part as a whole afterwards (Move). */
		struct FMark
		{
			std::size_t Back = 0;
			std::size_t Front = 0;
		};

		FMark MarkOf(const FMenuHdScene& Scene)
		{
			return {Scene.Back.size(), Scene.Front.size()};
		}

		/** The quads drawn since Mark moved by Dx, Dy and faded to Kept, premultiplied. */
		void Move(FMenuHdScene& Scene, const FMark& Mark, float Dx, float Dy, float Kept)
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
		float Smooth(float Value)
		{
			Value = std::clamp(Value, 0.0f, 1.0f);
			return Value * Value * (3.0f - 2.0f * Value);
		}

		float Fraction(uint32 Value, uint32 Maximum)
		{
			return Maximum == 0 ? 0.0f : std::clamp(static_cast<float>(Value) / static_cast<float>(Maximum), 0.0f, 1.0f);
		}

		void DrawCommands(const FMenuRootView& Root, const FMenuHdMotion& Motion, const FSceneDrawing& Draw, FMenuHdScene& Scene, const FDisplayHdRect& Zone)
		{
			const float Pitch = std::min(Zone.Height / (FMenuRootView::CommandCount + 0.9f), Draw.Px(76.0f));
			const float Padding = Pitch * 0.45f;
			const FDisplayHdRect Panel{Zone.X, Zone.Y, std::min(Zone.Width, Draw.Px(300.0f)), Pitch * FMenuRootView::CommandCount + Padding * 2.0f};
			const FMark Whole = MarkOf(Scene);
			const FMark Box = MarkOf(Scene);
			Draw.Panel(Scene.Back, Panel);
			// The panel comes in with the first command, sliding a little from the left.
			const float PanelIn = Smooth(Motion.Commands);
			Move(Scene, Box, -Draw.Px(24.0f) * (1.0f - PanelIn), 0.0f, PanelIn);
			const FColor Text = Rgb(Theme::Text);
			// The band glides between two commands; the faint lines keep off the command it is nearest.
			const float Band = Motion.Band < 0.0f ? static_cast<float>(Root.Command) : Motion.Band;
			const int32 Nearest = static_cast<int32>(std::lround(Band));
			const float BandIn = std::clamp(Motion.Commands - static_cast<float>(Nearest), 0.0f, 1.0f);
			if (BandIn > 0.0f)
			{
				const FMark Chosen = MarkOf(Scene);
				const float Top = Panel.Y + Padding + Pitch * (static_cast<float>(FMenuRootView::CommandCount - 1) - Band);
				const FDisplayHdRect Bar{Panel.X + Draw.Px(12.0f), Top + Pitch * 0.1f, Panel.Width - Draw.Px(18.0f), Pitch * 0.8f};
				Draw.Box(Scene.Back, Bar, Rgb(Theme::Selection), Rgb(Theme::SelectionDark), Rgb(Theme::Brass, 0.9f), Draw.Px(1.5f), Draw.Px(4.0f), true);
				// The pointer sways a little, as the game's red pointer does.
				const float Height = Pitch * 0.5f;
				const float Sway = Draw.Px(3.0f) * std::sin(Motion.Seconds * 4.2f);
				Draw.Shape(Scene.Front, EDisplayHdShape::Pointer, {Panel.X - Height * 0.55f + Sway, Top + (Pitch - Height) * 0.5f, Height * 0.9f, Height},
					Rgb(Theme::Cursor));
				Move(Scene, Chosen, 0.0f, 0.0f, BandIn);
			}
			for (int32 Row = 0; Row < FMenuRootView::CommandCount; ++Row)
			{
				// Options at the top, Exit at the bottom: revealed from Exit up, each sliding in from the left.
				const int32 Command = FMenuRootView::CommandCount - 1 - Row;
				const float Shown = Smooth(Motion.Commands - static_cast<float>(Command));
				if (Shown <= 0.0f)
				{
					continue;
				}
				const FMark Line = MarkOf(Scene);
				const float Top = Panel.Y + Padding + Pitch * static_cast<float>(Row);
				if (Command != Nearest && Row > 0 && Command + 1 != Nearest)
				{
					// A faint line between two commands neither of which is chosen.
					Draw.Box(Scene.Back, {Panel.X + Draw.Px(40.0f), Top, Panel.Width - Draw.Px(70.0f), std::max(1.0f, Draw.Px(1.0f))}, Rgb(Theme::Edge, 0.22f),
						Rgb(Theme::Edge, 0.22f), {}, 0.0f, 0.0f);
				}
				const bool bShaded = Command == 2 && !Root.bGearCommand;
				const float IconSize = Draw.Px(14.0f);
				const float Middle = Top + Pitch * 0.5f;
				Draw.Shape(Scene.Front, EDisplayHdShape::Diamond, {Panel.X + Draw.Px(40.0f) - IconSize * 0.5f, Middle - IconSize * 0.5f, IconSize, IconSize},
					Rgb(Theme::Brass, bShaded ? 0.4f : 1.0f));
				Draw.Text(WordFace, 34.0f, Panel.X + Draw.Px(68.0f), Middle + Draw.Px(11.0f), EAlign::Left, MenuHdCommandLabel(Command, Root.bFrench),
					bShaded ? Rgb(Theme::Text, 0.45f) : Text);
				Move(Scene, Line, -Draw.Px(18.0f) * (1.0f - Shown), 0.0f, Shown);
			}
			Move(Scene, Whole, -(Panel.X + Panel.Width + Draw.Px(40.0f)) * Smooth(Motion.Away), 0.0f, Motion.Fade);
		}

		void DrawGauge(const FSceneDrawing& Draw, FMenuHdScene& Scene, const FDisplayHdRect& Track, float Filled, uint32 Color)
		{
			Draw.Box(Scene.Front, Track, Rgb(Theme::Track, 0.9f), Rgb(Theme::Track, 0.9f), Rgb(Theme::Edge, 0.6f), std::max(1.0f, Draw.Px(1.0f)), Track.Height * 0.5f);
			if (Filled > 0.0f)
			{
				const float Inset = std::max(1.0f, Draw.Px(2.0f));
				const FDisplayHdRect Fill{Track.X + Inset, Track.Y + Inset, (Track.Width - 2.0f * Inset) * Filled, Track.Height - 2.0f * Inset};
				Draw.Box(Scene.Front, Fill, Rgb(Color), Rgb(Color, 0.75f), {}, 0.0f, Fill.Height * 0.5f, true);
			}
		}

		void DrawMember(const FMenuRootView& Root, const FMenuRootView::FMember& Member, float Filling, const FSceneDrawing& Draw, FMenuHdScene& Scene,
			const FDisplayHdRect& Card, std::optional<FDisplayHdRect>& Portrait)
		{
			Draw.Panel(Scene.Back, Card);
			const float Pad = Draw.Px(12.0f);
			const float Side = Card.Height - 2.0f * Pad;
			Portrait = FDisplayHdRect{Card.X + Pad, Card.Y + Pad, Side, Side};
			const FColor Text = Rgb(Theme::Text);
			const FColor Label = Rgb(Theme::Text, 0.82f);
			const float Column = Card.X + Pad + Side + Draw.Px(22.0f);
			const float NextWidth = Card.Width * 0.27f;
			const float NextLeft = Card.X + Card.Width - NextWidth;
			const float GaugeRight = NextLeft - Draw.Px(18.0f);
			const float Row = (Card.Height - 2.0f * Pad) / 4.0f;
			const float Top = Card.Y + Pad;

			Draw.Text(WordFace, Theme::Title, Column, Top + Row * 0.95f, EAlign::Left, Member.Name, Text);
			Draw.Text(NumberFace, Theme::Body, Card.X + Card.Width - Draw.Px(24.0f), Top + Row * 0.9f, EAlign::Right, std::to_string(Member.Level), Text);
			const float LevelWidth = Draw.Px(Theme::Body) * 1.6f;
			Draw.Text(NumberFace, Theme::Secondary * 0.8f, Card.X + Card.Width - Draw.Px(30.0f) - LevelWidth, Top + Row * 0.9f, EAlign::Right,
				Root.bFrench ? "NV" : "LV", Label);

			struct FLine
			{
				std::string_view Name;
				uint16 Value;
				uint16 Maximum;
				uint32 Color;
			};
			const FLine Lines[2] = {{Root.bFrench ? "PV" : "HP", Member.Hp, Member.MaxHp, Theme::Hp}, {Root.bFrench ? "PE" : "EP", Member.Ep, Member.MaxEp, Theme::Ep}};
			for (int32 Index = 0; Index < 2; ++Index)
			{
				const FLine& Line = Lines[Index];
				const float Baseline = Top + Row * (1.85f + 1.45f * static_cast<float>(Index));
				Draw.Text(NumberFace, Theme::Secondary * 0.8f, Column, Baseline, EAlign::Left, Line.Name, Label);
				Draw.Text(NumberFace, Theme::Secondary, GaugeRight, Baseline, EAlign::Right, std::to_string(Line.Value) + " / " + std::to_string(Line.Maximum), Text);
				const float GaugeHeight = Draw.Px(11.0f);
				DrawGauge(Draw, Scene, {Column, Baseline + Draw.Px(8.0f), GaugeRight - Column, GaugeHeight}, Fraction(Line.Value, Line.Maximum) * Filling, Line.Color);
			}

			// The EXP to the next level, behind a thin brass line.
			Draw.Box(Scene.Back, {NextLeft, Top + Row * 1.2f, std::max(1.0f, Draw.Px(1.0f)), Row * 2.4f}, Rgb(Theme::Brass, 0.7f), Rgb(Theme::Brass, 0.7f), {}, 0.0f, 0.0f);
			const float NextCentre = NextLeft + NextWidth * 0.5f;
			Draw.Text(WordFace, Theme::Secondary, NextCentre, Top + Row * 2.1f, EAlign::Centre, Root.bFrench ? "Suivant" : "Next", Label);
			Draw.Text(NumberFace, Theme::Body, NextCentre, Top + Row * 3.05f, EAlign::Centre, MenuHdNumber(Member.ExpToNext, Root.bFrench), Text);
		}

		void DrawResources(const FMenuRootView& Root, bool bPlayTime, const FSceneDrawing& Draw, FMenuHdScene& Scene, const FDisplayHdRect& Zone)
		{
			const float Width = std::min(Zone.Width, Draw.Px(360.0f));
			const float Height = std::min(Zone.Height * 0.45f, Draw.Px(62.0f));
			const float Left = Zone.X + Zone.Width - Width;
			const FDisplayHdRect Gold{Left, Zone.Y, Width, Height};
			const FDisplayHdRect Time{Left, Zone.Y + Height + Draw.Px(14.0f), Width, Height};
			const FColor Text = Rgb(Theme::Text);
			const int32 Boxes = bPlayTime ? 2 : 1;
			for (int32 Index = 0; Index < Boxes; ++Index)
			{
				const FDisplayHdRect& Box = Index == 0 ? Gold : Time;
				Draw.Panel(Scene.Back, Box);
				const float Icon = Height * 0.36f;
				Draw.Shape(Scene.Front, EDisplayHdShape::Diamond, {Box.X + Draw.Px(30.0f), Box.Y + (Height - Icon) * 0.5f, Icon, Icon}, Rgb(Theme::Brass));
			}
			const float Baseline = Height * 0.5f + Draw.Px(Theme::Body) * 0.36f;
			Draw.Text(NumberFace, Theme::Body, Gold.X + Width - Draw.Px(28.0f), Gold.Y + Baseline, EAlign::Right, MenuHdNumber(Root.Gold, Root.bFrench) + " G", Text);
			if (bPlayTime)
			{
				Draw.Text(NumberFace, Theme::Body, Time.X + Width * 0.56f, Time.Y + Baseline, EAlign::Centre, MenuHdPlayTime(Root.PlayTime), Text);
			}
		}
	}

	std::string_view MenuHdCommandLabel(int32 Command, bool bFrench)
	{
		static constexpr std::string_view English[FMenuRootView::CommandCount] = {"Exit", "File", "Gear", "Abilities", "Items", "Equip", "Status", "Options"};
		static constexpr std::string_view French[FMenuRootView::CommandCount] = {"Quitter", "Fichier", "Gear", "Aptitudes", "Objets", "\xC3\x89quiper",
			"\xC3\x89tat", "Options"};
		if (Command < 0 || Command >= FMenuRootView::CommandCount)
		{
			return {};
		}
		return (bFrench ? French : English)[Command];
	}

	std::string MenuHdNumber(uint32 Number, bool bFrench)
	{
		const std::string Digits = std::to_string(Number);
		std::string Out;
		for (std::size_t Index = 0; Index < Digits.size(); ++Index)
		{
			if (Index > 0 && (Digits.size() - Index) % 3 == 0)
			{
				Out += bFrench ? ' ' : ',';
			}
			Out += Digits[Index];
		}
		return Out;
	}

	std::string MenuHdPlayTime(uint32 Vblanks)
	{
		const uint32 Seconds = Vblanks / 60;
		const uint32 Hours = std::min<uint32>(Seconds / 3600, 999);
		char Text[16]{};
		const auto Two = [](char* At, uint32 Value)
		{
			At[0] = static_cast<char>('0' + Value / 10 % 10);
			At[1] = static_cast<char>('0' + Value % 10);
		};
		Text[0] = static_cast<char>('0' + Hours / 100);
		Two(Text + 1, Hours % 100);
		Text[3] = ':';
		Two(Text + 4, Seconds / 60 % 60);
		Text[6] = ':';
		Two(Text + 7, Seconds % 60);
		return std::string(Text, 9);
	}

	void BuildMenuHdScene(const FMenuRootView& Root, const FMenuHdMotion& Motion, const FHdFont& Font, float Width, float Height, FMenuHdScene& Scene)
	{
		Scene.Back.clear();
		Scene.Front.clear();
		Scene.Portraits = {};
		if (!Root.bShown || Width <= 0.0f || Height <= 0.0f)
		{
			return;
		}
		// A centred zone at most 2.4 times as wide as high, 3% off each edge.
		const float ZoneWidth = std::min(Width, 2.4f * Height);
		const FDisplayHdRect Frame{(Width - ZoneWidth) * 0.5f + ZoneWidth * 0.03f, Height * 0.03f, ZoneWidth * 0.94f, Height * 0.94f};
		const FSceneDrawing Draw(Font, Height / 1080.0f, Scene);

		DrawCommands(Root, Motion, Draw, Scene, InFrame(Frame, 0.0f, 0.04f, 0.19f, 0.89f));
		const FDisplayHdRect Party = InFrame(Frame, 0.66f, 0.04f, 0.34f, 0.7f);
		const float Gap = Draw.Px(16.0f);
		const float CardHeight = std::min((Party.Height - 2.0f * Gap) / 3.0f, Draw.Px(190.0f));
		const float CardWidth = std::min(Party.Width, Draw.Px(620.0f));
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			const FMenuRootView::FMember& Member = Root.Members[static_cast<std::size_t>(Slot)];
			if (Member.Character == FMenuRootView::NoMember)
			{
				continue;
			}
			// The panel slides in from past the right edge as the game's does, its gauges filling as it comes.
			const float In = std::clamp(Motion.PanelsIn[static_cast<std::size_t>(Slot)], 0.0f, 1.0f);
			if (In <= 0.0f)
			{
				continue;
			}
			const FDisplayHdRect Card{Party.X + Party.Width - CardWidth, Party.Y + (CardHeight + Gap) * static_cast<float>(Slot), CardWidth, CardHeight};
			const float Dx = (Width - Card.X) * (1.0f - In);
			const FMark Mark = MarkOf(Scene);
			std::optional<FDisplayHdRect>& Portrait = Scene.Portraits[static_cast<std::size_t>(Slot)];
			DrawMember(Root, Member, Smooth(In), Draw, Scene, Card, Portrait);
			Move(Scene, Mark, Dx, 0.0f, 1.0f);
			if (Portrait)
			{
				Portrait->X += Dx;
			}
		}
		// The gold and time rise a little into place as they come.
		const float Resources = Smooth(Motion.Resources) * std::clamp(Motion.Fade, 0.0f, 1.0f);
		if (Resources > 0.0f)
		{
			const FMark Mark = MarkOf(Scene);
			DrawResources(Root, Motion.bPlayTime, Draw, Scene, InFrame(Frame, 0.73f, 0.78f, 0.27f, 0.2f));
			const FDisplayHdRect Zone = InFrame(Frame, 0.73f, 0.78f, 0.27f, 0.2f);
			Move(Scene, Mark, (Width - Zone.X) * Smooth(Motion.Away), Draw.Px(16.0f) * (1.0f - Smooth(Motion.Resources)), Resources);
		}
	}

	void FMenuHdRootScene::Lay(float Width, float Height, FDisplayHdLaid& Laid) const
	{
		Laid = {};
		if (!Font)
		{
			return;
		}
		FMenuHdScene Scene;
		BuildMenuHdScene(Root, Motion, *Font, Width, Height, Scene);
		Laid.Quads = std::move(Scene.Back);
		Laid.UnderPictures = Laid.Quads.size();
		Laid.Quads.insert(Laid.Quads.end(), Scene.Front.begin(), Scene.Front.end());
		Laid.Places.assign(Scene.Portraits.begin(), Scene.Portraits.end());
		if (Opacity < 1.0f)
		{
			// Premultiplied: every channel scales.
			const float Kept = std::clamp(Opacity, 0.0f, 1.0f);
			for (FDisplayHdQuad& Quad : Laid.Quads)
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
	}
}
