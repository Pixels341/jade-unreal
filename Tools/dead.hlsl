// Clothes and skin of a zombie. A: where on the body (x, height with the waist at 1), B: (depth, how much of it is cloth)
struct FNoise
{
	float Hash(float3 p) { return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
	float At(float3 p)
	{
		float3 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(lerp(Hash(i), Hash(i + float3(1, 0, 0)), f.x), lerp(Hash(i + float3(0, 1, 0)), Hash(i + float3(1, 1, 0)), f.x), f.y),
			lerp(lerp(Hash(i + float3(0, 0, 1)), Hash(i + float3(1, 0, 1)), f.x), lerp(Hash(i + float3(0, 1, 1)), Hash(i + float3(1, 1, 1)), f.x), f.y), f.z);
	}
} N;
float3 c = Map.rgb, at = float3(A.x, A.y, B.x), shirt = float3(ShirtR, ShirtG, ShirtB), legs = float3(LegsR, LegsG, LegsB);
float k = dot(c, float3(0.3, 0.6, 0.1)), red = smoothstep(0.03, 0.10, c.r - max(c.g, c.b));
float n = N.At(at * 9.0 + Seed * 37.0), fine = N.At(at * 34.0 + Seed * 11.0), low = 1.0 - at.y;
float3 dye = lerp(legs, shirt, smoothstep(0.985, 1.0, at.y + (fine - 0.5) * 0.01)) * (0.5 + 0.9 * smoothstep(0.0, 0.16, k)) * (0.72 + 0.42 * fine);
dye = lerp(dye, float3(0.055, 0.042, 0.028), saturate(smoothstep(0.45, 0.9, n * 0.7 + low * 0.55 + fine * 0.2) * 0.85));
float spill = smoothstep(0.68, 0.80, N.At(at * 5.5 + Seed * 53.0) + 0.16 * smoothstep(0.15, 0.5, 1.0 - abs(at.y - 1.3) * 2.2));
dye = lerp(dye, float3(0.026, 0.003, 0.003) * (0.7 + 0.6 * fine), spill * 0.85);
c = lerp(c, dye, Dyed * B.y * (1.0 - red) * smoothstep(0.10, 0.125, at.y));
float g = dot(c, float3(0.3, 0.6, 0.1));
c = lerp(float3(g, g, g), c, Color) * Light;
return lerp(c, float3(0.30, 0.02, 0.02), Struck * 0.55);
