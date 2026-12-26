// node cars.mjs [id ...] : the cars and the rifle from the game's own models. Each part that moves becomes a model with its joint in the middle; what light goes through becomes a model of its own,
// because Unreal's fast way of drawing has no glass. Writes Import/models/car/<id>/*.glb, Import/cars.json, Import/models.json and Source/JadeSample/JadeCars.h.
import { createHash } from 'node:crypto'; import { existsSync, mkdirSync, readFileSync, readdirSync, unlinkSync, writeFileSync } from 'node:fs'; import { join, resolve } from 'node:path'; import { pathToFileURL } from 'node:url';
import { Reader, compose, local, mul, still, turned } from './glb.mjs';
const here = import.meta.dirname, out = resolve(here, '../../Import'), game = resolve(here, '../../../JadeWalk'), { CARS } = await import(pathToFileURL(join(game, 'src/drive/cars.js')).href);
const IDS = ['muscle', 'convertible', 'coupe', 'roadster', 'sedan', 'midship', 'gt', 'fins', 'shark', 'burgundy', 'fastback', 'hatch', 'pod', 'dirtbike', 'quad', 'copter'], ext = { 'image/png': 'png', 'image/jpeg': 'jpg' };
for (const d of ['models/car', 'models/gun', 'textures']) mkdirSync(join(out, d), { recursive: true });
const looks = {}, pictures = {}, r5 = (x) => +x.toFixed(5);

/** The surfaces of one model. Cars share most of theirs: the same look gets the same name. */
function surfaces(r, pre, id) {
  const pic = (t, flat) => { if (!t) return null; const im = r.j.images[r.j.textures[t.index].source], b = r.bytes(im.bufferView), n = `${pre}_${createHash('sha1').update(b).digest('hex').slice(0, 10)}${flat ? '_n' : ''}`; if (!pictures[n]) { writeFileSync(join(out, 'textures', `${n}.${ext[im.mimeType]}`), b); pictures[n] = { flat, green: flat, file: `${n}.${ext[im.mimeType]}` }; } return n; };
  return r.j.materials.map((m, i) => {
    const p = m.pbrMetallicRoughness ?? {}, e = m.extensions ?? {}, c = p.baseColorFactor ?? [1, 1, 1, 1], g = e.KHR_materials_emissive_strength?.emissiveStrength ?? 1, base = (m.name ?? 'm' + i).replace(/\W+/g, '_');
    const look = { type: 'model', color: c.slice(0, 3).map(r5), rough: p.roughnessFactor ?? 1, metal: p.metallicFactor ?? 1, alpha: c[3], clear: m.alphaMode === 'BLEND', glow: m.emissiveFactor?.map((x) => x * g) ?? null, coat: e.KHR_materials_clearcoat?.clearcoatFactor ?? 0, coatRough: e.KHR_materials_clearcoat?.clearcoatRoughnessFactor ?? 0, map: pic(p.baseColorTexture, false), normal: pic(m.normalTexture, true), normalScale: m.normalTexture?.scale ?? 1, two: !!m.doubleSided, painted: r.j.meshes.some((h) => h.primitives.some((q) => q.material === i && q.attributes.COLOR_0 !== undefined)) };
    const own = base === 'paint', text = JSON.stringify(look); if (own) { looks[`${pre}_paint_${id}`] = look; return `${pre}_paint_${id}`; }
    for (let k = 0; ; k++) { const n = `${pre}_${base}${k ? '_' + k : ''}`; if (!looks[n]) looks[n] = look; if (JSON.stringify(looks[n]) === text) return n; }
  });
}
/** All the shapes from a node downwards, in the frame that M starts from. skip(name): leave these and what hangs on them. */
function gather(r, names, i, M, skip, list = [], top = true) {
  const n = r.j.nodes[i]; if (!top && skip(n.name ?? '', n)) return list; const W = top ? M : mul(M, local(n));
  if (n.mesh !== undefined) for (const p of r.j.meshes[n.mesh].primitives) {
    const a = p.attributes, raw = { pos: r.get(a.POSITION), nrm: a.NORMAL !== undefined ? r.get(a.NORMAL) : null, uv: a.TEXCOORD_0 !== undefined ? r.get(a.TEXCOORD_0) : null, col: a.COLOR_0 !== undefined ? r.get(a.COLOR_0) : null, idx: p.indices !== undefined ? Uint32Array.from(r.get(p.indices, true)) : null }; raw.idx ??= Uint32Array.from({ length: raw.pos.length / 3 }, (_, k) => k);
    if (raw.col) { const w = raw.col.length / (raw.pos.length / 3), c = new Uint8Array(raw.pos.length / 3 * 4).fill(255); for (let k = 0; k < c.length / 4; k++) for (let q = 0; q < 3; q++) c[k * 4 + q] = Math.round(raw.col[k * w + q] * 255); raw.col = c; }
    list.push({ mat: names[p.material], ...turned(raw, W) });
  }
  for (const c of n.children ?? []) gather(r, names, c, W, skip, list, false); return list;
}
/** One list for each surface. */
function joined(list) {
  const by = new Map(); for (const p of list) { const k = p.mat + !!p.col; if (!by.has(k)) by.set(k, []); by.get(k).push(p); }
  return [...by.values()].map((l) => { const n = l.reduce((s, p) => s + p.pos.length / 3, 0), o = { mat: l[0].mat, pos: new Float32Array(n * 3), nrm: new Float32Array(n * 3), uv: new Float32Array(n * 2), col: l[0].col ? new Uint8Array(n * 4) : null, idx: new Uint32Array(l.reduce((s, p) => s + p.idx.length, 0)) }; let at = 0, i = 0; for (const p of l) { o.pos.set(p.pos, at * 3); if (p.nrm) o.nrm.set(p.nrm, at * 3); if (p.uv) o.uv.set(p.uv, at * 2); if (o.col) o.col.set(p.col, at * 4); for (const x of p.idx) o.idx[i++] = x + at; at += p.pos.length / 3; } return o; });
}
const tris = (l) => l.reduce((n, p) => n + p.idx.length / 3, 0), APART = /^(door_[LR]|hind_[LR]|gate_[LR]|steering|wheel_[FR][LR]|caliper_F[LR]|needle_(rpm|speed)|c_popup|c_softtop|stand|lever|c_rotor)$/;

