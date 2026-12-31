#include "Menu/MenuHdScene.h"

#include "Menu/MenuHdDrawing.h"

#include <algorithm>
#include <cmath>

namespace Weltall
{
	namespace
	{
		using namespace MenuHd;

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
				Draw.Text(WordFace, 34.0f, Panel.X + Draw.Px(68.0f), Middle + Draw.Px(11.0f), EAlign::Left, MenuHdCommandLabel(Root, Command),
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

	std::string_view MenuHdCommandLabel(const FMenuRootView& Root, int32 Command)
	{
		if (Command >= 0 && Command < FMenuRootView::CommandCount && !Root.Labels[static_cast<std::size_t>(Command)].empty())
		{
			return Root.Labels[static_cast<std::size_t>(Command)];
		}
		return MenuHdCommandLabel(Command, Root.bFrench);
	}

	bool MenuHdRootDrawable(const FMenuRootView& Root, const FHdFont& Font)
	{
		for (int32 Command = 0; Command < FMenuRootView::CommandCount; ++Command)
		{
			if (!Font.Has(WordFace, MenuHdCommandLabel(Root, Command)))
			{
				return false;
			}
		}
		for (const FMenuRootView::FMember& Member : Root.Members)
		{
			if (Member.Character != FMenuRootView::NoMember && !Font.Has(WordFace, Member.Name))
			{
				return false;
			}
		}
		return true;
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
