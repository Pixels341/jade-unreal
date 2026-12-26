// The clothes a person came in, in other colors. Skin, hair and metal stay as they are; what is cloth is told apart by its color and by where it sits on the body.
// C: the color as it was, P: the place on the resting body (metres, x across, y up, z ahead), Dye: 0 none, 1 desert, 2 arctic, 3 cherry
if (Dye < 0.5 || Whole > 0.5) return C;
struct FSpots
{
	float H(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return frac((p.x + p.y) * p.z); }
	float N(float3 p)
	{
		float3 i = floor(p), f = frac(p); f = f * f * (3.0 - 2.0 * f);
		return lerp(lerp(lerp(H(i), H(i + float3(1, 0, 0)), f.x), lerp(H(i + float3(0, 1, 0)), H(i + float3(1, 1, 0)), f.x), f.y), lerp(lerp(H(i + float3(0, 0, 1)), H(i + float3(1, 0, 1)), f.x), lerp(H(i + float3(0, 1, 1)), H(i + float3(1, 1, 1)), f.x), f.y), f.z);
	}
} S;
float3 q = sqrt(max(C, 0.0)), To;
float l = dot(C, float3(0.3, 0.55, 0.15)), skin = smoothstep(0.05, 0.12, q.r - q.b) * smoothstep(0.28, 0.42, q.r), cloth;
if (Dye < 2.5)
{
	float3 A, B, E, Gear, Boots;
	if (Dye < 1.5) { A = float3(0.55201, 0.40198, 0.20156); B = float3(0.30947, 0.19462, 0.08022); E = float3(0.13014, 0.08022, 0.02843); Gear = float3(0.20508, 0.11954, 0.04374); Boots = float3(0.29177, 0.17144, 0.06848); }
	else { A = float3(0.67244, 0.70110, 0.73046); B = float3(0.36131, 0.40724, 0.45079); E = float3(0.09306, 0.11697, 0.14126); Gear = float3(0.19120, 0.22323, 0.25415); Boots = float3(0.40198, 0.43415, 0.46208); }
	float n1 = S.N(P * float3(13.0, 19.0, 13.0)) * 0.6 + S.N(P * 31.0 + 5.0) * 0.28 + S.N(P * 70.0) * 0.12, n2 = S.N(P * float3(16.0, 22.0, 16.0) + 11.0) * 0.6 + S.N(P * 38.0 + 3.0) * 0.28 + S.N(P * 80.0) * 0.12;
	To = lerp(lerp(A, B, smoothstep(0.50, 0.515, n1)), E, smoothstep(0.575, 0.59, n2));
	float vest = step(1.215, P.y) * step(abs(P.x), 0.168) * step(P.y, 1.535), belt = step(1.095, P.y) * step(P.y, 1.185) * step(abs(P.x), 0.20);
	To = lerp(To, Gear, max(vest, belt) * 0.92); To = lerp(To, Boots, step(P.y, 0.185)); To *= clamp(pow(max(l, 1e-5) / 0.0125, 0.62), 0.42, 1.75);
	cloth = (1.0 - smoothstep(0.075, 0.17, l)) * (1.0 - smoothstep(1.622, 1.630, P.y - 0.055 * saturate((0.01 - P.z) / 0.04))) * (1.0 - skin);
}
else
{
	float jean = smoothstep(0.32, 0.52, (C.b - C.r) / max(C.b, 0.001)) * (1.0 - smoothstep(1.02, 1.05, P.y));
	To = lerp(float3(0.36625, 0.00700, 0.01370) * clamp(pow(max(l, 1e-5) / 0.040, 0.8), 0.25, 1.9), float3(0.0165, 0.017, 0.0205) * clamp(pow(max(l, 1e-5) / 0.085, 0.9), 0.3, 2.6), jean);
	cloth = max(jean, (1.0 - smoothstep(0.11, 0.20, l)) * smoothstep(0.855, 0.865, P.y + 0.06 * step(abs(P.x), 0.5)) * (1.0 - smoothstep(0.015, 0.06, q.r - q.b))) * (1.0 - skin);
}
return lerp(C, To, cloth);
