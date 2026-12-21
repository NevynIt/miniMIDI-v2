// Same memory-1 rows for the browser, native test inputs, and portable exports.
// This score starts on frame zero at 120 BPM with empty opening state.
const Take125 = (() => {
  const opening = () => ({
    held: [], sustained: [], pedals: Array(16).fill(0), programPlusOne: Array(16).fill(0), complete: 1
  });
  const doc = rows => ({
    format:'memory-1', rate:48000, ticksPerQuarter:2880000, start:0, length:768000, milliBpm:120000,
    barFrames:Array.from({length:9}, (_,i) => i*96000), opening:opening(), rows
  });
  function read(text, tag) {
    return text.split('\n').filter(line => line.startsWith(tag+','))
      .map(line => line.slice(2).split(',').map(Number));
  }
  function load(engine, take) {
    const same=(ref,v) => Array.isArray(ref) ? Array.isArray(v) && ref.length===v.length &&
      ref.every((k,i)=>v[i]===k) : ref===v;
    const {opening,rows,...expected}=doc([]);
    if (!take || !Array.isArray(take.rows) || take.rows.length > 64 ||
        Object.entries(opening).some(([k,v]) => !same(v,take.opening?.[k])) ||
        Object.entries(expected).some(([k,v]) => !same(v,take[k])))
      throw Error('Choose a 120 BPM eight-bar Memory take from this demo.');
    engine._clearRows();
    for (const row of take.rows) {
      if (!Array.isArray(row) || row.length !== 7 ||
          !row.every(x => Number.isInteger(x) && x >= 0 && x <= 0xffffffff) ||
          !engine._pushRow(...row)) throw Error('Check the IDs, frame times and MIDI bytes.');
    }
  }
  function run(engine, mode, take, edit=-1, key=0, chord=0xaa) {
    if (take) load(engine, take);
    const frames = engine._render(mode, edit, key, chord);
    if (!frames) throw Error('Expected four complete notes with matching releases in each selected part.');
    const text = engine.UTF8ToString(engine._rows());
    const pcm = new Int16Array(engine.HEAP16.buffer, engine._samples(), frames*2).slice();
    return {text, pcm, frames, take:doc(read(text,'M')), notes:read(text,'N'), ids:read(text,'I')};
  }
  // Apply the sequencer's actual edited pitch to a COPY of the two source
  // messages. Preserve both IDs, original absolute frames and input bytes.
  function exportEdit(take, result) {
    const pitches = new Map();
    const starts = result.notes.filter(n => n[3] >> 4 === 9 && n[5]);
    result.ids.forEach(([,on,off],i) => {
      pitches.set(on, starts[i][4]);
      pitches.set(off, starts[i][4]);
    });
    return doc(take.rows.map(r => {
      const row = r.slice();
      if (pitches.has(row[0])) row[5] = pitches.get(row[0]);
      return row;
    }));
  }
  return {doc, read, run, exportEdit};
})();
if (typeof module !== 'undefined') module.exports = Take125;
