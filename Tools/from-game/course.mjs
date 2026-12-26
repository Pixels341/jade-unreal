// node course.mjs : the race circuit as numbers, straight from the browser game's own file: Import/world/course.txt, which JadeCourse.cpp reads, and Import/world/meadow2.bin, where grass grows there.
import { writeFileSync, mkdirSync } from 'node:fs'; import { join, resolve } from 'node:path'; import { pathToFileURL } from 'node:url';
const here = import.meta.dirname, out = resolve(here, '../../Import/world'), game = resolve(here, '../../../JadeWalk'); mkdirSync(out, { recursive: true });
const { Course, HALF } = await import(pathToFileURL(join(game, 'src/race/course.js'))), C = new Course(), f = (v, n = 3) => +v.toFixed(n);
// every point of the middle line: place, height, how much it bends (per metre, to the left above 0), the barrier on the left and on the right, the best line (metres to the left)
const rows = C.road.map((p, i) => [f(p.x), f(p.z), f(C.height(p.x, p.z)), f(C.bend[i], 6), f(C.wide[0][i]), f(C.wide[1][i]), f(C.line[i])].join(' '));
writeFileSync(join(out, 'course.txt'), [`${C.count} ${f(C.length, 4)} ${HALF}`, ...rows].join('\n') + '\n');
const W = { x0: -430, z0: -430, step: 2, n: 431 }, h = Buffer.alloc(20); h.writeFloatLE(W.x0, 0); h.writeFloatLE(W.z0, 4); h.writeFloatLE(W.step, 8); h.writeInt32LE(W.n, 12); h.writeInt32LE(W.n, 16);
const b = Buffer.alloc(W.n * W.n * 2); for (let j = 0, k = 0; j < W.n; j++) for (let i = 0; i < W.n; i++) { b[k++] = Math.max(0, Math.min(255, Math.round(C.grows(W.x0 + i * W.step, W.z0 + j * W.step) * 255))); b[k++] = 0; }
writeFileSync(join(out, 'meadow2.bin'), Buffer.concat([h, b])); console.log(C.count, 'points', f(C.length), 'm', 'heights', Math.min(...C.road.map((p) => C.height(p.x, p.z))).toFixed(2), Math.max(...C.road.map((p) => C.height(p.x, p.z))).toFixed(2), 'lowest ground', Math.min(...C.high).toFixed(2));
