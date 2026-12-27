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
// tennis: the ball on the strings, sliced, on the ground, in the net, against the fence; a stroke through the air; the end of a match
new Take(.18).T('sine', 420, 205, .075, .95).T('triangle', 910, 520, .030, .50).P('bandpass', 1900, 1.1, .022, .95).P('lowpass', 420, .8, .060, .60).T('sine', 1480, 1390, .10, .06).save('Ten_hit', .85);
new Take(.16).T('sine', 350, 190, .055, .60).P('bandpass', 2700, .8, .075, .50).P('bandpass', 1300, 1.2, .020, .60).save('Ten_slice', .75);
new Take(.14).T('sine', 205, 118, .060, .80).P('lowpass', 900, .8, .032, .75).T('triangle', 520, 300, .018, .28).save('Ten_bounce', .8);
new Take(.26).P('bandpass', 640, .8, .13, .75).P('lowpass', 260, .8, .16, .7).P('bandpass', 2300, 1.4, .05, .22, .015).save('Ten_net', .7);
{ const t = new Take(.5); for (const [f, at, l] of [[2150, 0, .22], [3120, .012, .16], [1640, .04, .13], [2680, .085, .08]]) t.T('triangle', f, f * .93, .20, l, at); t.P('bandpass', 1700, .9, .14, .6).T('sine', 120, 70, .08, .4).save('Ten_fence', .75); }
new Take(.3).P('bandpass', 900, .7, .16, .55, 0, .04).P('bandpass', 2100, .9, .10, .25, .03, .03).save('Ten_swish', .5);
{ const t = new Take(1.7); [[523, 0], [659, .14], [784, .28], [1046, .42], [784, .60], [1046, .72]].forEach(([f, at], k) => { t.T('triangle', f, f, k > 4 ? .8 : .2, .24, at); t.T('sine', f * 2, f * 2, .2, .07, at); }); t.save('Ten_win', .6); }
{ const t = new Take(.9); [[440, 0], [392, .2], [330, .4]].forEach(([f, at]) => t.T('triangle', f, f * .985, .34, .2, at)); t.save('Ten_lose', .55); }
// down on the ground: cloth, pulling oneself along, the chest landing after a dive
new Take(.45).P('bandpass', 900, .8, .22, .40).P('lowpass', 420, .8, .20, .55, .14).save('Cloth', .5);
for (let i = 0; i < 3; i++) new Take(.35).P('bandpass', 620 + i * 110, .9, .24, .40, 0, .03).P('lowpass', 300, .8, .16, .5, .05, .02).P('highpass', 3800, .7, .16, .10, .04, .04).save('Crawl' + i, .45);
new Take(.55).P('lowpass', 300, .8, .20, 1).T('sine', 105, 46, .18, .8).P('bandpass', 760, .9, .30, .35, .05, .02).P('highpass', 3000, .7, .25, .10, .08, .03).save('Flop', .8);
new Take(.35).P('bandpass', 760, 1.2, .07, .45).P('lowpass', 340, .8, .12, .60, .18).save('Hop', .5);
// mud: a step into it, into a puddle, a whole body, spinning wheels
for (let i = 0; i < 3; i++) new Take(.38).P('lowpass', 520 + 90 * i, 1.4, .16, .9, 0, .012).P('bandpass', 980 + 160 * i, 2.6, .10, .55, .07, .02).P('bandpass', 1900, 3.2, .05, .22, .14, .008).T('sine', 150 - 12 * i, 70, .10, .35, .02).save('Squelch' + i, .6);
for (let i = 0; i < 3; i++) { const t = new Take(.55).P('lowpass', 900, .8, .20, .8, 0, .006).P('bandpass', 2300 + 300 * i, .9, .24, .5, .03, .02); for (let k = 0; k < 7; k++) t.T('sine', 700 + 900 * rnd(), 1100 + 1300 * rnd(), .035, .10, .10 + .34 * rnd()); t.save('Splosh' + i, .6); }
new Take(.85).P('lowpass', 380, 1.1, .34, 1, 0, .01).P('bandpass', 760, 1.8, .38, .6, .08, .05).P('bandpass', 1500, 2.6, .18, .25, .30, .03).T('sine', 110, 44, .22, .7).save('Wallow', .8);
{ const t = new Take(1.1).P('lowpass', 1100, .7, .5, 1, 0, .008).P('highpass', 2400, .7, .6, .45, .04, .05).T('sine', 130, 50, .2, .5); for (let k = 0; k < 16; k++) t.T('sine', 600 + 900 * rnd(), 1000 + 1500 * rnd(), .04, .09, .25 + .7 * rnd()); t.save('Splash', .8); }
for (let i = 0; i < 2; i++) { const t = new Take(.7); for (let k = 0; k < 9; k++) t.P('bandpass', 420 + 500 * rnd(), 1.6, .09, .7, k * .065 + .02 * rnd(), .01); t.P('lowpass', 300, .8, .6, .6, 0, .05).save('Churn' + i, .7); }
// the water hose: the jet, water drumming on metal, water on anything else; four seconds each that end as they begin
{ const round = (name, make, top) => { const secs = 4, n = secs * R, over = R / 2, raw = new Float32Array(n + over); make(raw); const t = new Take(secs); for (let i = 0; i < n; i++) { const k = i / over; t.a[i] = i < over ? raw[i] * Math.sqrt(k) + raw[n + i] * Math.sqrt(1 - k) : raw[i]; } t.save(name, top); };
  const hiss = (list) => (raw) => { const go = list.map(([kind, f, q, l]) => [filter(kind, f, q), l]); let slow = 0; for (let i = 0; i < raw.length; i++) { slow += ((rnd() * 2 - 1) - slow) * .0016; raw[i] = go.reduce((s, [g, l]) => s + g(rnd() * 2 - 1) * l, 0) * (1 + 6 * slow); } };
  round('Engine_hose_jet', hiss([['highpass', 3400, .3, .34], ['bandpass', 1250, .6, .8], ['lowpass', 240, .7, .5]]), .6); round('Engine_hose_metal', hiss([['bandpass', 420, 1.1, 1.1], ['bandpass', 980, 1.6, .5], ['bandpass', 2300, .7, .22]]), .7); round('Engine_hose_wash', hiss([['bandpass', 2300, .5, .7], ['bandpass', 700, .8, .4]]), .55); }
