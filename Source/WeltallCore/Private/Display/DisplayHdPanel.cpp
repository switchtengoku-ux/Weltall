#include "Display/DisplayHdPanel.h"

#include "Presentation/DrawList.h"

#include <algorithm>
#include <limits>

namespace Weltall
{
	std::optional<FDisplayHdRect> HdPictureScreenRect(const FDisplayHdRect& Place, const FDisplayHdRect& Bounds, float ScreenWidth, float ScreenHeight)
	{
		if (Place.Width <= 0.0f || Place.Height <= 0.0f || Bounds.Width <= 0.0f || Bounds.Height <= 0.0f)
		{
			return std::nullopt;
		}
		const float Scale = std::min(Place.Width / Bounds.Width, Place.Height / Bounds.Height);
		const float Left = Place.X + (Place.Width - Bounds.Width * Scale) * 0.5f;
		const float Top = Place.Y + Place.Height - Bounds.Height * Scale;
		return FDisplayHdRect{Left - Bounds.X * Scale, Top - Bounds.Y * Scale, ScreenWidth * Scale, ScreenHeight * Scale};
	}

	std::optional<FDisplayHdRect> HdPictureBounds(const FDrawList& Primitives)
	{
		float Left = std::numeric_limits<float>::max();
		float Top = std::numeric_limits<float>::max();
		float Right = std::numeric_limits<float>::lowest();
		float Bottom = std::numeric_limits<float>::lowest();
		for (const FDrawPrimitive& Primitive : Primitives.Primitives)
		{
			for (int32 Corner = 0; Corner < Primitive.CornerCount; ++Corner)
			{
				const FDrawVertex& Vertex = Primitive.Corners[static_cast<std::size_t>(Corner)];
				Left = std::min(Left, Vertex.X);
				Top = std::min(Top, Vertex.Y);
				Right = std::max(Right, Vertex.X);
				Bottom = std::max(Bottom, Vertex.Y);
			}
		}
		if (Right <= Left || Bottom <= Top)
		{
			return std::nullopt;
		}
		return FDisplayHdRect{Left, Top, Right - Left, Bottom - Top};
	}
}
