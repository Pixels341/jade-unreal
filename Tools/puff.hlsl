float2 p = (UV - 0.5) * 2.0;
float r = length(p);
if (r >= 1.0) return 0.0;
float round1 = 1.0 - r;
if (Glow > 0.001) return saturate(Strength * smoothstep(0.0, 0.7, round1));
float2 q = p * 1.7 + Seed * 7.13;
float cloud = 0.0, much = 0.5;
for (int i = 0; i < 3; i++)
{
	float2 c = floor(q), f = frac(q);
	f = f * f * (3.0 - 2.0 * f);
	float4 h = frac(sin(float4(dot(c, float2(127.1, 311.7)), dot(c + float2(1, 0), float2(127.1, 311.7)), dot(c + float2(0, 1), float2(127.1, 311.7)), dot(c + 1.0, float2(127.1, 311.7)))) * 43758.5453);
	cloud += much * lerp(lerp(h.x, h.y, f.x), lerp(h.z, h.w, f.x), f.y);
	q = q * 2.03 + 17.1; much *= 0.5;
}
return saturate(Strength * smoothstep(0.05, 0.75, round1 + (cloud - 0.45) * 0.9) * smoothstep(0.0, 0.25, round1));
