struct Grain { float h(float3 p) { p = frac(p * float3(0.1031, 0.1030, 0.0973)); p += dot(p, p.yxz + 33.33); return frac((p.x + p.y) * p.z); }
  float n(float3 p) { float3 i = floor(p), f = p - i; f = f * f * (3.0 - 2.0 * f); return lerp(lerp(lerp(h(i), h(i + float3(1, 0, 0)), f.x), lerp(h(i + float3(0, 1, 0)), h(i + float3(1, 1, 0)), f.x), f.y), lerp(lerp(h(i + float3(0, 0, 1)), h(i + float3(1, 0, 1)), f.x), lerp(h(i + float3(0, 1, 1)), h(i + float3(1, 1, 1)), f.x), f.y), f.z); } }; Grain K;
// mud on a vehicle: thrown up behind the wheels, over the sills, the tail and the nose, with drops farther up. L: the place in this part, cm. At: where the part sits (w above 0.5: it is a wheel).
// Mire: body, wheels, wet, what it is ridden on. Axle: half the wheelbase, wheel radius, half the length (metres). In: C, R. Out: color, roughness
// Z0 to Z5: how much is washed off at twenty-four places (steps of 1/255) and how wet it is there (what is left over): JadeWash.cpp. Axle.w: the wettest of them
if (Mire.x + Mire.y + Axle.w < 0.004) return float4(C, R);
bool wheel = At.w > 0.5; float3 own = float3(L.x, L.z, L.y) / 100.0, p = wheel ? own : own + At.xyz; float3 g = p + 9.0;
float3 spot = wheel ? At.xyz + own * float3(1.0, 0.0, 0.0) : p; float2 bare; {
  float3 wx = saturate(1.0 - abs(saturate(spot.x / 1.6 + 0.5) * 2.0 - float3(0, 1, 2))); float hy = saturate((spot.y - 0.25) / 0.70); float4 wz = saturate(1.0 - abs(saturate(spot.z / (2.0 * Axle.z) + 0.5) * 3.0 - float4(0, 1, 2, 3)));
  float2 lo = wx.x * float2(dot(floor(Z0), wz), dot(frac(Z0), wz)) + wx.y * float2(dot(floor(Z1), wz), dot(frac(Z1), wz)) + wx.z * float2(dot(floor(Z2), wz), dot(frac(Z2), wz));
  float2 hi = wx.x * float2(dot(floor(Z3), wz), dot(frac(Z3), wz)) + wx.y * float2(dot(floor(Z4), wz), dot(frac(Z4), wz)) + wx.z * float2(dot(floor(Z5), wz), dot(frac(Z5), wz));
  bare = lerp(lo, hi, hy) * float2(1.0 / 255.0, 1.0); }
float beads = K.n(g * float3(74.0, 58.0, 74.0)), soak = saturate(bare.y * 1.1); C = C * (1.0 - 0.16 * soak); R = lerp(R, min(R, 0.10 + 0.5 * R * smoothstep(0.60, 0.50, beads)), soak);
if (Mire.x + Mire.y < 0.004) return float4(C, R);
float n1 = K.n(g * float3(7.0, 9.0, 4.5) + 3.0), n2 = K.n(g * 26.0), n3 = K.n(g * 88.0), n = n1 * 0.46 + n2 * 0.34 + n3 * 0.20, a, near; float left = 1.0 - smoothstep(0.18, 0.82, bare.x + (n1 * 0.6 + n2 * 0.4 - 0.5) * 0.55 * saturate(bare.x * 6.0)); float3 stuck = float3(Mire.xy * left, max(Mire.z, soak));
if (wheel) { a = stuck.y * (0.42 + 0.55 * smoothstep(0.72, 0.98, length(p.yz) / Axle.y)); near = stuck.y; }
else
{
  float low = 1.0 - smoothstep(0.10, 0.80, p.y), fan = 0.0; for (int i = 0; i < 2; i++) { float d = (i == 0 ? Axle.x : -Axle.x) - p.z, h = p.y - Axle.y; fan = max(fan, smoothstep(-0.62, -0.15, d) * (1.0 - smoothstep(0.15, 1.55, d)) * (1.0 - smoothstep(-0.05, 0.62, h + 0.22 * max(d, 0.0)))); } fan *= smoothstep(0.35, 0.60, abs(p.x));
  float tail = smoothstep(Axle.z - 0.50, Axle.z - 0.06, -p.z) * (1.0 - smoothstep(0.30, 1.10, p.y)), nose = smoothstep(Axle.z - 0.50, Axle.z - 0.05, p.z) * (1.0 - smoothstep(0.18, 0.72, p.y));
  near = saturate(0.12 + 0.55 * low + fan + tail + 0.6 * nose); a = stuck.x * (0.50 * low * low + 0.92 * fan + 0.80 * tail + 0.52 * nose);
  if (Mire.w > 0.5) { float l = 1.0 - smoothstep(0.30, 1.12, p.y), under = smoothstep(Axle.x - 0.55, Axle.x + 0.30, abs(p.z)) * (1.0 - smoothstep(0.55, 1.02, p.y)); near = saturate(0.22 + 0.78 * l + 0.4 * under); a = stuck.x * (0.72 * l + 0.34 * under); }
}
float over = a * 1.42 - n - 0.04, s = K.n(g * float3(1, 1, 0.6) * 46.0), t = K.n(g * float3(1, 1, 0.6) * 118.0 + 5.0), k = saturate(stuck.x * near), drop1 = smoothstep(0.0, 0.045, s - lerp(0.97, 0.70, k)) * step(0.01, k), fleck = smoothstep(0.0, 0.05, t - lerp(0.99, 0.77, k)) * step(0.01, k);
float cover = max(smoothstep(0.0, 0.12, over), max(drop1, fleck) * 0.96), film = smoothstep(-0.42, 0.12, over) * 0.45, wet = smoothstep(0.05, 0.8, stuck.z + (n1 - 0.5) * 0.4);
float3 mud = lerp(lerp(float3(0.215, 0.155, 0.104), float3(0.165, 0.115, 0.074), n2), lerp(float3(0.054, 0.034, 0.0205), float3(0.038, 0.0235, 0.014), n1), wet) * (0.70 + 0.34 * n3 + 0.28 * n2);
return float4(lerp(lerp(C, mud * 1.35, film), mud, cover), lerp(R, lerp(0.94, 0.36 + 0.30 * n2, wet), max(cover, film)));
