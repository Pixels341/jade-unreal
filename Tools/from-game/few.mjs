// node few.mjs jade|d|pixels|robin clip[,clip] : a small file with only these movements, on the bones of the finished model.
// Bringing in a whole person takes minutes; these take seconds (JADE_ONLY=moves in build_sample.py). Run person.mjs first.
import { mkdirSync } from 'node:fs'; import { join, resolve } from 'node:path'; import { Reader, Writer } from './glb.mjs';
const out = resolve(import.meta.dirname, '../../Import'), id = process.argv[2], NAME = { jade: 'Jade', d: 'D', pixels: 'Pixels', robin: 'Robin' }[id], want = process.argv[3].split(',');
const r = new Reader(join(out, 'models', id, NAME + '.glb')), J = r.j, w = new Writer(), skin = J.skins[0], bones = new Set(skin.joints);
if (skin.joints.some((n, i) => n !== i)) throw Error('the bones are expected to come first');
w.j.nodes = skin.joints.map((i) => { const n = structuredClone(J.nodes[i]); if (n.children) n.children = n.children.filter((c) => bones.has(c)); if (!n.children?.length) delete n.children; return n; });
w.j.skins = [{ joints: [...skin.joints], skeleton: skin.skeleton, inverseBindMatrices: w.accessor(r.get(skin.inverseBindMatrices), 'MAT4') }];
// one small triangle for every bone, so that none of them is left out
const N = skin.joints.length, pos = new Float32Array(N * 9), nrm = new Float32Array(N * 9), joints = new Uint16Array(N * 12), weights = new Float32Array(N * 12), idx = new Uint32Array(N * 3).map((_, i) => i);
for (let k = 0; k < N; k++) for (let c = 0; c < 3; c++) { const v = k * 3 + c; pos.set([k * .01 + (c === 1 ? .005 : 0), c === 2 ? .005 : 0, 0], v * 3); nrm.set([0, 0, 1], v * 3); joints[v * 4] = k; weights[v * 4] = 1; }
w.j.meshes.push({ name: NAME + '_few', primitives: [w.primitive({ mat: 'few', pos, nrm, uv: new Float32Array(N * 6), joints, weights, idx })] });
w.j.nodes.push({ name: NAME + '_few', mesh: 0, skin: 0 }); w.j.scenes[0].nodes.push(skin.skeleton ?? 0, w.j.nodes.length - 1);
w.j.animations = want.map((name) => { const a = J.animations.find((x) => x.name === name); if (!a) throw Error('no movement ' + name); const seen = new Map(), copy = (i, range) => { if (!seen.has(i)) seen.set(i, w.accessor(r.get(i), J.accessors[i].type, { range })); return seen.get(i); }; return { name, channels: a.channels, samplers: a.samplers.map((s) => ({ ...s, input: copy(s.input, true), output: copy(s.output) })) }; });
mkdirSync(join(out, 'moves', 'few'), { recursive: true }); console.log(NAME, (w.save(join(out, 'moves', 'few', NAME + '.glb')) / 1e3).toFixed(0) + ' KB', want.join(' '));
