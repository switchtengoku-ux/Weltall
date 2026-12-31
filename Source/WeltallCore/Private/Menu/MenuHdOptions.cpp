#include "Menu/MenuHdOptions.h"

#include "Menu/MenuHdDrawing.h"

namespace Weltall
{
	namespace
	{
		using namespace MenuHd;

		/** The layout, for 1080 rows. */
		constexpr float PanelWidth = 1280.0f;
		constexpr float HeaderTop = 46.0f;
		constexpr float ListTop = 150.0f;
		constexpr float Pitch = 52.0f;
		constexpr float Padding = 24.0f;
		constexpr float HelpGap = 22.0f;
		constexpr float HelpHeight = 196.0f;
		constexpr float HelpPitch = 40.0f;

		/** The help's three pieces as one text. */
		std::string HelpText(const FMenuOptionsView& View)
		{
			std::string Text;
			for (const std::string& Piece : View.Help)
			{
				const std::size_t First = Piece.find_first_not_of(' ');
				if (First == std::string::npos)
				{
					continue;
				}
				const std::size_t Last = Piece.find_last_not_of(' ');
				if (!Text.empty())
				{
					Text += ' ';
				}
				Text.append(Piece, First, Last - First + 1);
			}
			return Text;
		}

		/** The size a line is drawn at to fit Width, from Design down to three quarters of it. */
		float Fitted(const FHdFont& Font, int32 FaceIndex, float Design, float Scale, float Width, std::string_view Line)
		{
			const float Wide = Font.Measure(FaceIndex, Design * Scale, Line);
			return Wide <= Width || Wide <= 0.0f ? Design : std::max(Design * 0.75f, Design * Width / Wide);
		}
	}

	int32 MenuHdOptionsVisible(const FMenuOptionsView& View)
	{
		return View.bCells ? MenuGameOptionsRows : MenuHdOptionsRows;
	}

	int32 MenuHdOptionsTop(const FMenuOptionsView& View)
	{
		if (View.bCells)
		{
			return std::clamp(View.Top, 0, std::max(static_cast<int32>(View.Rows.size()) - MenuGameOptionsRows, 0));
		}
		// Two rows over the game's first, so its seven stand in the middle of the eleven, the cursor among them.
		const int32 Last = std::max(static_cast<int32>(View.Rows.size()) - MenuHdOptionsRows, 0);
		int32 Top = std::clamp(View.Top - 2, 0, Last);
		Top = std::min(Top, View.Row);
		Top = std::max(Top, View.Row - MenuHdOptionsRows + 1);
		return std::clamp(Top, 0, Last);
	}

	bool MenuHdOptionsDrawable(const FMenuOptionsView& View, const FHdFont& Font)
	{
		if (!Font.Has(NumberFace, View.Title))
		{
			return false;
		}
		for (const FMenuOptionsView::FRow& Row : View.Rows)
		{
			if (!Font.Has(Row.bHeading ? NumberFace : WordFace, Row.Label) || !Font.Has(WordFace, Row.Value))
			{
				return false;
			}
		}
		for (const std::string& Piece : View.Help)
		{
			if (!Font.Has(WordFace, Piece))
			{
				return false;
			}
		}
		return true;
	}

	std::vector<std::string> MenuHdWrap(const FHdFont& Font, int32 FaceIndex, float Pixels, float Width, std::string_view Text)
	{
		std::vector<std::string> Lines;
		std::string Line;
		std::size_t At = 0;
		while (At < Text.size())
		{
			const std::size_t Space = Text.find(' ', At);
			const std::string_view Word = Text.substr(At, Space == std::string_view::npos ? std::string_view::npos : Space - At);
			At = Space == std::string_view::npos ? Text.size() : Space + 1;
			if (Word.empty())
			{
				continue;
			}
			const std::string Longer = Line.empty() ? std::string(Word) : Line + ' ' + std::string(Word);
			if (!Line.empty() && Font.Measure(FaceIndex, Pixels, Longer) > Width)
			{
				Lines.push_back(std::move(Line));
				Line = std::string(Word);
			}
			else
			{
				Line = Longer;
			}
		}
		if (!Line.empty())
		{
			Lines.push_back(std::move(Line));
		}
		return Lines;
	}

