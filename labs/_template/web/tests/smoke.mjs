import { createClient } from '../client.mjs';
import { parseVectors, runVectors } from '../vectors.mjs';

export async function smoke() {
  const response = await fetch(new URL('../fixtures/gain.csv', import.meta.url));
  if (!response.ok) throw new Error(`Fixture HTTP ${response.status}`);
  const vectors = parseVectors(await response.text());
  for (let i = 0; i < 3; ++i) {
    const client = await createClient();
    try {
      runVectors(client, vectors);
      if (JSON.stringify(client.run([-1001, 1000], 128).output) !== '[-500,500]') throw new Error('Block mismatch');
      if (client.run([], 256).status !== 0 || client.run([1], -1).status !== 1) throw new Error('Error/empty mismatch');
      let rejected = false;
      try { client.run([1.5], 256); } catch { rejected = true; }
      if (!rejected) throw new Error('Invalid sample accepted');
      rejected = false;
      try { client.run(Array(client.capacity + 1).fill(0), 256); } catch { rejected = true; }
      if (!rejected) throw new Error('Oversized array accepted');
    } finally { client.dispose(); }
    let rejected = false;
    try { client.run([1], 256); } catch { rejected = true; }
    if (!rejected) throw new Error('Disposed client accepted call');
  }
  return `PASS: ${vectors.length} fixtures; block, invalid-input and lifecycle checks; 3 instances`;
}
