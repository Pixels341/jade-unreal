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