// the skateboard: the foot that pushes, the tail on the ground, landing, the feet catching the deck, the joints between the slabs; wheels on concrete and the deck on steel, four seconds each
new Take(.3).P('bandpass', 1300, .7, .17, .22).P('lowpass', 380, .8, .09, .35).save('Skpush', .45);
new Take(.2).P('bandpass', 1500, 1.3, .035, 1).T('triangle', 420, 170, .055, .55).P('lowpass', 520, .8, .07, .55).save('Skpop', .85);
new Take(.3).P('bandpass', 900, 1.1, .045, .95).P('bandpass', 2300, 1.6, .028, .5, .018).T('triangle', 240, 95, .08, .6).P('lowpass', 420, .8, .12, .6, .008).save('Skland', .85);
new Take(.12).P('bandpass', 1900, 1.6, .03, .6).T('triangle', 520, 300, .04, .25).save('Skcatch', .6);
{ const t = new Take(.2); for (const at of [0, .075]) t.P('bandpass', 760, 1.6, .028, .8, at).T('sine', 150, 90, .035, .35, at); t.save('Skjoint', .6); }
{ const round = (name, make, top) => { const secs = 4, n = secs * R, over = R / 2, raw = new Float32Array(n + over); make(raw); const t = new Take(secs); for (let i = 0; i < n; i++) { const k = i / over; t.a[i] = i < over ? raw[i] * Math.sqrt(k) + raw[n + i] * Math.sqrt(1 - k) : raw[i]; } t.save(name, top); };
  const hiss = (list) => (raw) => { const go = list.map(([kind, f, q, l]) => [filter(kind, f, q), l]); let slow = 0; for (let i = 0; i < raw.length; i++) { slow += ((rnd() * 2 - 1) - slow) * .0016; raw[i] = go.reduce((s, [g, l]) => s + g(rnd() * 2 - 1) * l, 0) * (1 + 5 * slow); } };
  round('Engine_sk_roll', hiss([['bandpass', 620, .6, 1], ['highpass', 2400, .7, .14], ['lowpass', 160, .7, .5]]), .6); round('Engine_sk_grind', hiss([['bandpass', 1400, 7, 1.4], ['bandpass', 2650, 9, .6], ['highpass', 2400, .7, .20], ['bandpass', 520, .8, .25]]), .6); }
