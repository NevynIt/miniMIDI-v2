// MIT · Only the offline studio can offer a MIDI output. A permission grant
// lists ports. No output opens until the user chooses the Keys destination.
export function keysOutput(root, stop, report) {
  const find = (id) => root.querySelector("#" + id);
  const menu = find("cardPort"),
    request = find("cardPorts");
  let access,
    port,
    generation = 0,
    timer;
  const held = new Set();

  function silence() {
    clearTimeout(timer);
    if (!port || !held.size) return;
    try {
      port.clear();
      for (const key of held) port.send([0x82, key, 0]);
    } catch {
      report("Output lost. Check held notes on Alpha.");
    }
    held.clear();
  }
  function disconnect() {
    ++generation;
    silence();
    if (port) port.close().catch(() => {});
    port = undefined;
    if (access) access.onstatechange = null;
    access = undefined;
    menu.replaceChildren();
    menu.hidden = true;
    request.disabled = false;
  }
  function gone() {
    disconnect();
    stop();
    report("Output disconnected. Choose the port again before playing.");
  }

  request.onclick = async () => {
    stop();
    disconnect();
    if (!navigator.requestMIDIAccess) {
      report(
        "Web MIDI unavailable. Save the patch and open the local copy below.",
      );
      return;
    }
    const token = generation;
    request.disabled = true;
    try {
      const result = await navigator.requestMIDIAccess({ sysex: false });
      if (token !== generation) return;
      access = result;
      menu.add(new Option("Choose Alpha Keys · cable 2", ""));
      for (const out of access.outputs.values()) {
        if (out.state === "connected")
          menu.add(new Option(out.name || "Unnamed MIDI output", out.id));
      }
      menu.hidden = menu.length === 1;
      access.onstatechange = () => {
        if (port && port.state !== "connected") gone();
      };
      report(
        menu.hidden
          ? "No outputs. Save the patch or try again."
          : "Select the confirmed Keys output. Never choose Panel.",
      );
    } catch {
      if (token === generation)
        report(
          "MIDI permission unavailable. Save the patch and open the local copy below.",
        );
    } finally {
      if (token === generation) request.disabled = false;
    }
  };

  menu.onchange = async () => {
    stop();
    const previous = port;
    port = undefined;
    if (previous) previous.close().catch(() => {});
    const selected = access?.outputs.get(menu.value);
    const token = ++generation;
    if (!selected) return;
    report("Opening the selected output…");
    try {
      await selected.open();
      if (token !== generation) {
        if (menu.value !== selected.id) selected.close().catch(() => {});
        return;
      }
      if (selected.state !== "connected") return gone();
      port = selected;
      report(
        "Output selected. Play sends two envelope controls and six notes.",
      );
    } catch {
      if (token === generation) gone();
    }
  };

  // Keep the horizon to one attack group. Queue its releases immediately
  // so an inactive tab cannot accidentally sustain the chord. Stop also
  // flushes pending releases and sends only the keys this page still owns.
  function play(events) {
    if (!port) throw Error("Choose Alpha Keys first.");
    const start = performance.now();
    function group() {
      if (!port || !events.length) return;
      const at = events[0][0];
      held.clear();
      const now = performance.now();
      try {
        while (events.length) {
          const [ms, status, n, v] = events[0];
          if (ms !== at && status !== 0x82) break;
          events.shift();
          port.send([status, n, v], now + ms - at);
          if (status === 0x92) held.add(n);
        }
        // Once the last off has been sent, forget these keys. A later Stop
        // should not send unrelated Note Offs after a completed gesture.
        timer = setTimeout(() => {
          held.clear();
          if (events.length) {
            const delay = start + events[0][0] - performance.now();
            if (delay < -80) {
              stop();
              report("MIDI timing interrupted. Play again in the foreground.");
              return;
            }
            timer = setTimeout(group, Math.max(0, delay));
          }
        }, 70);
      } catch {
        gone();
      }
    }
    group();
  }
  return { play, silence, disconnect };
}
