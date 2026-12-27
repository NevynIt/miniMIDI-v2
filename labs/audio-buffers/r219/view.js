(function (trace) {
  const panel = document.querySelector('#r219');
  const menu = panel.querySelector('select');
  const grid = panel.querySelector('.blocks');
  const names = ['Ready', 'Priming', 'Underrun'];
  let step = 10;
  function inspect() {
    const [,k,l,r,start,end,peak] = trace[menu.selectedIndex*20+step];
    grid.querySelectorAll('button').forEach((b,i) => b.setAttribute('aria-pressed',i===step));
    panel.querySelector('[role=status]').textContent =
      `Step ${k} · Cell ${(+k+6)%8} · Left ${names[l]} (${start} → ${end}) · Right ${names[r]} (peak ${peak})`;
    panel.querySelector('.cause').textContent = menu.selectedIndex===2
      ? 'A reader blocks the left write at 8. The right source skips 11. Compare the surviving values at 10 and 13.'
      : menu.selectedIndex ? 'The first two blocks are silent while the lanes fill. Lead adds 64 frames (1.33 ms).'
      : 'Every write reaches the sink in the same step.';
  }
  function draw() {
    grid.replaceChildren();
    for (const [mode,k,l,r] of trace) {
      if (+mode !== menu.selectedIndex) continue;
      const b = document.createElement('button');
      b.innerHTML = `${k}<span data-code="${l}">L</span><span data-code="${r}">R</span>`;
      b.setAttribute('aria-label',`Step ${k}, left ${names[l]}, right ${names[r]}`);
      b.onclick = () => {step=+k; inspect();};
      grid.append(b);
    }
    inspect();
  }
  menu.onchange = draw;
  draw();
})
