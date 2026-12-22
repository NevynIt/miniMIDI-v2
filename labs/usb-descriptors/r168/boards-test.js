(kind) => {
  const data = Uint8Array.from(
    atob(JSON.parse(document.getElementById("x1-assets").textContent).project),
    (c) => c.charCodeAt(0),
  );
  const encode = (s) => new TextEncoder().encode(s);
  window.sent = [];
  navigator.serial.requestPort = async () => {
    let controller;
    const frame = (s) => controller.enqueue(encode(s + "\r\n"));
    const chunk = (pos, num) => {
      controller.enqueue(new Uint8Array(new Uint32Array([pos, num]).buffer));
      if (num) controller.enqueue(data.subarray(pos, pos + num));
    };
    return {
      async open() {},
      async close() {},
      async setSignals() {},
      readable: new ReadableStream({
        start(c) {
          controller = c;
        },
      }),
      writable: new WritableStream({
        write(bytes) {
          const cmd = new TextDecoder().decode(bytes).trim();
          sent.push(cmd);
          if (cmd === "id")
            return frame(
              kind === 165
                ? "R165 active=0 boot=0 enabled=0 slots=0001"
                : "WeAct-RP2350B 0000000000000000 Crossing v1",
            );
          if (cmd === "state") return frame("WeAct-RP2350B MMP2 frame=0 enabled=0 pc=0 held=0 slots=0001");
          if (cmd.startsWith("get 0 ")) {
            const off = Number(cmd.split(" ")[2]);
            return frame(
              Array.from(data.subarray(off, off + 48), (n) => n.toString(16).padStart(2, "0")).join(""),
            );
          }
          if (cmd === "save") {
            controller.enqueue(encode("MM1"));
            controller.enqueue(encode("66\n"));
            for (let i = 1024; i < data.length; i += 512) chunk(i, Math.min(512, data.length - i));
            chunk(0, 1024);
            chunk(data.length, 0);
            return frame("saved");
          }
          frame(kind === 165 ? "ok" : "ready");
        },
      }),
    };
  };
};
