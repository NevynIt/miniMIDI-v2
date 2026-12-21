// Feed a saved case to build/r47/run or another line adapter. Scores and
// expected responses stay in the fixture, independent of the command stream.
import { readFileSync } from 'node:fs';
const path = process.argv[3] || new URL('./fixtures/replay.json', import.meta.url);
const data = JSON.parse(readFileSync(path));
const name = process.argv[2] || 'firstNote';
let actions;
if (name === 'clock') {
  const c = data.clock;
  actions = c.actions.slice();
  const pulse = at => actions.push([at, 'midi '+c.port+' 248 0 0']);
  for (let f=c.firstPulse; f<c.dropAt; f+=c.period) pulse(f);
  for (let i=0; i<c.countAfterReturn; ++i) pulse(c.returnAt+i*c.newPeriod);
  actions.sort((a,b)=>a[0]-b[0]); // stable, clock after explicit actions
} else {
  if (!data.runs[name]?.actions) throw Error('Choose play, firstNote, remote, keepEight, rolling or clock');
  actions = data.runs[name].actions.map(a=>[a.frame,a.command]);
}
let last = 0;
for (const [at,command] of actions) {
  if (!Number.isSafeInteger(at) || at<last) throw Error('Invalid event time');
  if (at>last) console.log('advance',at-last);
  console.log(command);
  last = at;
}