const cars = [], table = [];
for (const id of IDS) {
  const spec = CARS.find((c) => c.id === id), r = new Reader(join(game, 'car', id + '.glb')), names = surfaces(r, 'car', id), J = r.j, parent = new Map(); J.nodes.forEach((n, i) => (n.children ?? []).forEach((c) => parent.set(c, i)));
  const world = (i) => (parent.has(i) ? mul(world(parent.get(i)), local(J.nodes[i])) : local(J.nodes[i])), car = { id, name: spec.name, parts: [] }, dir = join(out, 'models/car', id); mkdirSync(dir, { recursive: true }); for (const f of readdirSync(dir)) unlinkSync(join(dir, f));
  const put = (name, list, at = [0, 0, 0], extra = {}) => { const part = { name, at, body: false, glass: false, ...extra }; for (const glass of [false, true]) { const l = joined(list.filter((p) => !!looks[p.mat].clear === glass)); if (!l.length) continue; const file = name + (glass ? '_glass' : ''); still(join(dir, file + '.glb'), file, l); part[glass ? 'glass' : 'body'] = true; } if (part.body || part.glass) { part.triangles = tris(list); car.parts.push(part); } };
  // what sits on a door or on the steering wheel (windows, buttons) goes with it
  const moves = (n) => APART.test(n) || (id === 'copter' && n === 'c_fan'), named = new Set(J.nodes.map((n) => n.name)), owner = (n) => (n.extras?.on && moves(n.extras.on) && named.has(n.extras.on) ? n.extras.on : null);
  const rest = []; for (const i of J.scenes[J.scene ?? 0].nodes) gather(r, names, i, world(i), (n, node) => moves(n) || !!owner(node), rest, true); put('body', rest);
  J.nodes.forEach((n, i) => { if (!moves(n.name ?? '')) return; const W = world(i), at = [W[12], W[13], W[14]], M = [...W]; M[12] = M[13] = M[14] = 0; const x = n.extras ?? {}; put(n.name.replace(/^c_/, ''), [...gather(r, names, i, M, () => false), ...J.nodes.flatMap((o, k) => { if (owner(o) !== n.name) return []; const T = [...world(k)]; for (let c = 0; c < 3; c++) T[12 + c] -= at[c]; return gather(r, names, k, T, () => false); })], at, { from: x.sweep?.[0] ?? -2.234, to: x.sweep?.[1] ?? 2.234, amount: x.amount ?? 0 }); });
  cars.push(car); const s = spec.stats, f = (x, n = 1) => `${(+x).toFixed(Math.max(1, n))}f`, v = (a) => `FVector(${[a[0], a[2], a[1]].map((x) => (x * 100).toFixed(1)).join(', ')})`, paint = looks[`car_paint_${id}`].color, gears = spec.engine.gears, top = [...gears.slice(0, -1), Math.max(gears.at(-1), s.top)];
  const part = (p) => `{ TEXT("${p.name}"), ${v(p.at)}, ${p.body}, ${p.glass}, ${f(p.from ?? 0, 3)}, ${f(p.to ?? 0, 3)}, ${f(p.amount ?? 0, 3)} }`;
  table.push(`\t\t{ TEXT("${id}"), TEXT("${spec.name}"), TEXT("Engine_${spec.engine.sound}"), ${f(spec.wheelbase * 50)}, ${f(spec.track * 100)}, ${f(spec.radius * 100)}, ${f(spec.half[0] * 100)}, ${f(spec.half[1] * 100)}, ${f(s.lb * .45359, 0)}, ${f(s.hp * 746, 0)}, ${f(s.top * 44.704, 0)}, ${f(s.grip, 2)}, ${f(s.stop, 0)}, ${f(s.steer, 2)}, ${f(s.firm, 2)}, ${f(spec.feel0?.lock ?? .55, 2)}, ${['rear', 'front', 'all'].indexOf(s.drive)},\n\t\t\t${f(spec.engine.idle, 0)}, ${f(spec.engine.top, 0)}, ${f(spec.dial.rpm, 0)}, ${f(spec.dial.mph, 0)}, { ${top.map((g) => f(g)).join(', ')} }, ${top.length},\n\t\t\t${v(spec.hip.toArray())}, ${v(spec.wheel.toArray())}, ${v(spec.eye)}, FVector(${(spec.beam.x * 100).toFixed(1)}, ${(spec.beam.z * 100).toFixed(1)}, ${(spec.shaft[1] * 100).toFixed(1)}), ${f(spec.tilt * 180 / Math.PI)}, ${f(spec.open, 3)}, ${!!spec.gull}, ${!!spec.roof}, ${!!spec.bare}, ${{ 'bike': 1, 'four-wheeler': 2, helicopter: 3 }[spec.kind] ?? (spec.auto ? 4 : 0)}, ${spec.rear ? v(spec.rear.hip.toArray?.() ?? spec.rear.hip) : 'FVector(0.0)'}, ${spec.rear ? v(spec.rear.eye) : 'FVector(0.0)'}, ${spec.fly ? v(spec.fly.map((x) => x / 100)) : 'FVector(0.0)'}, FLinearColor(${paint.map((x) => f(x, 4)).join(', ')}),\n\t\t\t{ ${car.parts.map(part).join(', ')} } },`);
  console.log(id.padEnd(12), spec.name.padEnd(12), car.parts.map((p) => `${p.name}${p.glass ? '*' : ''} ${(p.triangles / 1000).toFixed(1)}`).join('  '));
}
{ // the rifle
  const r = new Reader(join(game, 'guns/guns.glb')), names = surfaces(r, 'gun', 'gun'), l = []; r.j.nodes.forEach((n, i) => { if (/^goshawk_/.test(n.name ?? '')) gather(r, names, i, local(n), () => false, l, true); }); still(join(out, 'models/gun', 'Goshawk.glb'), 'Goshawk', joined(l)); const used = new Set(l.map((p) => p.mat)); for (const k of Object.keys(looks)) if (k.startsWith('gun_') && !used.has(k)) delete looks[k];
}
const seen = new Set(Object.values(looks).flatMap((l) => [l.map, l.normal])); for (const k of Object.keys(pictures)) if (!seen.has(k)) { unlinkSync(join(out, 'textures', pictures[k].file)); delete pictures[k]; }
for (const f of readdirSync(join(out, 'textures'))) if (/^(car|gun)_/.test(f) && !Object.values(pictures).some((p) => p.file === f)) unlinkSync(join(out, 'textures', f));
writeFileSync(join(out, 'cars.json'), JSON.stringify(cars, null, 1)); writeFileSync(join(out, 'models.json'), JSON.stringify({ looks, pictures }, null, 1)); if (existsSync(join(out, 'car.json'))) unlinkSync(join(out, 'car.json')); void readFileSync; void compose;
writeFileSync(resolve(here, '../../Source/JadeSample/JadeCars.h'), `// Written by Tools/from-game/cars.mjs from the browser game's own measures. Centimetres in the car's frame (left, forward, up), kilograms, watts, miles an hour, radians.
#pragma once
#include "CoreMinimal.h"

/** A part with its joint: whether it has a solid and a clear half, and how far it turns (needles, pop-up lamps). */
struct FCarPart { const TCHAR* Name; FVector At; bool bBody, bGlass; float From, To, Amount; };

struct FCarSpec
{
	const TCHAR *Id, *Name, *Sound;
	float HalfBase, HalfTrack, Radius, HalfWide, HalfLong, Mass, Power, Top, Grip, StopFeet, Quick, Firm, Lock;   // Top in cm/s, Lock in radians
	int32 Drive;                                                                                                  // 0 the rear wheels, 1 the front ones, 2 all four
	float Idle, Redline, DialRevs, DialMph;
	TArray<float> Gears;                                                                                          // mph at the end of each gear
	int32 GearCount;
	FVector Hip, Wheel, Eye, Lamp;                                                                                // Lamp: to the side, forward, up
	float Tilt, Open;
	bool bGull, bRoof, bBare;
	int32 Sort;                                                                                                   // 0 a car, 1 a motorbike, 2 a four-wheeler, 3 a helicopter, 4 a car that drives itself
	FVector MateHip, MateEye, Fly;                                                                                // the one behind on a bike; Fly: the line that the doors of the one that drives itself swing about
	FLinearColor Paint;
	TArray<FCarPart> Parts;
};

namespace JadeCars
{
	inline const TArray<FCarSpec>& All()
	{
		static const TArray<FCarSpec> Table =
		{
${table.join('\n')}
		};
		return Table;
	}
	inline const FCarSpec& Get(FName Id) { for (const FCarSpec& S : All()) if (Id == S.Id) return S; return All()[0]; }
}
`);
console.log(Object.keys(looks).length, 'surfaces', Object.keys(pictures).length, 'pictures');
