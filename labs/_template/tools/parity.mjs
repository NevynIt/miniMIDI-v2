import { readFile } from 'node:fs/promises';
import { spawnSync } from 'node:child_process';
import { createClient } from '../build/wasm/web/client.mjs';
import { parseVectors, runVectors } from '../web/vectors.mjs';

try {
  const [binary, fixtures] = process.argv.slice(2);
  if (!binary || !fixtures) throw new Error('usage: node tools/parity.mjs native_test_binary fixtures.csv');
  const native = spawnSync(binary, [fixtures, '--report'], { encoding: 'utf8' });
  if (native.error || native.status !== 0) throw new Error(native.error?.message || native.stderr || 'Native runner failed');
  const vectors = parseVectors(await readFile(fixtures, 'utf8'));
  // Supplying bytes avoids Node file:// fetch differences between SDK versions.
  const client = await createClient({ wasmBinary: await readFile(new URL('../build/wasm/web/lab.wasm', import.meta.url)) });
  try {
    const observed = runVectors(client, vectors);
    if (JSON.stringify(observed) !== JSON.stringify(parseVectors(native.stdout))) throw new Error('Native/WASM mismatch');
    console.log(`PASS: ${vectors.length} native/WASM fixture results match. Browser tests are a separate gate.`);
  } finally { client.dispose(); }
} catch (error) { console.error(error.message); process.exitCode = 1; }
