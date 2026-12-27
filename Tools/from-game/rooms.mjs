// node rooms.mjs [salon] : the insides of the buildings, straight out of the browser game's own files, and their plans for JadeHouse.cpp: what stands where, doors, lamps.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs'; import { gunzipSync } from 'node:zlib'; import { join, resolve } from 'node:path'; import { pathToFileURL } from 'node:url'; import { still } from './glb.mjs';
const here = import.meta.dirname, out = resolve(here, '../../Import'), game = resolve(here, '../../../JadeWalk'), src = readFileSync(join(game, 'src/drive/land.js'), 'utf8'), LIFT = new Function('return ' + /const LIFT = (\{.*?\});\n/s.exec(src)[1])(), { SITES, FLOOR } = await import(pathToFileURL(join(game, 'src/venue/lot.js')));
for (const d of ['models/room', 'world']) mkdirSync(join(out, d), { recursive: true });
const pack = (id) => { let b = readFileSync(join(game, 'land', id + '.bin')); if (b[0] === 0x1f && b[1] === 0x8b) b = gunzipSync(b); const n = b.readUInt32LE(4), head = JSON.parse(b.subarray(8, 8 + n)), from = 8 + n; return { ...head, cut: ([o, l]) => b.buffer.slice(b.byteOffset + from + o, b.byteOffset + from + o + l) }; };
/** The parts of a model in the way glb.mjs wants them. Cloth can be seen from both sides, so it gets a back. */
function parts(P, name) {
  const l = P.models[name][0], bags = new Map(); for (const p of l.parts) {
    const kind = p.mat.replace(/[+*!]$/, ''), mat = kind === 'glass' ? 'glass' : 'k_' + kind, q = new Uint16Array(P.cut(p.p)), nr = new Int8Array(P.cut(p.nr)), t = new Uint8Array(P.cut(p.c)), uv = new Float32Array(P.cut(p.u)), f = new Uint32Array(P.cut(p.f)), n = p.n, pos = new Float32Array(3 * n), nrm = new Float32Array(3 * n), col = new Uint8Array(4 * n), lift = LIFT[kind === 'shingle' ? 'wood' : kind];
    for (let i = 0; i < n; i++) { for (let k = 0; k < 3; k++) { pos[3 * i + k] = l.lo[k] + q[4 * i + k] / 65535 * (l.hi[k] - l.lo[k]); nrm[3 * i + k] = nr[4 * i + k] / 127; col[4 * i + k] = Math.min(255, Math.round((t[4 * i + k] / 255) ** 2 * 255)); } col[4 * i + 3] = t[4 * i + 3]; if (lift) { const g = col[4 * i] * .3 + col[4 * i + 1] * .55 + col[4 * i + 2] * .15; for (let k = 0; k < 3; k++) col[4 * i + k] = Math.round(g + (col[4 * i + k] - g) * .86); } }
    const J = (a, b) => { const o = new a.constructor(a.length + b.length); o.set(a); o.set(b, a.length); return o; }, put = (o) => { const e = bags.get(mat); if (!e) { bags.set(mat, o); return; } const at = e.pos.length / 3; for (const k of ['pos', 'nrm', 'uv', 'col']) e[k] = J(e[k], o[k]); e.idx = J(e.idx, o.idx.map((x) => x + at)); };
    put({ mat, pos, nrm, uv, col, idx: f }); if (/^(plain)?cloth$/.test(kind)) { const back = f.slice(); for (let i = 0; i < back.length; i += 3) { back[i + 1] = f[i + 2]; back[i + 2] = f[i + 1]; } put({ mat, pos, nrm: nrm.map((x) => -x), uv, col, idx: back }); }
  } return [...bags.values()];
}
/** Where something shines by itself: the middles of its pieces. */
function lamps(ps) { const g = ps.find((p) => p.mat === 'k_glow'); if (!g) return []; const seen = []; for (let i = 0; i < g.pos.length; i += 3) { const p = [g.pos[i], g.pos[i + 1], g.pos[i + 2]], e = seen.find((s) => Math.hypot(s.p[0] / s.n - p[0], s.p[1] / s.n - p[1], s.p[2] / s.n - p[2]) < .45); if (e) { e.n++; for (let k = 0; k < 3; k++) e.p[k] += p[k]; } else seen.push({ n: 1, p }); } return seen.map((s) => s.p.map((x) => +(x / s.n).toFixed(3))); }
/** Where the wall inside lies in the same plane as the one outside, both would flicker: the inner one comes a little into the room. */
function apart(ps, wall) { for (const p of ps) if (p.mat === 'k_plaster') for (let i = 0; i < p.pos.length; i += 3) if (Math.abs(p.pos[i + 2] + wall) < .0015 && p.nrm[i + 2] < -.9) p.pos[i + 2] -= .007; return ps; }
const list = existing(join(out, 'rooms.json')), want = process.argv.slice(2);
function existing(f) { try { return JSON.parse(readFileSync(f)); } catch { return { models: {} }; } }
for (const id of want.length ? want : ['salon']) {
  const P = pack(id), L = SITES.find((s) => s.id === id), name = id + 'in', ps = apart(parts(P, name), L.wall ?? .20), mb = still(join(out, 'models/room', name + '.glb'), name, ps); list.models[name] = ps.map((p) => p.mat);
  const plan = { at: [L.x, L.z, L.y], half: L.half, deep: L.deep, top: L.top, floor: FLOOR, door: [L.door.a, L.door.half, L.door.high], leaves: L.leaves.map((l) => ({ model: l.model, a: l.a, b: l.b, turn: l.turn ?? 0, slide: l.slide ?? 0 })), stations: P.stations ?? [], blocks: P.inside.blocks.map((b) => b.slice(0, 6)) };
  writeFileSync(join(out, 'world', `house_${id}.json`), JSON.stringify(plan)); console.log(name, ps.reduce((a, p) => a + p.idx.length / 3, 0), 'triangles', (mb / 1e6).toFixed(1), 'MB', ps.map((p) => p.mat).join(' ')); console.log(' lamps', JSON.stringify(lamps(ps)));
}
writeFileSync(join(out, 'rooms.json'), JSON.stringify(list));
