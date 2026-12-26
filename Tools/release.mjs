// node release.mjs 0.1 : makes Build/Jade-Unreal.zip from the packaged game in Build/Ready.
// The compiler writes the folders of this computer into the .exe, and with them the name of whoever is signed in. It is replaced by as many other letters.
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { userInfo } from 'node:os';
import { join, resolve } from 'node:path';

const build = resolve(import.meta.dirname, '../Build'), from = join(build, 'Ready/Windows'), version = process.argv[2];
if (!version || !existsSync(join(from, 'JadeSample.exe'))) throw Error('node release.mjs <version>, after the game was packaged');
const to = join(build, 'Jade Unreal ' + version), zip = join(build, 'Jade-Unreal.zip'), who = userInfo().username, other = 'x'.repeat(who.length);
for (const old of [to, zip]) if (existsSync(old)) rmSync(old, { recursive: true });
mkdirSync(to, { recursive: true });
cpSync(from, to, { recursive: true, filter: (f) => !/Manifest_\w+\.txt$|\.pdb$/.test(f) });

const files = (d) => readdirSync(d).flatMap((n) => { const f = join(d, n); return statSync(f).isDirectory() ? files(f) : [f]; });
let changed = 0;
for (const f of files(to)) {
  const b = readFileSync(f); let hit = false;
  for (const code of ['latin1', 'utf16le']) for (const slash of ['\\', '/', '\\\\']) {
    const a = Buffer.from('Users' + slash + who, code), z = Buffer.from('Users' + slash + other, code);
    for (let i = b.indexOf(a); i >= 0; i = b.indexOf(a, i + a.length)) { z.copy(b, i); changed++; hit = true; }
  }
  if (hit) writeFileSync(f, b);
  for (let i = 0; i < b.length; i += 6.4e7) if (new RegExp('Users[\\\\/]+' + who, 'i').test(b.toString('latin1', i, i + 6.4e7 + 400).replaceAll('\0', ''))) throw Error('the name is still in ' + f);   // a string holds half a gigabyte at most
}
execFileSync(join(process.env.SystemRoot ?? 'C:/Windows', 'System32/tar.exe'), ['-a', '-c', '-f', zip, '-C', build, 'Jade Unreal ' + version], { stdio: 'inherit' });
console.log('places changed:', changed, ' zip:', (statSync(zip).size / 1e6).toFixed(0) + ' MB');
