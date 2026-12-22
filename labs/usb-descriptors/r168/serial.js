// Feed the unmodified Web Serial reader fragmented responses and unsolicited log lines.
(status) => {
  const x = crossingEndpoint(JSON.parse(document.getElementById("x1-assets").textContent));
  window.wire = { frames: 0, max: 0, bytes: 0, legacy: false };
  navigator.serial.requestPort = async () => {
    let controller;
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
          const line = new TextDecoder().decode(bytes);
          if (!/^@[^\n]+\n$/.test(line) || bytes.length > 768) throw Error("Wire framing");
          wire.frames++;
          wire.max = Math.max(wire.max, bytes.length);
          let reply = "OK";
          if (line === "@status\n") reply = JSON.stringify({ ...status, sim: false, mhz: 125 });
          else if (line.startsWith("@x1 ")) {
            reply = wire.legacy ? "ERR" : JSON.stringify(x.dispatch(JSON.parse(line.slice(4))));
            x.render(48);
          }
          const data = new TextEncoder().encode("log\r\n\x1e" + reply + "\r\n");
          wire.bytes += data.length;
          controller.enqueue(data.slice(0, 8));
          controller.enqueue(data.slice(8));
        },
      }),
    };
  };
};
