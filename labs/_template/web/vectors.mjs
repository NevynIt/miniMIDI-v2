export function parseVectors(text) {
  const rows = text.split(/\r?\n/).map(x => x.trim()).filter(x => x && !x.startsWith('#'));
  if (!rows.length) throw new Error('No fixture rows');
  return rows.map(row => {
    const values = row.split(',').map(x => x.trim());
    if (values.length !== 4 || !values.every(x => /^-?\d+$/.test(x))) throw new Error(`Invalid fixture: ${row}`);
    return values.map(Number);
  });
}
export function runVectors(client, vectors) {
  return vectors.map(([sample, gain, status, expected]) => {
    const actual = client.run([sample], gain);
    const value = actual.status === 0 ? actual.output[0] : 0;
    if (actual.status !== status || (status === 0 && value !== expected))
      throw new Error(`Fixture mismatch: ${sample},${gain}`);
    return [sample, gain, actual.status, value];
  });
}
