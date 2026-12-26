struct Grain { float h(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return frac((p.x + p.y) * p.z); }
  float n(float3 p) { float3 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); return lerp(lerp(lerp(h(i), h(i + float3(1, 0, 0)), f.x), lerp(h(i + float3(0, 1, 0)), h(i + float3(1, 1, 0)), f.x), f.y), lerp(lerp(h(i + float3(0, 0, 1)), h(i + float3(1, 0, 1)), f.x), lerp(h(i + float3(0, 1, 1)), h(i + float3(1, 1, 1)), f.x), f.y), f.z); } }; Grain K;
// what this place on a body or its clothes looks like with mud and water on it. In: C the clean color, R how rough, G mud and water here, P the place at rest in metres. Out: color, roughness
if (G.x + G.y < 0.004) return float4(C, R);
float3 q = P + 8.0; float g0 = K.n(q * 9.0), g1 = K.n(q * 24.0), g2 = K.n(q * 71.0), g3 = K.n(q * 260.0), gm = g0 * 0.26 + g1 * 0.32 + g2 * 0.26 + g3 * 0.16;
float over = G.x * 1.32 - gm - 0.08, cover = smoothstep(0.0, 0.16, over) * (0.80 + 0.20 * smoothstep(0.1, 0.4, over + (g3 - 0.5) * 0.3)), thin = smoothstep(0.0, 0.6, G.x * 1.5 - gm * 0.7) * (0.42 + 0.4 * g2), wet = smoothstep(0.08, 0.75, G.y + (g1 - 0.5) * 0.45);
float3 mud = lerp(lerp(float3(0.215, 0.155, 0.104), float3(0.165, 0.115, 0.074), g2), lerp(float3(0.054, 0.034, 0.0205), float3(0.038, 0.0235, 0.014), g1), wet) * (0.66 + 0.34 * g3 + 0.36 * g0);
float3 c = lerp(C, lerp(C * lerp(float3(0.74, 0.64, 0.52), float3(0.50, 0.42, 0.32), wet), mud * 1.7 + 0.02 * C, 0.42), thin * (1.0 - cover));
float3 s = sqrt(max(C, 0.0)); float bare = smoothstep(0.06, 0.16, s.r - s.b) * smoothstep(0.30, 0.48, s.r), soak = smoothstep(0.05, 0.8, G.y + (g1 - 0.5) * 0.3) * (1.0 - cover);
c *= lerp(1.0, lerp(0.46, 0.86, bare), soak); float r = lerp(R, lerp(0.34 + 0.16 * g2, 0.20 + 0.22 * g2, bare), soak);
return float4(lerp(c, mud, cover), lerp(r, lerp(0.94, 0.34 + 0.34 * g2 + 0.12 * g3, wet), max(cover, thin * 0.6 * wet)));
