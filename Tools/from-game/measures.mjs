// node measures.mjs : writes Source/JadeSample/JadeMoves.h from the recorded movements of everybody who is there.
import { existsSync, readFileSync, writeFileSync } from 'node:fs'; import { join, resolve } from 'node:path';
const here = import.meta.dirname, out = resolve(here, '../../Import'), WHO = { jade: ['Jade', 160], d: ['D', 175.4], pixels: ['Pixels', 160], robin: ['Robin', 159.6] };   // how high the eyes are
const all = Object.keys(WHO).filter((k) => existsSync(join(out, k + '.json')) && Object.keys(JSON.parse(readFileSync(join(out, k + '.json'))).clips).length).map((k) => [k, JSON.parse(readFileSync(join(out, k + '.json')))]), fix = (x) => (+x).toFixed(4) + 'f', names = Object.keys(all[0][1].clips);
const row = ([k, { clips: c }]) => { const m = (n, f, g = 1) => fix((c[n]?.[f] ?? 1) * g); return `\t\t{ TEXT("${WHO[k][0]}"), ${[fix(WHO[k][1]), m('walk', 'metres'), m('sprint', 'metres'), m('crouchwalk', 'metres'), m('jog_back', 'metres'), m('jog_left', 'metres'), m('walk', 'speed', 100), m('sprint', 'speed', 100), m('jump', 'up'), m('jump', 'down'), m('leap', 'up'), m('leap', 'down'), m('sit', 'from'), m('sit', 'to')].join(', ')} },`; };
writeFileSync(resolve(here, '../../Source/JadeSample/JadeMoves.h'), `// Written by Tools/from-game/measures.mjs: the recorded movements and everybody's measures. Metres per two steps, centimetres per second, seconds.
#pragma once
#include "CoreMinimal.h"

namespace JadeMoves
{
\tinline const TCHAR* const Names[] = { ${names.map((n) => `TEXT("${n}")`).join(', ')} };
\tstruct FBody { const TCHAR* Name; float Eyes, WalkMetres, SprintMetres, LowMetres, JogBackMetres, JogSideMetres, WalkSpeed, SprintSpeed, JumpUp, JumpDown, LeapUp, LeapDown, SteerFrom, SteerTo; };
\tinline constexpr FBody Bodies[] =
\t{
${all.map(row).join('\n')}
\t};
\tinline constexpr float SprintSpeed = ${fix(all[0][1].clips.sprint.speed * 100)};   // everybody is equally fast
}
`);
// ---- the tennis strokes: where the middle of the strings is when the ball is hit, in the body's own frame (left, forward, up; centimetres)
const court = Object.keys(WHO).map((k) => [k, join(out, k === 'jade' ? 'moves' : 'moves/' + k)]).filter(([, d]) => existsSync(join(d, 'tennis.json'))); if (court.length) {
  const HIT = 21, HEAD = .45, lines = court.map(([k, d]) => {
    const { joints, clips, more } = JSON.parse(readFileSync(join(d, 'tennis.json'))), n = joints.length + 2, hits = Object.keys(more.balls).map((name) => { const b = readFileSync(join(d, name + '.bin')), f = new Float32Array(b.buffer.slice(b.byteOffset, b.byteOffset + b.length)), head = (i) => { const m = f.subarray((i * n + joints.length) * 16, (i * n + joints.length) * 16 + 16); return [m[12] + m[4] * HEAD, m[13] + m[5] * HEAD, m[14] + m[6] * HEAD]; }, p = head(HIT), g = more.balls[name], off = Math.hypot(p[0] - g[0], p[1] - g[1], p[2] - g[2]); if (off > .12) console.log(k, name, 'misses its ball by', (off * 100).toFixed(1), 'cm', p.map((x) => x.toFixed(2)).join(' ')); return `FVector(${(p[0] * 100).toFixed(1)}, ${(p[2] * 100).toFixed(1)}, ${(p[1] * 100).toFixed(1)})`; }); void clips;
    return `\t\t{ ${(more.high).toFixed(3)}f, ${(more.size).toFixed(3)}f, ${(more.mid[1] + .22).toFixed(3)}f, { ${hits.join(', ')} } },`; }), names = Object.keys(JSON.parse(readFileSync(join(court[0][1], 'tennis.json'))).more.balls);
  writeFileSync(resolve(here, '../../Source/JadeSample/JadeStrokes.h'), `// Written by Tools/from-game/measures.mjs: the recorded tennis strokes. High: where a serve is met, Eyes: how high somebody looks from (metres); Hits: the middle of the strings when the ball is hit, in the body's own frame (left, forward, up; centimetres).
#pragma once
#include "CoreMinimal.h"

namespace JadeStrokes
{
\t/** Seconds from the beginning of a recorded stroke until the ball is hit, and when the ball leaves the hand. */
\tinline constexpr float Lead = ${(HIT / 60).toFixed(4)}f, Leaves = .36f;
\tinline constexpr int32 Many = ${names.length};
\tinline const TCHAR* const Names[Many] = { ${names.map((x) => `TEXT("${x}")`).join(', ')} };
\tstruct FHits { float High, Size, Eyes; FVector Hits[Many]; };
\tinline const FHits Bodies[] =
\t{
${lines.join('\n')}
\t};
}
`); console.log('strokes of', court.length, 'people');
}
