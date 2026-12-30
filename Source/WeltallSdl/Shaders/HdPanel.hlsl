// One quad of an HD panel (HdPanelRules.ush), drawn by a pass over its own rectangle.

#include "SdlBindings.hlsli"

SDL_PIXEL_TEXTURE(float4, Atlas, 0);

#include "HdPanelRules.ush"

cbuffer FHdParameters : register(b0, space3)
{
	FHdQuad Quad;
	// Where the picture area's pixel (0, 0) lies in the target.
	float2 Origin;
};

float4 MainPS(float4 Position : SV_Position) : SV_Target0
{
	return ShadeHdQuad(Quad, Position.xy - Origin - Quad.Rect.xy);
}