// the barber shop: scissors, the chair, the bell over the door
{ const t = new Take(.18); for (const at of [0, .075]) t.P('highpass', 5200, .8, .035, .34, at).T('triangle', 4300, 3300, .030, .05, at + .012).P('bandpass', 3600, 6, .016, .30, at + .030); t.save('Snip', .55); }
new Take(.4).P('lowpass', 420, .7, .26, .30).P('bandpass', 1100, 1, .30, .05, .03).save('Sit', .5);
{ const t = new Take(1.5); for (const [f, a, at] of [[2093, .16, 0], [2637, .11, .05], [2349, .13, .22]]) t.T('sine', f, f * .999, 1.1, a, at).T('sine', f * 2.76, f * 2.75, .35, a * .4, at); t.save('Bell', .45); }
new Take(.16).P('bandpass', 2600, 2, .035, .5).P('bandpass', 1500, 2, .05, .4, .055).T('triangle', 340, 190, .05, .12, .05).save('Latch', .5);
// the arcade: cue, balls, rubber, the pocket, the break, setting up the rack, chalk; mallet, wall, the puck dropped in, the horn, people cheering; steps on wood; the machines at the other end of the hall
new Take(.12).P('bandpass', 1500, 1.2, .030, .9).T('triangle', 620, 300, .035, .45).T('sine', 190, 110, .05, .30).save('Cuehit', .8);
new Take(.06).T('sine', 2950, 2800, .022, .55, 0, .0015).T('triangle', 1720, 1600, .016, .42, 0, .0015).P('bandpass', 4200, 2, .010, .7, 0, .001).save('Poolclick', .75);
new Take(.16).T('sine', 150, 82, .09, .65).P('lowpass', 480, .8, .08, .75).save('Poolrail', .7);
{ const t = new Take(.7).T('sine', 170, 90, .09, .5).P('lowpass', 700, .8, .09, .8); for (let i = 0; i < 5; i++) t.T('triangle', 240 - i * 14, 150, .045, .22 - i * .03, .12 + i * .075).P('bandpass', 620, 1.6, .05, .34 - i * .05, .12 + i * .075); t.save('Poolsink', .75); }
{ const t = new Take(.5).T('sine', 150, 62, .16, .7).P('lowpass', 900, .8, .08, .8); for (let i = 0; i < 13; i++) { const r = rnd(), at = .004 + r * .16; t.T('sine', 2500 + 700 * r, 2400, .022, .42 - at, at, .0015).P('bandpass', 4000, 2, .010, .5 - at * 2, at, .001); } t.save('Poolbreak', .9); }
{ const t = new Take(.55); for (let i = 0; i < 9; i++) { const r = rnd(); t.T('sine', 2500 + 500 * r, 2350, .020, .22, i * .028 + r * .02, .0015).P('bandpass', 3600, 2, .010, .22, i * .028, .001); } t.P('lowpass', 520, .8, .10, .4, .30).T('triangle', 260, 190, .06, .2, .31).save('Rackset', .6); }
{ const t = new Take(.45); for (let i = 0; i < 4; i++) t.P('bandpass', 3000 + 900 * rnd(), 1.4, .060, .20, i * .095, .012); t.save('Chalk', .35); }
new Take(.1).T('triangle', 980, 620, .030, .60, 0, .0015).P('bandpass', 2300, 1.6, .020, .9, 0, .001).T('sine', 330, 190, .05, .30).save('Puck', .85);
new Take(.08).T('triangle', 640, 380, .035, .40, 0, .0015).P('bandpass', 1300, 1.4, .030, .8, 0, .001).save('Puckwall', .7);
new Take(.14).T('triangle', 560, 420, .030, .4).T('triangle', 540, 420, .022, .22, .075).P('bandpass', 1900, 1.6, .020, .5).save('Puckdrop', .6);
{ const t = new Take(.8).P('bandpass', 700, 1, .10, .8), sq = (f, len, l, at) => [1, 3, 5].forEach((k) => t.T('sine', f * k, f * k, len, l / k, at)); for (const [f, at] of [[523, .06], [659, .18], [784, .30], [1046, .42]]) { sq(f, .16, .10, at); t.T('triangle', f * 2, f * 2, .14, .05, at); } t.save('Goalhorn', .7); }
{ const t = new Take(2.2); for (let i = 0; i < 16; i++) t.P('bandpass', 620 + 1100 * rnd(), 1, .42, .34 * Math.sin(Math.PI * (i + 1.5) / 18), i * .075, .08); for (let i = 0; i < 24; i++) t.P('bandpass', 1250 + 900 * rnd(), 1.1, .014, .42 * (1 - i / 34), .12 + i * .055 + rnd() * .03, .001); t.T('sine', 1750, 2500, .16, .030, .30, .02).T('sine', 2500, 1900, .20, .026, .46, .02).save('Cheer', .6); }
for (let i = 0; i < 2; i++) new Take(.12).T('sine', 150 + 24 * i, 82, .055, .45).P('bandpass', 760 + 220 * i, .9, .035, .34).save('Bowlstep' + i, .5);
{ const t = new Take(.5), sq = (f, len, l, at) => [1, 3, 5].forEach((k) => t.T('sine', f * k, f * k, len, l / k, at)); sq(988, .07, .3, 0); sq(1319, .34, .3, .07); t.save('Arc_coin', .4); }
{ const t = new Take(.4), sq = (f, g, len, l, at) => [1, 3, 5].forEach((k) => t.T('sine', f * k, g * k, len, l / k, at)); [660, 550, 440, 330].forEach((f, i) => sq(f, f * .8, .07, .3, i * .08)); t.save('Arc_down', .4); }
{ const t = new Take(.3), sq = (f, g, len, l, at) => [1, 3, 5].forEach((k) => t.T('sine', f * k, g * k, len, l / k, at)); [330, 330, 440].forEach((f, i) => sq(f, f, .045, .3, i * .09)); t.save('Arc_blip', .4); }
{ const round = (name, make, top) => { const secs = 4, n = secs * R, over = R / 2, raw = new Float32Array(n + over); make(raw); const t = new Take(secs); for (let i = 0; i < n; i++) { const k = i / over; t.a[i] = i < over ? raw[i] * Math.sqrt(k) + raw[n + i] * Math.sqrt(1 - k) : raw[i]; } t.save(name, top); };
  const hiss = (list) => (raw) => { const go = list.map(([kind, f, q, l]) => [filter(kind, f, q), l]); for (let i = 0; i < raw.length; i++) raw[i] = go.reduce((s, [g, l]) => s + g(rnd() * 2 - 1) * l, 0); };
  round('Engine_ice_air', hiss([['bandpass', 270, .7, .55], ['lowpass', 130, .8, .9], ['bandpass', 1900, .6, .10]]), .55); round('Engine_ice_slide', hiss([['bandpass', 1650, .7, .8], ['bandpass', 620, .8, .5]]), .55);
  round('Engine_balls', hiss([['lowpass', 380, .9, 1.1], ['bandpass', 900, .9, .28]]), .6); round('Engine_hall', hiss([['bandpass', 420, .5, .30], ['bandpass', 1100, .6, .10]]), .4); }
