// Optional Web Serial transport. Caller must obtain the port with a user gesture.
// One request, one line, no startup commands, polling, MIDI or audio access.
export async function openMusicPort(port, timeout = 1600) {
  let reader,
    writer,
    ended = false,
    closing,
    active = false;
  async function close() {
    if (closing) return closing;
    ended = true;
    closing = (async () => {
      await Promise.allSettled([reader?.cancel(), writer?.abort()]);
      reader?.releaseLock();
      writer?.releaseLock();
      await port.close().catch(() => {});
    })();
    return closing;
  }
  await port.open({ baudRate: 115200, bufferSize: 512, flowControl: "none" });
  try {
    reader = port.readable.getReader();
    writer = port.writable.getWriter();
    await port.setSignals({ dataTerminalReady: true });
  } catch (e) {
    await close();
    throw e;
  }
  async function exchange(tx) {
    if (ended) throw Error("disconnected");
    if (active) throw Error("busy");
    if (typeof tx !== "string" || !/^M1[HIRGQTPCDF](?:[A-F0-9]{2}){4,34}\n$/.test(tx))
      throw Error("musical command only");
    active = true;
    let timer;
    const run = async () => {
      await writer.write(new TextEncoder().encode(tx));
      let line = "";
      for (;;) {
        const { value, done } = await reader.read();
        if (done || ended) throw Error("disconnected");
        for (const byte of value) {
          if (byte === 10) return line + "\n";
          if (byte < 32 || byte > 126 || line.length >= 154) throw Error("invalid serial reply");
          line += String.fromCharCode(byte);
        }
      }
    };
    try {
      return await Promise.race([
        run(),
        new Promise((_, reject) => {
          timer = setTimeout(() => reject(Error("reply timeout")), timeout);
        }),
      ]);
    } catch (error) {
      void close();
      throw error;
    } finally {
      clearTimeout(timer);
      active = false;
    }
  }
  return {
    exchange,
    close,
    get closed() {
      return ended;
    },
  };
}
