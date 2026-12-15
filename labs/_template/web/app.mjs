import { createClient } from './client.mjs';
import { smoke } from './tests/smoke.mjs';
const $ = id => document.getElementById(id);
let client;
function showError(error) { $('status').textContent = `ERROR: ${error.message}`; }
function scenario() {
  const text = $('samples').value.trim();
  const samples = text === '' ? [] : text.split(',').map(value => {
    if (value.trim() === '') throw new Error('Empty sample field');
    return Number(value.trim());
  });
  return { schema: 1, samples, gain_q8: Number($('gain').value) };
}
function run() {
  $('results').replaceChildren();
  const input = scenario();
  const result = client.run(input.samples, input.gain_q8);
  $('status').textContent = result.status === 0 ? `OK: ${result.output.length} samples` : `C++ rejected input; status=${result.status}`;
  result.output.forEach((value, i) => {
    const tr = document.createElement('tr');
    for (const cell of [i, input.samples[i], value]) {
      const td = document.createElement('td'); td.textContent = String(cell); tr.append(td);
    }
    $('results').append(tr);
  });
  return result;
}
function guarded(fn) { return () => { try { fn(); } catch (error) { showError(error); } }; }
try {
  client = await createClient();
  $('version').textContent = `Starter 0.1.0 / C++ ABI ${client.version} / block limit ${client.capacity}`;
  for (const id of ['run','reset','export','smoke','import']) $(id).disabled = false;
  $('run').onclick = guarded(run);
  $('reset').onclick = guarded(() => { $('samples').value = '-32768,-1001,0,1000,20000,32767'; $('gain').value = '128'; run(); });
  $('export').onclick = guarded(() => {
    const value = scenario(); client.run(value.samples, value.gain_q8);
    const url = URL.createObjectURL(new Blob([JSON.stringify(value, null, 2)], { type: 'application/json' }));
    const link = document.createElement('a'); link.href = url; link.download = 'lab-scenario.json'; link.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  });
  $('import').onchange = async () => {
    try {
      const file = $('import').files[0]; if (!file) return;
      if (file.size > 100000) throw new Error('Scenario file too large');
      const value = JSON.parse(await file.text());
      if (value.schema !== 1) throw new Error('Unsupported scenario schema');
      client.run(value.samples, value.gain_q8); // Validate before applying UI state.
      $('samples').value = value.samples.join(','); $('gain').value = String(value.gain_q8); run();
    } catch (error) { showError(error); }
    finally { $('import').value = ''; }
  };
  $('smoke').onclick = async () => {
    $('smoke').disabled = true;
    try { $('status').textContent = await smoke(); document.body.dataset.smoke = 'passed'; }
    catch (error) { document.body.dataset.smoke = 'failed'; showError(error); }
    finally { $('smoke').disabled = false; }
  };
  run();
} catch (error) { showError(error); }
window.addEventListener('pagehide', event => { if (!event.persisted) client?.dispose(); });
