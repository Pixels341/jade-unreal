// node lanes.mjs : the sounds of the bowling lanes, worked out from the same knocks as in the browser game (arcade/clatter.js), with the echo of the hall already in them.
import { mkdirSync, writeFileSync } from 'node:fs'; import { join, resolve } from 'node:path'; import { pathToFileURL } from 'node:url';
const here = import.meta.dirname, out = resolve(here, '../../Import/sounds'), game = resolve(here, '../../../JadeWalk/src/venue/arcade'), R = 48000; mkdirSync(out, { recursive: true });
const { kit } = await import(pathToFileURL(join(game, 'clatter.js')).href), Bowl = await import(pathToFileURL(join(game, 'bowl.js')).href);
const all = (g) => { for (;;) { const { done, value } = g.next(); if (done) return value; } };
const throws = [{ x: -.25, angle: -.0135, speed: 7.8, spin: .7 }, { x: 0, angle: 0, speed: 7.4 }].map((o) => { const hits = [], l = new Bowl.Lane(1023, (w, v) => { if (l.hit) hits.push([w, v, l.time - l.hit]); }); l.roll(o); while (l.step()); return hits; }), K = all(kit(R, throws));
/** A quick Fourier transform, in place. */
function fft(re, im, back) {
  const n = re.length; for (let i = 1, j = 0; i < n; i++) { let b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; } }
  for (let len = 2; len <= n; len <<= 1) { const a = (back ? 2 : -2) * Math.PI / len, wr = Math.cos(a), wi = Math.sin(a), h = len >> 1; for (let i = 0; i < n; i += len) { let cr = 1, ci = 0; for (let k = i; k < i + h; k++) { const x = re[k + h] * cr - im[k + h] * ci, y = re[k + h] * ci + im[k + h] * cr; re[k + h] = re[k] - x; im[k + h] = im[k] - y; re[k] += x; im[k] += y; const t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
  if (back) for (let i = 0; i < n; i++) { re[i] /= n; im[i] /= n; }
}
// the hall for one ear, without the deep rumble, as loud as the browser makes it (it brings every echo to the same strength)
const ear = Float64Array.from(K.ears[0], (v, i) => (v + K.ears[1][i]) / 2); { let l = 0, p = 0; const c = Math.exp(-2 * Math.PI * 150 / R); for (let i = 0; i < ear.length; i++) { l = c * (l + ear[i] - p); p = ear[i]; ear[i] = l; } let s = 0; for (const v of ear) s += v * v; const k = .00125 * Math.sqrt(R / 44100) * Math.sqrt(ear.length) / Math.sqrt(s) * 1; for (let i = 0; i < ear.length; i++) ear[i] *= k * Math.sqrt(1); }
function wet(x, echo) {
  const n = x.length + ear.length; let N = 1; while (N < n) N <<= 1; const a = new Float64Array(N), b = new Float64Array(N), c = new Float64Array(N), d = new Float64Array(N); a.set(x); c.set(ear); fft(a, b); fft(c, d); for (let i = 0; i < N; i++) { const t = a[i] * c[i] - b[i] * d[i]; b[i] = a[i] * d[i] + b[i] * c[i]; a[i] = t; } fft(a, b, true);
  const y = new Float32Array(n); for (let i = 0; i < n; i++) y[i] = (x[i] ?? 0) + a[i] * echo; let end = n; while (end > x.length && Math.abs(y[end - 1]) < .0008) end--; return y.subarray(0, end);
}
function save(name, x) { let m = 0; for (const v of x) m = Math.max(m, Math.abs(v)); const k = m > .97 ? .97 / m : 1, b = Buffer.alloc(44 + x.length * 2); b.write('RIFF', 0); b.writeUInt32LE(36 + x.length * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(R, 24); b.writeUInt32LE(R * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(x.length * 2, 40); for (let i = 0; i < x.length; i++) b.writeInt16LE(Math.round(Math.max(-1, Math.min(1, x[i] * k)) * 32767), 44 + i * 2); writeFileSync(join(out, name + '.wav'), b); return m; }
const mono = (x) => (Array.isArray(x) ? Float32Array.from(x[0], (v, i) => (v + x[1][i]) / 2) : x), ECHO = { back: .5, drop: .5, cheers: 1.2, clap: 1.2, whoosh: .4 }; let bytes = 0; const said = [];
for (const [name, L] of Object.entries(K.once)) { let top = 0; L.forEach((x, i) => { const y = wet(mono(x), .34 * (ECHO[name] ?? 1)); top = Math.max(top, save(`Bowl_${name}_${i}`, y)); bytes += y.length * 2; }); said.push(`${name} ${L.length} (${top.toFixed(2)})`); }
for (const [name, x] of Object.entries(K.long)) { save('Engine_bowl_' + name, x); bytes += x.length * 2; said.push('loop ' + name); }
console.log(said.join(', '), (bytes / 1e6).toFixed(1) + ' MB');
