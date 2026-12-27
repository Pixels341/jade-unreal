// Which places of the old skin end below a hairstyle: a small map of the space around the head (Tools/from-game/hair.mjs), its layers side by side in one picture.
// x: the place is gone. y: how far it lies under the new skin.
float3 g = (float3(P.x, P.z, P.y) / 100.0 - From) / Step - 0.5;
if (any(g < 0.0) || any(g > Dim.xyz - 1.0)) return float2(0.0, 0.0);
float2 size = float2(Dim.w * Dim.x, Rows * Dim.z), at = g.xz + 0.5;
float low = floor(g.y), high = min(low + 1.0, Dim.y - 1.0);
float2 a = Texture2DSampleLevel(Map, MapSampler, (float2(fmod(low, Dim.w) * Dim.x, floor(low / Dim.w) * Dim.z) + at) / size, 0).rg;
float2 b = Texture2DSampleLevel(Map, MapSampler, (float2(fmod(high, Dim.w) * Dim.x, floor(high / Dim.w) * Dim.z) + at) / size, 0).rg;
return lerp(a, b, g.y - low);
