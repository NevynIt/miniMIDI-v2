// Bind a user-chosen pair of MIDI inputs and a feedback output. The caller
// owns permission, selection and the device lifetime. No probing or SysEx.
(() => {
  "use strict";
  globalThis.bindSurfaceMidi = function ({ access, ports, input, lost }) {
    const keys = access.inputs.get(ports.keybed), panel = access.inputs.get(ports.panel);
    const out = access.outputs.get(ports.feedback);
    if (!keys || !panel || keys === panel || !out) throw Error("Choose two different inputs and a feedback output.");
    let active = true;
    const listen = port => event => {
      if (active) input(port.id, event.data, performance.timeOrigin + event.timeStamp);
    };
    const keyMessage = listen(keys), panelMessage = listen(panel);
    function close() {
      if (!active) return;
      active = false;
      keys.removeEventListener("midimessage", keyMessage);
      panel.removeEventListener("midimessage", panelMessage);
      access.removeEventListener("statechange", check);
    }
    function check() {
      if (active && [keys, panel, out].some(port => port.state === "disconnected")) {
        close();
        lost();
      }
    }
    keys.addEventListener("midimessage", keyMessage);
    panel.addEventListener("midimessage", panelMessage);
    access.addEventListener("statechange", check);
    return { close, feedback(id, bytes) {
      if (!active || id !== out.id) return;
      try { out.send(bytes); }
      catch { close(); queueMicrotask(lost); }
    }};
  };
})();
