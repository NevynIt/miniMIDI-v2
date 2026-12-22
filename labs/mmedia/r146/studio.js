export function travelDesk(panel) {
  const box = document.createElement("section");
  box.className = "travel146";
  box.setAttribute("aria-label", "Studio146 travel setup");
  box.innerHTML = `
    <div class="tag">R146 &nbsp; / &nbsp; Studio on RP2040-PiZero</div>
    <h2>One USB cable for keys and stereo sound</h2>
    <p>Connect the Waveshare’s native J1 to the Linux Pi’s USB hub. Send MIDI to port A. Capture the Waveshare’s stereo USB input at 48 kHz on Linux and route it to the external sound card. The built-in instrument works without microSD.</p>
    <div class="travelGrid">
      <div>
        <h3>Play the card</h3>
        <p>Open START.HTM on the Studio drive and connect. Under PiZero, check the card and load Loop. Send notes on B. Leave sharing off during a performance.</p>
        <p>For APC Key 25 mk2, send <code>apc bridge</code> over serial. Route keys to A, panel to B and B back to the panel. Tap Shift, then top pad 6 for drums or top pad 1 for keys. Shift + Stop silences both. Release both, then press Play once to rearm.</p>
        <details><summary>What passed on the board?</summary>
          <p>Native USB replay returned 55 distinct lamp addresses. The capture included keys, sustain and drums, then silence after Panic. We matched all 3,840 flash sectors. The empty PIO host started. A physical APC, Linux Zero 2 W and external sound card remain untested together.</p>
          <p>In duplex tests with simultaneous reads from both volumes, Loop had no refill or buffer fault. Both 10-page Dense trials needed 161 refills and had one playback underrun each. No DSP deadline was missed. Peak DSP time was 1.209 ms against a 1.333 ms block.</p>
        </details>
      </div>
      <div class="travelBudget">
        <h3>What fits in RAM?</h3>
        <p>Studio starts with 38,952 bytes free. The linked firmware saves 60,400 static bytes over Play139. Try a configuration before loading.</p>
        <label>2 KiB pages <input type="range" min="4" max="18" value="10" id="r146pages"></label>
        <label>Voice limit <input type="range" min="1" max="8" value="4" id="r146voices"></label>
        <label>Board role <select id="r146role"><option>Local</option><option>Base</option><option>Follower</option></select></label>
        <label><input type="checkbox" id="r146host"> PIO host for J2</label>
        <output role="status"></output>
        <small>Estimate for a fresh load, including the 4 KiB reserve. A second preset or fragmented memory can prevent a change. Both bus roles passed pinless PIO and DMA checks. Peer negotiation was simulated. External clocks and wiring remain unverified.</small>
      </div>
    </div>`;
  panel.prepend(box);
  const pages = box.querySelector("#r146pages");
  const voices = box.querySelector("#r146voices");
  const role = box.querySelector("#r146role");
  const host = box.querySelector("#r146host");
  const refresh = () => {
    const spare =
      38952 -
      8992 -
      2048 * pages.value -
      72 * voices.value -
      (role.selectedIndex ? 14344 : 0) -
      4096;
    const message =
      host.checked && role.selectedIndex
        ? "PIO conflict. Use local mode for J2, or restart with J2 off."
        : spare < 0
          ? `Over budget by ${(-spare).toLocaleString("en-US")} B. Reduce pages or release the role.`
          : `${spare.toLocaleString("en-US")} B above reserve.`;
    box.querySelector("output").textContent =
      `${pages.value} pages · ${voices.value} voices · ${message}`;
  };
  box.oninput = refresh;
  refresh();
  return box;
}
