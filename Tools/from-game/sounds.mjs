// node sounds.mjs : steps, the rattle of the gear, the shot and the engine, worked out from simple waves and noise as in the browser game.
import { mkdirSync, writeFileSync } from 'node:fs'; import { join, resolve } from 'node:path'; import { pathToFileURL } from 'node:url';
const out = resolve(import.meta.dirname, '../../Import/sounds'), R = 48000; mkdirSync(out, { recursive: true }); let seed = 7; const rnd = () => ((seed = Math.imul(seed ^ (seed >>> 15), 0x2c1b3c6d) + 0x9e3779b9 | 0) >>> 0) / 2 ** 32;
class Take {
  constructor(secs) { this.a = new Float32Array(Math.ceil(secs * R)); }
  /** A tone that glides from f0 to f1 and dies away. */
  tone(kind, f0, f1, len, level, at = 0) { let p = 0; const n = len * R; for (let i = 0; i < n * 2.2 && at * R + i < this.a.length; i++) { const k = Math.min(1, i / n), f = f0 * (f1 / f0) ** k; p += f / R; const w = kind === 'sine' ? Math.sin(2 * Math.PI * p) : kind === 'triangle' ? 4 * Math.abs(p % 1 - .5) - 1 : 2 * (p % 1) - 1; this.a[Math.floor(at * R) + i] += w * level * Math.min(1, i / 60) * Math.exp(-3.2 * i / n); } return this; }
  /** Noise through a filter. */
  puff(kind, f, q, len, level, at = 0) { const w = 2 * Math.PI * f / R, al = Math.sin(w) / (2 * q), c = Math.cos(w), a0 = 1 + al, b = kind === 'lowpass' ? [(1 - c) / 2, 1 - c, (1 - c) / 2] : kind === 'highpass' ? [(1 + c) / 2, -1 - c, (1 + c) / 2] : [al, 0, -al], a1 = -2 * c, a2 = 1 - al; let x1 = 0, x2 = 0, y1 = 0, y2 = 0; const n = len * R; for (let i = 0; i < n * 2.2 && at * R + i < this.a.length; i++) { const x = rnd() * 2 - 1, y = (b[0] * x + b[1] * x1 + b[2] * x2 - a1 * y1 - a2 * y2) / a0; x2 = x1; x1 = x; y2 = y1; y1 = y; this.a[Math.floor(at * R) + i] += y * level * Math.min(1, i / 40) * Math.exp(-3.2 * i / n); } return this; }
  save(name, top = .9) { let m = 0; for (const x of this.a) m = Math.max(m, Math.abs(x)); const b = Buffer.alloc(44 + this.a.length * 2); b.write('RIFF', 0); b.writeUInt32LE(36 + this.a.length * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(R, 24); b.writeUInt32LE(R * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(this.a.length * 2, 40); for (let i = 0; i < this.a.length; i++) b.writeInt16LE(Math.round(Math.tanh(this.a[i] / m * 1.15) / Math.tanh(1.15) * top * 32767), 44 + i * 2); writeFileSync(join(out, name + '.wav'), b); console.log(name, (this.a.length / R).toFixed(2) + ' s'); }
}
for (let i = 0; i < 4; i++) { const k = .92 + rnd() * .16; new Take(.22).tone('sine', 138 * k, 62, .050, .62).puff('lowpass', 640 * k, .8, .050, .80).puff('bandpass', 2150 * k, 1.1, .016, .42, .003).puff('highpass', 3400, .7, .050, .085, .036).save('Step' + i, .7); }
new Take(.2).puff('bandpass', 2600, 2.4, .022, .26).tone('triangle', 1850, 1500, .020, .05, .006).puff('bandpass', 900, 1.1, .055, .20, .012).save('Gear', .5);
new Take(1.1).puff('highpass', 1800, .7, .010, 1.0).puff('bandpass', 950, .6, .055, 1.5).puff('lowpass', 420, .8, .13, 1.7, .002).tone('sine', 165, 44, .10, 1.4).puff('lowpass', 900, .5, .42, .30, .03).puff('bandpass', 420, .5, .55, .22, .09).save('Shot');
{ // the engines: the browser game's own loops at 3,000 revolutions, one for each kind
  const { engineLoop } = await import(pathToFileURL(resolve(import.meta.dirname, '../../../JadeWalk/src/drive/sound.js')).href);
  for (const kind of ['v8', 'v6', 'i4', 'flat4', 'twincam', 'turbo4', 'rasp', 'v8old', 'v8big', 'v8soft']) { const t = new Take(.1); t.a = engineLoop(R, 3000, 2, rnd, kind); t.save('Engine_' + kind, .8); }
}
