// how muddy (x) and how wet (y) this corner of a body is; sixteen parts, two measures in each number. P: metres, x to the left, y up, z to the front
float v[16] = { A.x, A.y, A.z, A.w, B.x, B.y, B.z, B.w, C.x, C.y, C.z, C.w, D.x, D.y, D.z, D.w };
float2 z[16]; for (int i = 0; i < 16; i++) z[i] = float2(floor(v[i]) / 255.0, frac(v[i]));
float left = smoothstep(-0.02, 0.02, P.x), front = smoothstep(-0.07, 0.05, P.z), y = P.y;
float2 foot = lerp(z[1], z[0], left), shin = lerp(z[3], z[2], left), thigh = lerp(z[5], z[4], left), hips = lerp(z[7], z[6], front), chest = lerp(z[9], z[8], front), head = lerp(z[15], z[14], front);
float2 r = lerp(foot, shin, smoothstep(0.08, 0.20, y)); r = lerp(r, thigh, smoothstep(0.44, 0.62, y)); r = lerp(r, hips, smoothstep(0.78, 0.96, y)); r = lerp(r, chest, smoothstep(1.06, 1.26, y)); r = lerp(r, head, smoothstep(1.42, 1.56, y));
float2 arm = lerp(lerp(z[11], z[10], left), lerp(z[13], z[12], left), smoothstep(1.14, 1.32, y));
return lerp(r, arm, smoothstep(0.17, 0.235, abs(P.x)) * smoothstep(0.76, 0.80, y) * (1.0 - smoothstep(1.50, 1.56, y)));
