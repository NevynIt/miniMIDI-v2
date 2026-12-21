// Optional visual layer for the virtual controller. Reads the drawing, never
// the music engine. The device itself remains an unmodified MIDI component.
(() => {
  "use strict";
  globalThis.labelSurface = function (device) {
    const root = device.shadowRoot, find = name => [...root.querySelectorAll(name)];
    const entries = find(".pad, .scene, .track, .knob").map(el => {
      const original = el.getAttribute("aria-label");
      let text = el.querySelector(".legend");
      if (!text) {
        text = document.createElement("span");
        text.className = "caption";
        el.append(text);
      }
      return { el, text, original, label: text.textContent };
    });
    let enabled = true;
    const css = document.createElement("style");
    css.textContent = `
      .caption { position: absolute; inset: 0; z-index: 3; display: grid; place-content: center;
        font: bold 1.08cqw/1.17 Arial, sans-serif; white-space: pre; color: #141622;
        text-transform: none; letter-spacing: 0; }
      .caption.invert { color: #fff; text-shadow: 0 1px 2px #151515, 0 0 3px #111; }
      :host([labeled]) .track::before, :host([labeled]) .track::after { display:none }
      :host([labeled]) .legend { text-transform: none; font-size: 1.04cqw }
      :host([labeled]) .knob .legend { font-size: 1.1cqw }
      :host([labeled]) .scene:not(.stop) .legend { font-weight: bold }
      :host([labeled]) .scene[data-led] .legend { color: #76ffae }
      :host([labeled]) .soft { font-size: 0 }
      :host([labeled]) .soft::after { content: "Pages"; font-size: .99cqw }
      :host([labeled][naming]) .pad .caption { font-size:1.75cqw; font-weight:800 }
      :host([labeled][naming]) .pad.wide .caption { font-size:1.15cqw; font-weight:700 }
      :host([labeled][naming]) .track[data-led] .legend { color:#ff9087 }
      :host([naming]) .pad[data-example] .cap { outline:.28cqw solid white; background:#fff }
      @container (max-width: 739px) {
        .caption { font-size: min(2.12cqw, 13px) }
        :host([labeled][naming]) .pad .caption { font-size:min(4cqw,22px) }
        :host([labeled][naming]) .pad.wide .caption { font-size:min(2.55cqw,14px) }
        :host([labeled]) .legend, :host([labeled]) .soft::after { font-size: min(2.1cqw, 12px) }
        :host([labeled]) .stop .legend::after { content: none }
        :host([labeled]) .knob .legend { font-size: min(1.97cqw, 11px); bottom: 1% }
      }
    `;
    root.append(css);
    const update = (node, value) => { if (node.textContent !== value) node.textContent = value; };
    function draw(view, show = enabled) {
      enabled = show;
      const small = device.clientWidth < 740;
      device.toggleAttribute("labeled", enabled);
      device.toggleAttribute("naming", !!view.files);
      let i = 0, k = 0, t = 0, j = 0;
      for (const { el, text, original, label } of entries) {
        const pad = el.classList.contains("pad");
        const knob = el.classList.contains("knob");
        const control = pad ? view.pads[i++] : knob ? view.knobs[k++] :
          el.classList.contains("track") ? view.tracks[t++] :
          el.classList.contains("stop") ? { label: "Stop" } : { label: view.titles[j++] };
        let caption = control?.label ?? "—";
        const tip = control?.tip ?? (knob && control ? caption + " · " + control.value : caption);
        if (knob && control && !small) caption = tip;
        if (pad) text.classList.toggle("invert", !!control?.color && control.mode !== 0x96);
        if (pad) el.classList.toggle("wide", caption.length > 1);
        update(text, enabled ? caption : label);
        const description = original + " · " + tip;
        if (device.hasAttribute("data-slots") && (pad || el.classList.contains("track"))) continue;
        if (el.title !== tip) el.title = tip;
        if (el.getAttribute("aria-label") !== description) el.setAttribute("aria-label", description);
      }
    }
    return draw;
  };
})();