// the basketball machines
{ const Q = (secs) => { const t = new Take(secs); t.Sq = (f, g, len, l, at = 0) => { [1, 3, 5, 7].forEach((k) => t.T('sine', f * k, g * k, len, l * 1.27 / k, at)); return t; }; return t; };
  new Take(.24).T('triangle', 520, 470, .20, .30).T('sine', 1130, 1090, .16, .14).P('bandpass', 1500, 1.4, .035, .6).save('Hoop_rim', .7); new Take(.14).T('sine', 240, 130, .11, .6).P('bandpass', 760, 1, .06, .8).save('Hoop_board', .75); new Take(.22).P('bandpass', 2600, .9, .16, .45).P('highpass', 4200, .7, .12, .25, .05).save('Hoop_swish', .5); new Take(.15).P('bandpass', 700, .8, .12, .35).save('Hoop_throw', .5);
  new Take(.48).T('sine', 176, 88, .10, .60).P('lowpass', 560, .8, .055, .55).T('sine', 168, 92, .08, .30, .23).P('lowpass', 520, .8, .04, .25, .23).T('sine', 160, 96, .06, .15, .38).save('Hoop_bounce', .7); new Take(.3).T('triangle', 330, 196, .26, .14).save('Hoop_cold', .5);
  Q(.24).Sq(880, 880, .07, .10).Sq(1318, 1318, .12, .10, .07).save('Hoop_score', .45); Q(.9).Sq(233, 232, .85, .10).T('sawtooth', 196, 195, .85, .11).Sq(294, 293, .85, .05).save('Hoop_buzz', .55); { const t = Q(.6); [659, 659, 988].forEach((f, i) => t.Sq(f, f, i === 2 ? .26 : .09, .085, i * .12).T('triangle', f * 2, f * 2, .12, .05, i * .12)); t.save('Hoop_hot', .5); }
  [523, 587, 659, 784, 880, 1046].forEach((f, i) => { const t = Q(.5).Sq(f, f, .08, .07).T('triangle', f * 1.5, f * 1.5, .10, .10, .06).T('triangle', f * 2, f * 2, .22, .11, .12); if (i > 1) t.P('bandpass', 900, .7, .38, .20, .05); t.save('Hoop_row' + (i + 1), .5); }); Q(.12).Sq(740, 740, .08, .1).save('Hoop_beep', .4); Q(.4).Sq(1110, 1110, .32, .1).save('Hoop_go', .45); }
