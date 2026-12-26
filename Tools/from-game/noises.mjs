// node noises.mjs : the sounds of the game Last Stop, worked out from the same waves as in the browser game (squad/noise.js): throats of the dead, flares, the wheel, water.
import { mkdirSync, writeFileSync } from 'node:fs'; import { join, resolve } from 'node:path';
const out = resolve(import.meta.dirname, '../../Import/sounds'), R = 48000, TAU = Math.PI * 2; mkdirSync(out, { recursive: true }); let seed = 11; const rnd = () => ((seed = Math.imul(seed ^ (seed >>> 15), 0x2c1b3c6d) + 0x9e3779b9 | 0) >>> 0) / 2 ** 32;
const wave = (kind, p) => (kind === 'sine' ? Math.sin(TAU * p) : kind === 'triangle' ? 1 - 4 * Math.abs((p % 1 + 1) % 1 - .5) : 2 * ((p % 1 + 1) % 1) - 1);
/** The filters of a browser: they let what they are set to through as loud as it was. */
const filter = (kind, f, q) => { const w = TAU * f / R, s = Math.sin(w), c = Math.cos(w), al = kind === 'bandpass' ? s / (2 * q) : s / (2 * 10 ** (q / 20)), a0 = 1 + al, b = kind === 'lowpass' ? [(1 - c) / 2, 1 - c, (1 - c) / 2] : kind === 'highpass' ? [(1 + c) / 2, -1 - c, (1 + c) / 2] : [al, 0, -al], a1 = -2 * c, a2 = 1 - al; let x1 = 0, x2 = 0, y1 = 0, y2 = 0; return (x) => { const y = (b[0] * x + b[1] * x1 + b[2] * x2 - a1 * y1 - a2 * y2) / a0; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }; };
const swell = (t, rise, len, level) => (t < rise ? level * t / rise : level * (.0004 / level) ** Math.min(1, (t - rise) / Math.max(.001, len - rise)));
class Take {
  constructor(secs) { this.a = new Float32Array(Math.ceil(secs * R)); }
  T(kind, f0, f1, len, level, at = 0, rise = .004) { let p = 0; const from = Math.floor(at * R); for (let i = 0; i < len * R && from + i < this.a.length; i++) { const t = i / R; p += f0 * (Math.max(1, f1) / f0) ** (t / len) / R; this.a[from + i] += wave(kind, p) * swell(t, rise, len, level); } return this; }
  P(kind, f, q, len, level, at = 0, rise = .003) { const go = filter(kind, f, q), from = Math.floor(at * R); for (let i = 0; i < len * R && from + i < this.a.length; i++) this.a[from + i] += go(rnd() * 2 - 1) * swell(i / R, rise, len, level); return this; }
  throat(kind, deep, long) {
    const V = { moan: [[430, 6, 1], [820, 8, .55], [2300, 7, .16]], growl: [[310, 4, 1], [640, 6, .7], [1700, 6, .25]], howl: [[620, 7, 1], [1150, 9, .8], [2700, 8, .3]] }[kind], curve = kind === 'howl' ? [.7, 1.25, 1.5, 1.1, .6] : kind === 'growl' ? [1, 1.25, .9, .8] : [.8, 1.12, 1, .74], f0 = (kind === 'howl' ? 165 : kind === 'growl' ? 62 : 88) * deep * (.92 + rnd() * .16), shake = kind === 'growl' ? 27 + rnd() * 9 : 9 + rnd() * 6, much = f0 * (kind === 'growl' ? .22 : .07), breath = kind === 'growl' ? .55 : .35, mouths = V.map(([f, q, l]) => [filter('bandpass', f * (.9 + rnd() * .2) * (.75 + .25 * deep), q), l * 2.2]); let p = 0;
    for (let i = 0; i < long * R; i++) { const t = i / R, at = t / long * (curve.length - 1), k = Math.min(curve.length - 2, Math.floor(at)), f = f0 * (curve[k] + (curve[k + 1] - curve[k]) * (at - k)) + much * Math.sin(TAU * shake * t); p += f / R; const x = wave('sawtooth', p) + (rnd() * 2 - 1) * breath, env = Math.min(1, t / (long * .22), (long - t) / (long * .4)); let y = 0; for (const [go, l] of mouths) y += go(x) * l; this.a[i] += y * env; } return this;
  }
  save(name, top = .85) { let m = 0; for (const x of this.a) m = Math.max(m, Math.abs(x)); const b = Buffer.alloc(44 + this.a.length * 2); b.write('RIFF', 0); b.writeUInt32LE(36 + this.a.length * 2, 4); b.write('WAVEfmt ', 8); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20); b.writeUInt16LE(1, 22); b.writeUInt32LE(R, 24); b.writeUInt32LE(R * 2, 28); b.writeUInt16LE(2, 32); b.writeUInt16LE(16, 34); b.write('data', 36); b.writeUInt32LE(this.a.length * 2, 40); for (let i = 0; i < this.a.length; i++) b.writeInt16LE(Math.round(this.a[i] / m * top * 32767), 44 + i * 2); writeFileSync(join(out, name + '.wav'), b); console.log(name, (this.a.length / R).toFixed(2) + ' s'); }
}
for (let i = 0; i < 4; i++) { const long = .9 + i * .22; new Take(long).throat('moan', .82 + i * .13, long).save('Moan' + i); }
for (let i = 0; i < 3; i++) { const long = .48 + i * .12; new Take(long).throat('growl', .82 + i * .18, long).save('Growl' + i); }
for (let i = 0; i < 2; i++) new Take(1.35).throat('howl', .94 + i * .18, 1.35).save('Howl' + i);
new Take(.2).P('lowpass', 420, .8, .13, 1).T('sine', 130, 55, .12, .8).P('bandpass', 1500, 1.2, .04, .4).save('Blow');
new Take(.25).T('sine', 92, 44, .16, .7).P('lowpass', 260, .7, .20, .8, .02).save('Thud');
new Take(10).P('highpass', 2600, .7, .5, .5).P('bandpass', 5200, .9, 9.5, .25, .05, .3).save('Flare', .6);
{ const t = new Take(.4); [660, 880, 1320].forEach((f, i) => { t.T('triangle', f, f, .22, .16, i * .06); t.T('sine', f * 2, f * 2, .12, .05, i * .06); }); t.save('Bank', .6); }
{ const t = new Take(.45); [330, 247].forEach((f, i) => t.T('triangle', f, f * .94, .26, .16, i * .13)); t.save('Lost', .6); }
new Take(.12).T('triangle', 740, 1110, .10, .12).save('Rung', .5);
new Take(.65).T('sawtooth', 220, 880, .45, .05, 0, .2).T('sine', 880, 1760, .5, .10, .1, .1).save('Charged', .5);
new Take(.75).T('sawtooth', 70, 420, .55, .13, 0, .3).P('bandpass', 1200, .6, .7, .35, 0, .3).save('Surge', .7);
new Take(.04).P('bandpass', 3100, 5, .018, .55).T('triangle', 1500, 1100, .02, .10).save('Tick', .5);
new Take(.18).P('bandpass', 900, .8, .10, .35).T('triangle', 520, 780, .12, .10, .03).save('Card', .5);
{ const t = new Take(1.75); for (const f of [185, 233, 277, 370]) { t.T('sawtooth', f, f * .99, 1.7, .045, 0, .09); t.T('sawtooth', f, f * .99, .5, .030, 0, .05); } t.save('Horn', .55); }
{ const t = new Take(1.4); [392, 494, 587].forEach((f, i) => t.T('sine', f, f, 1.1, .09, i * .11, .02)); t.save('Calm', .5); }
for (let i = 0; i < 3; i++) { const f = 900 + i * 300; new Take(.2).T('sine', f, f * 1.8, .05, .22).T('sine', f * .8, f * 1.3, .09, .10, .09).save('Drip' + i, .5); }
{ const t = new Take(.45); for (let i = 0; i < 6; i++) t.P('highpass', 3800, .8, .02 + rnd() * .03, .5, rnd() * .35); t.save('Spark', .7); }
new Take(.4).T('sine', 62, 40, .13, .75).T('sine', 56, 38, .16, .60, .19).save('Heart');
new Take(.2).P('bandpass', 1900, 1.4, .05, .6).P('bandpass', 700, 1.2, .10, .5, .08).T('triangle', 310, 220, .06, .25, .09).save('Box', .7);
{ // the air of the station, eight seconds that end as they begin
  const secs = 8, n = secs * R, over = R, raw = new Float32Array(n + over), go = filter('lowpass', 210, .7); for (let i = 0; i < raw.length; i++) raw[i] = go(rnd() * 2 - 1) * (.75 + .25 * Math.sin(TAU * i / n)) + wave('triangle', 60 * i / R) * .10; const t = new Take(secs); for (let i = 0; i < n; i++) t.a[i] = i < over ? raw[i] * (i / over) + raw[n + i] * (1 - i / over) : raw[i]; t.save('Engine_station', .5);
}
// the race: the red lights, the start, and the stands full of people, eight seconds that end as they begin
new Take(.25).T('sine', 440, 438, .20, .5).T('triangle', 880, 876, .16, .12).save('Beep', .6);
new Take(.65).T('sine', 880, 876, .55, .55).T('triangle', 1760, 1752, .40, .14).save('Go', .6);
{ const secs = 8, n = secs * R, over = R, raw = new Float32Array(n + over), low = filter('bandpass', 620, .55), mid = filter('bandpass', 980, .7), high = filter('highpass', 2600, .7); for (let i = 0; i < raw.length; i++) { const t = i / R, a = .5 + .5 * Math.sin(TAU * 2 * t / secs), b = .5 + .5 * Math.sin(TAU * 5 * t / secs + 1), x = rnd() * 2 - 1; raw[i] = low(x) * (.7 + .3 * a) + mid(x) * (.35 + .4 * b) + high(x) * .10 * (.4 + .6 * a); } const t = new Take(secs); for (let i = 0; i < n; i++) t.a[i] = i < over ? raw[i] * (i / over) + raw[n + i] * (1 - i / over) : raw[i]; for (let k = 0; k < 14; k++) { const f = 520 + rnd() * 500; t.T('sine', f, f * 1.7, .16, .10, rnd() * 7.2, .03); } t.save('Engine_crowd', .6); }
