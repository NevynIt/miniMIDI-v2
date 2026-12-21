// The same sleeves ship on the Studio drive. This page only prepares commands.
(() => {
  const tips = [
    "First Light · Move Sweep. Listen for the change in tone, pan and echo.",
    "Glass Tide · Take over and play a six-note chord on Keys A.",
    "Night Train · Follow the A, B and Fill changes in Sequencer.",
    "Night Ferry · Watch the routing change every two bars in Patchbay.",
    "Tide · In Lua, change the first root from 50 to 54 and run setup. Track 5 starts on 66.",
    "Afterglow · Mute the kit for one bar. Bring it back on the downbeat.",
  ];
  const covers = sets.map(([name, , color, role], i) => {
    const button = document.createElement("button");
    button.style.background = color;
    button.innerHTML = "<small>0" + (i + 1) + " / " + role + "</small>" + art(i) + name;
    button.onclick = () => {
      for (const other of covers) other.setAttribute("aria-pressed", other === button);
      $("w80-tip").textContent = tips[i];
      music.cover(i);
    };
    $("w80-sets").append(button);
    return button;
  });
  covers[5].click();

  const task = $("w80-task"), port = $("w80-port");
  const hint = {
    status: "Replace the example port with your own. In the kit folder, install pyserial first with python -m pip install pyserial.",
    install: "Use the same UF2. Wait for Verified and Confirmed. UART takes at least 4 minutes for this build.",
    reboot: "Restart Studio and check the same board, slot and generation.",
    bootsel: "Enter the ROM boot drive. Use the board’s USB-C data link to see it.",
    abort: "Cancel on the port that started the transfer. The active slot stays in place.",
  };
  function render() {
    const name = port.value.trim();
    const valid = /^(COM[0-9]+|\/dev\/[a-z0-9._/-]+)$/i.test(name);
    $("w80-cmd").textContent = valid
      ? (name.startsWith("/") ? "python3" : "python") + " upload.py --port " + name + " " + task.value +
        (task.value === "install" ? " miniMIDI-WeAct-Studio.uf2" : "")
      : "Enter a port such as COM6 or /dev/ttyACM0.";
    $("w80-hint").textContent = hint[task.value];
  }
  function choose(uart) {
    $("w80-usb").setAttribute("aria-pressed", !uart);
    $("w80-uart").setAttribute("aria-pressed", uart);
    $("w80-wire").textContent = uart
      ? "3.3 V TTL · 115200 8N1. GP32 TX (H2.24) → RX, GP33 RX (H2.21) ← TX. Share GND. Leave VCC open. Power the board separately."
      : "Stop playback, mute monitoring and disconnect Studio. Use the board’s USB serial port. These examples run in your terminal.";
    port.value = uart ? "COM9" : "COM6";
    render();
  }
  $("w80-usb").onclick = () => choose(false);
  $("w80-uart").onclick = () => choose(true);
  task.onchange = port.oninput = render;
  choose(false);
})();
