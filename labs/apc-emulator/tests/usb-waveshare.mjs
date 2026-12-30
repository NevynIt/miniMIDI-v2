// Build the Web Serial player for Waveshare RP2350-USB-C (34641).
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFile, writeFile} from 'node:fs/promises';
import {resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {compileProject} from '../web/standard/native/compiler.js';
import {packBoot, assemble} from '../web/standard/designer/package.js';

const dir = process.env.FW_RESULTS;
if (!dir) throw Error('Set FW_RESULTS to a private build directory');
const build = resolve(dir, 'waveshare_rp2350_usb_c');
const source = fileURLToPath(new URL('../../../configurator/native-loader/', import.meta.url));
const usb = new URL('../web/standard/usb/', import.meta.url);
const options = {stdio: 'inherit', env: {...process.env, SOURCE_DATE_EPOCH: '1797811200'}};
execFileSync('cmake', ['-S', source, '-B', build, '-G', 'Ninja',
  '-DPICO_BOARD=waveshare_rp2350_usb_c', '-DMM_RAM=OFF', '-DMM_DESIGNER=ON',
  '-DCMAKE_BUILD_TYPE=Release'], options);
execFileSync('cmake', ['--build', build, '-j6'], options);
const core = await readFile(resolve(build, 'receiver.bin'));
assert(core.includes('miniMIDI APC WS34641') && core.includes('waveshare_rp2350_usb_c'));
const template = await readFile(resolve(build, 'receiver.uf2'));
const project = JSON.parse(await readFile(new URL('project.json', usb), 'utf8'));
const arm = await compileProject(project, 'rp2350', readFile);
const {record} = packBoot(project, arm);
const {uf2, end} = assemble(template, arm.target, record);
// ARM code is shared with Pico 2. This board has a smaller flash.
assert(end <= 2 * 1024 * 1024, 'Image exceeds the 2 MiB Waveshare flash');
await writeFile(new URL('apc-live-waveshare-rp2350-usb-c.uf2', usb), uf2, {mode: 0o644});
console.log('WS34641 · USB Device', {receiver: core.length, end, uf2: uf2.length});
