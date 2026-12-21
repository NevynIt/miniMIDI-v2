// Fixed overlays are independent of page actions. They never emit MIDI.
(() => {
  const keys = [..."ABCDE123FGHIJ456KLMNO789PQRST", "ESC", "0", "DEL", ..."UVWXYZ", "Space", "OK"];
  const position = n => (4 - (n >> 3)) * 8 + n % 8;
  const coordinate = n => "ABCDEFGH"[n % 8] + (5 - (n >> 3));
  globalThis.apcPrinting = {
    coordinate, letter: n => keys[position(n)], note: key => position(keys.indexOf(key)),
    mount(device, labels, print) {
      const root = device.shadowRoot, pads = [...root.querySelectorAll(".pad")];
      const style = document.createElement("style");
      style.textContent = [
        ':host([data-bare]) .key .legend,:host([data-bare]) .track .cap::after{display:none!important}',
        ':host([data-bare]) .key::after{display:none!important}',
        ':host([data-bare]) .knob .legend{visibility:hidden}',
        ':host([data-print]:not([data-reading])) .pad::before{content:attr(data-print);position:absolute;inset:0;display:grid;place-items:center;pointer-events:none;z-index:5;font:700 1.38cqw/1 Arial;text-transform:none;letter-spacing:0;color:#141822;text-shadow:0 1px 3px #fff,0 0 2px #fff}',
        ':host([data-print]:not([data-bare]):not([data-reading])) .pad::before{inset:7% auto auto 7%;border-radius:3px;padding:.13cqw .22cqw;font-size:.81cqw;color:white;background:#202927e0;text-shadow:none}',
        ':host([data-print]:not([data-bare])) .pad .caption{transform:translateY(8%)}',
        '@container(max-width:739px){:host([data-print]:not([data-reading])) .pad::before{font-size:2.55cqw}:host([data-print]:not([data-bare]):not([data-reading])) .pad::before{font-size:1.55cqw}}'
      ].join("");
      root.append(style);
      function render() {
        device.toggleAttribute("data-bare", !labels.checked);
        device.toggleAttribute("data-print", !!print.value);
        pads.forEach((pad,i) => {
          pad.dataset.print = print.value === "keys" ? keys[i] : coordinate(+pad.dataset.note);
        });
      }
      labels.addEventListener("change", render);
      print.addEventListener("change", render);
      render();
    }
  };
})();