	void BuildMenuHdOptions(const FMenuOptionsView& View, const FMenuHdOptionsMotion& Motion, const FHdFont& Font, float Width, float Height,
		std::vector<FDisplayHdQuad>& Quads, std::optional<FDisplayHdRect>* Picture, std::array<std::optional<FDisplayHdRect>, MenuGameOptionsRows>* Cells)
	{
		Quads.clear();
		if (Picture != nullptr)
		{
			Picture->reset();
		}
		if (Cells != nullptr)
		{
			*Cells = {};
		}
		const float Open = std::clamp(Motion.Open, 0.0f, 1.0f);
		if (!View.bShown || Width <= 0.0f || Height <= 0.0f || Open <= 0.0f)
		{
			return;
		}
		const float Scale = Height / 1080.0f;
		FMenuHdScene Scene;
		const FSceneDrawing Draw(Font, Scale, Scene);
		const float PanelW = std::min(Width * 0.92f, Draw.Px(PanelWidth));
		const float Left = (Width - PanelW) * 0.5f;

		// The header: the page's title, and a diamond for each page L1 and R1 turn, the page's lit.
		Draw.Panel(Scene.Back, {Left + PanelW * 0.22f, Draw.Px(HeaderTop), PanelW * 0.56f, Draw.Px(88.0f)});
		const float TitleSize = Fitted(Font, NumberFace, Theme::Title, Scale, PanelW * 0.5f, View.Title);
		Draw.Text(NumberFace, TitleSize, Width * 0.5f, Draw.Px(HeaderTop + 52.0f), EAlign::Centre, View.Title, Rgb(Theme::Brass));
		if (View.Pages > 1)
		{
			const float Size = Draw.Px(11.0f);
			const float Step = Draw.Px(22.0f);
			const float First = Width * 0.5f - Step * static_cast<float>(View.Pages - 1) * 0.5f;
			for (int32 Page = 0; Page < View.Pages; ++Page)
			{
				const bool bThis = Page == View.Page;
				Draw.Shape(Scene.Back, EDisplayHdShape::Diamond, {First + Step * static_cast<float>(Page) - Size * 0.5f, Draw.Px(HeaderTop + 70.0f), Size, Size},
					bThis ? Rgb(Theme::Brass) : Rgb(Theme::Edge, 0.35f));
			}
		}

		// The list: label at the left, value at the right; headings in brass capitals; read-only rows dimmed.
		const int32 Count = static_cast<int32>(View.Rows.size());
		// The Controls page shows the game's seven rows, taller, its pictures of keys in them.
		const int32 Visible = MenuHdOptionsVisible(View);
		const float RowPitch = Pitch * static_cast<float>(MenuHdOptionsRows) / static_cast<float>(Visible);
		const int32 Top = MenuHdOptionsTop(View);
		const int32 Shown = std::min(Count - Top, Visible);
		const FDisplayHdRect List{Left, Draw.Px(ListTop), PanelW, Draw.Px(2.0f * Padding + RowPitch * static_cast<float>(Visible))};
		Draw.Panel(Scene.Back, List);
		const float RowLeft = List.X + Draw.Px(Padding);
		const float RowWidth = List.Width - 2.0f * Draw.Px(Padding) - Draw.Px(28.0f);
		const float FirstRow = List.Y + Draw.Px(Padding);
		const float Band = std::clamp(Motion.Band < 0.0f ? static_cast<float>(View.Row) : Motion.Band, static_cast<float>(Top),
			static_cast<float>(Top + std::max(Shown, 1) - 1));
		if (View.Row >= Top && View.Row < Top + Shown)
		{
			const float Y = FirstRow + Draw.Px(RowPitch) * (Band - static_cast<float>(Top));
			Draw.Box(Scene.Back, {RowLeft, Y + Draw.Px(3.0f), RowWidth, Draw.Px(RowPitch - 6.0f)}, Rgb(Theme::Selection, 0.95f), Rgb(Theme::SelectionDark, 0.4f),
				Rgb(Theme::Brass, 0.5f), Draw.Px(1.0f), Draw.Px(6.0f), true);
			const float Size = Draw.Px(26.0f);
			const float Sway = Draw.Px(3.0f) * std::sin(Motion.Seconds * 4.2f);
			Draw.Shape(Scene.Back, EDisplayHdShape::Pointer, {RowLeft - Size * 0.9f + Sway, Y + (Draw.Px(RowPitch) - Size) * 0.5f, Size * 0.8f, Size}, Rgb(Theme::Cursor));
		}
		for (int32 Slot = 0; Slot < Shown; ++Slot)
		{
			const FMenuOptionsView::FRow& Row = View.Rows[static_cast<std::size_t>(Top + Slot)];
			const float Baseline = FirstRow + Draw.Px(RowPitch) * static_cast<float>(Slot) + Draw.Px(RowPitch * 0.68f);
			const float Faded = Row.bReadOnly ? 0.55f : 1.0f;
			if (Row.bHeading)
			{
				const float Size = Fitted(Font, NumberFace, Theme::Secondary, Scale, RowWidth, Row.Label);
				Draw.Text(NumberFace, Size, RowLeft + Draw.Px(8.0f), Baseline, EAlign::Left, Row.Label, Rgb(Theme::Brass));
				const float Rule = RowLeft + Draw.Px(16.0f) + Font.Measure(NumberFace, Draw.Px(Size), Row.Label);
				if (Rule < RowLeft + RowWidth)
				{
					Draw.Box(Scene.Back, {Rule, Baseline - Draw.Px(9.0f), RowLeft + RowWidth - Rule, Draw.Px(1.5f)}, Rgb(Theme::Brass, 0.35f), Rgb(Theme::Brass, 0.0f),
						{}, 0.0f, 0.0f, true);
				}
				continue;
			}
			const bool bChosen = Top + Slot == View.Row;
			if (Row.bCells)
			{
				// The game's pictures of its keys, in the row's right half.
				const float RowTop = FirstRow + Draw.Px(RowPitch) * static_cast<float>(Slot);
				const float Inset = Draw.Px(10.0f);
				if (Cells != nullptr && static_cast<std::size_t>(Slot) < Cells->size())
				{
					(*Cells)[static_cast<std::size_t>(Slot)] = FDisplayHdRect{RowLeft + RowWidth * 0.45f, RowTop + Inset, RowWidth * 0.55f - Inset, Draw.Px(RowPitch) - 2.0f * Inset};
				}
				const float LabelSize = Fitted(Font, WordFace, Theme::Body, Scale, RowWidth * 0.42f, Row.Label);
				Draw.Text(WordFace, LabelSize, RowLeft + Draw.Px(22.0f), Baseline, EAlign::Left, Row.Label, Rgb(Theme::Text, Faded));
				continue;
			}
			const float ValueRight = RowLeft + RowWidth - Draw.Px(Row.bTyping ? 24.0f : bChosen && !Row.bReadOnly ? 34.0f : 14.0f);
			if (Row.bTyping && std::fmod(Motion.Seconds, 1.0f) < 0.6f)
			{
				// The caret, blinking at the value's end.
				Draw.Box(Scene.Back, {ValueRight + Draw.Px(5.0f), Baseline - Draw.Px(24.0f), Draw.Px(3.0f), Draw.Px(30.0f)}, Rgb(Theme::Text), Rgb(Theme::Text), {}, 0.0f, 0.0f);
			}
			const float ValueWidth = Font.Measure(WordFace, Draw.Px(Theme::Body), Row.Value);
			const float LabelRoom = std::max(RowWidth * 0.4f, ValueRight - ValueWidth - Draw.Px(24.0f) - (RowLeft + Draw.Px(22.0f)));
			const float LabelSize = Fitted(Font, WordFace, Theme::Body, Scale, LabelRoom, Row.Label);
			Draw.Text(WordFace, LabelSize, RowLeft + Draw.Px(22.0f), Baseline, EAlign::Left, Row.Label, Rgb(Theme::Text, Faded));
			if (Row.Value.empty())
			{
				continue;
			}
			const float ValueSize = Fitted(Font, WordFace, Theme::Body, Scale, RowWidth * 0.55f, Row.Value);
			Draw.Text(WordFace, ValueSize, ValueRight, Baseline, EAlign::Right, Row.Value, Rgb(bChosen ? Theme::Text : Theme::Brass, Faded));
			if (bChosen && !Row.bReadOnly && !Row.bTyping)
			{
				// Left and Right change it: a diamond each side.
				const float Size = Draw.Px(9.0f);
				const float Middle = Baseline - Draw.Px(10.0f) - Size * 0.5f;
				const float Wide = Font.Measure(WordFace, Draw.Px(ValueSize), Row.Value);
				Draw.Shape(Scene.Back, EDisplayHdShape::Diamond, {ValueRight - Wide - Draw.Px(14.0f) - Size, Middle, Size, Size}, Rgb(Theme::Brass));
				Draw.Shape(Scene.Back, EDisplayHdShape::Diamond, {ValueRight + Draw.Px(14.0f), Middle, Size, Size}, Rgb(Theme::Brass));
			}
		}
		// The scroll bar, when the page has more rows than it shows.
		if (Count > Visible)
		{
			const float TrackX = List.X + List.Width - Draw.Px(Padding) - Draw.Px(8.0f);
			const float TrackHeight = Draw.Px(RowPitch * static_cast<float>(Visible));
			Draw.Box(Scene.Back, {TrackX, FirstRow, Draw.Px(6.0f), TrackHeight}, Rgb(Theme::Track, 0.8f), Rgb(Theme::Track, 0.8f), {}, 0.0f, Draw.Px(3.0f));
			const float KnobHeight = std::max(TrackHeight * static_cast<float>(Visible) / static_cast<float>(Count), Draw.Px(24.0f));
			const float KnobY = FirstRow + (TrackHeight - KnobHeight) * static_cast<float>(Top) / static_cast<float>(Count - Visible);
			Draw.Box(Scene.Back, {TrackX, KnobY, Draw.Px(6.0f), KnobHeight}, Rgb(Theme::Brass), Rgb(Theme::Brass, 0.7f), {}, 0.0f, Draw.Px(3.0f));
		}

		// The help, cut to the panel's width.
		const std::string Help = HelpText(View);
		const FDisplayHdRect HelpBox{Left, List.Y + List.Height + Draw.Px(HelpGap), PanelW, Draw.Px(HelpHeight)};
		Draw.Panel(Scene.Back, HelpBox);
		// The picture beside the help (an achievement's): a square at its left, the help moved past it.
		float HelpLeft = HelpBox.X + Draw.Px(Padding + 16.0f);
		if (View.bPicture)
		{
			const float Side = HelpBox.Height - 2.0f * Draw.Px(Padding);
			const FDisplayHdRect Place{HelpBox.X + Draw.Px(Padding), HelpBox.Y + Draw.Px(Padding), Side, Side};
			Draw.Box(Scene.Back, Place, Rgb(Theme::Track, 0.6f), Rgb(Theme::Track, 0.6f), Rgb(Theme::Brass, 0.6f), Draw.Px(1.0f), Draw.Px(4.0f));
			if (Picture != nullptr)
			{
				const float Inset = Draw.Px(4.0f);
				*Picture = FDisplayHdRect{Place.X + Inset, Place.Y + Inset, Place.Width - 2.0f * Inset, Place.Height - 2.0f * Inset};
			}
			HelpLeft = Place.X + Place.Width + Draw.Px(24.0f);
		}
		if (!Help.empty())
		{
			const float Room = HelpBox.X + HelpBox.Width - Draw.Px(Padding + 16.0f) - HelpLeft;
			const int32 Fit = static_cast<int32>((HelpHeight - 2.0f * Padding) / HelpPitch);
			float Size = Theme::Body;
			std::vector<std::string> Lines = MenuHdWrap(Font, WordFace, Draw.Px(Size), Room, Help);
			if (static_cast<int32>(Lines.size()) > Fit)
			{
				Size = Theme::Secondary;
				Lines = MenuHdWrap(Font, WordFace, Draw.Px(Size), Room, Help);
			}
			const float Step = Draw.Px(HelpPitch) * Size / Theme::Body;
			const float Block = Step * static_cast<float>(std::min(static_cast<int32>(Lines.size()), Fit + 1));
			float Baseline = HelpBox.Y + (HelpBox.Height - Block) * 0.5f + Step * 0.72f;
			for (std::size_t Line = 0; Line < Lines.size() && Baseline < HelpBox.Y + HelpBox.Height; ++Line, Baseline += Step)
			{
				Draw.Text(WordFace, Size, HelpLeft, Baseline, EAlign::Left, Lines[Line], Rgb(Theme::Text, 0.92f));
			}
		}

		// Opening and closing: it rises a little into place as it fades in.
		const FMark Whole{};
		const float Rise = Draw.Px(28.0f) * (1.0f - Smooth(Open));
		Move(Scene, Whole, 0.0f, Rise, Smooth(Open));
		if (Picture != nullptr && *Picture)
		{
			(*Picture)->Y += Rise;
		}
		if (Cells != nullptr)
		{
			for (std::optional<FDisplayHdRect>& Place : *Cells)
			{
				if (Place)
				{
					Place->Y += Rise;
				}
			}
		}
		Quads = std::move(Scene.Back);
		Quads.insert(Quads.end(), Scene.Front.begin(), Scene.Front.end());
	}

	void FMenuHdOptionsScene::Lay(float Width, float Height, FDisplayHdLaid& Laid) const
	{
		Laid = {};
		if (Font)
		{
			std::optional<FDisplayHdRect> Picture;
			std::array<std::optional<FDisplayHdRect>, MenuGameOptionsRows> Cells;
			BuildMenuHdOptions(View, Motion, *Font, Width, Height, Laid.Quads, &Picture, &Cells);
			Laid.UnderPictures = Laid.Quads.size();
			Laid.Places.push_back(Picture);
			Laid.Places.insert(Laid.Places.end(), Cells.begin(), Cells.end());
		}
	}
}
