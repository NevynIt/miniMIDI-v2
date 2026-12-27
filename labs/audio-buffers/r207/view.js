(function (trace) {
  const panel = document.querySelector('#r207');
  const range = panel.querySelector('input');
  const [prev,next] = panel.querySelectorAll('button');
  function draw() {
    const t = range.valueAsNumber;
    const [, ...samples] = trace.find(row => Number(row[0]) === t);
    panel.querySelector('output').value = t;
    prev.disabled = t === 6;
    next.disabled = t === 15;
    panel.querySelector('.cells').innerHTML = samples.map((value, i) => {
      const d = ((i - t + 20) % 8) - 4;
      const label = d === 0 ? 'Now' : d > 0 ? '+' + d : d;
      return `<div data-offset="${d}">Cell ${i}<strong>${value}</strong>${label}</div>`;
    }).join('');
    const event = t === 6 ? 'Write 12000 into cell 1.' :
      t < 9 ? 'The marker waits in the future.' :
      t === 9 ? 'The marker is current. It survives.' :
      t === 10 ? 'Rewrite the previous block to −6000. Earlier copies keep 12000.' :
      t < 14 ? 'The edited marker remains in history.' : 'Cell 1 has been recycled.';
    panel.querySelector('[role=status]').textContent = event +
      (t > 6 ? ' Cleared cell ' + ((t+3)%8) + ' at +3.' : '');
  }
  prev.onclick = () => { range.stepDown(); draw(); };
  next.onclick = () => { range.stepUp(); draw(); };
  range.oninput = draw;
  draw();
})
