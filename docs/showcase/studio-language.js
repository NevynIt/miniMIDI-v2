// The published Studio is a self-contained snapshot of the Pico UI. Translate
// presentation only. Leave its source editors, terminal and protocol untouched.
(() => {
  const it = /* ITALIAN_CATALOG */ {};
  const label = s => Object.hasOwn(it, s) ? it[s] : s;
  const preference = 'miniMIDI.gallery.language';
  const selector = document.querySelector('#studio-language');
  const url = new URL(location.href);
  const requested = url.searchParams.get('lang');
  let language = navigator.language.split('-')[0];
  try { language = localStorage.getItem(preference) || language; } catch {}
  if (['en', 'it'].includes(requested)) language = requested;

  // Units and short phrases in the status lines are interleaved with live
  // counters, program names and port identifiers. Never translate command data.
  function part(s) {
    if (Object.hasOwn(it, s)) return it[s];
    if (!/[a-z]/i.test(s)) return s;
    return s
      .replace(/^Studio recording · (.+)\. Preview only\. Current edits stay in place\.$/, 'Registrazione di Studio · $1. Solo anteprima. Le modifiche restano invariate.')
      .replace(/^(\d+) cues played on the sequencer clock$/, '$1 automazioni eseguite dal sequencer')
      .replace(/^last setup peaked at (\d+) B$/, 'picco dell’ultima configurazione $1 B')
      .replace(/^0 B live$/, '0 B in uso')
      .replace(/^Scene ([ABC])$/, 'Scena $1')
      .replace(/^Filter (\d+)/, 'Filtro $1')
      .replace(/^Colour (\d+)/, 'Timbro $1')
      .replace(/^Bar (\d+)/, 'Battuta $1')
      .replace(/^Step (\d+)/, 'Passo $1')
      .replace(/^Track (\d+)/, 'Traccia $1')
      .replace(/^Take (\d+)/, 'Ripresa $1')
      .replace(/^Pass (\d+)/, 'Giro $1')
      .replace(/^Muted (\d+)/, 'Muto $1')
      .replace(/^(Keys [AB]|Minor|Major|Depth|Level|Tone|Ratio)\b/, label)
      .replace(/^(.*) assembly$/, (_, name) => 'Assembly · ' + label(name))
      .replace(/^(.*) (level|pan)$/, (_, name, param) => (param === 'level' ? 'Livello ' : 'Pan ') + label(name))
      .replace(/^FX ([XY]) mode$/, 'Modalità FX $1')
      .replace(/^FX ([XY]) amount$/, 'Intensità FX $1')
      .replace(/^Mute (.+)$/, (_, name) => 'Silenzia ' + label(name))
      .replace(/^(.+) step (\d+)$/, (_, name, step) => label(name) + ', passo ' + step)
      .replace(/^(Kick|Clap|Hats|Rim|Bass|Pluck|Pad|Lead) ([ABC])$/, (_, name, pattern) => label(name) + ' ' + pattern)
      .replace(/^Captured on (.+)$/, (_, name) => 'Registrato su ' + label(name))
      .replace(/^Recording (.+)$/, (_, name) => 'Registrazione su ' + label(name))
      .replace(/^Arp (.+)$/, (_, name) => 'Arp ' + label(name))
      .replace(/^Compiled /, 'Compilato ')
      .replace(/^Sent /, 'Inviato ')
      .replace(/^Ready for /, 'Pronto per ')
      .replace(/^Engine faults /, 'Errori del motore ')
      .replace(/^Worst block /, 'Blocco peggiore ')
      .replace(/^Program (\d+)/, 'Programma $1')
      .replace(/^(Echo|Reverb|Low-pass) (\d+)$/, (_, mode, amount) => label(mode) + ' ' + amount)
      .replace(/^Audio input (\d+)$/, 'Ingresso audio $1')
      .replace(/^Audio output (\d+)$/, 'Uscita audio $1')
      .replace(/^(\d+) external MIDI inputs$/, 'Ingressi MIDI esterni: $1')
      .replace(/^select a keyboard$/, 'scegli una tastiera')
      .replace(/^(\d+) B Lua heap$/, '$1 B di memoria Lua')
      .replace(/ ASCII bytes$/, ' byte ASCII')
      .replace(/ MIDI drops$/, ' messaggi MIDI persi')
      .replace(/ sequencer overflows$/, ' overflow del sequencer')
      .replace(/ (?:route|routing) errors$/, ' errori di collegamento')
      .replace(/ audio faults$/, ' errori audio')
      .replace(/ audio gaps$/, ' interruzioni audio')
      .replace(/ buffer errors$/, ' errori di buffer')
      .replace(/ late transfers$/, ' trasferimenti in ritardo')
      .replace(/ missed$/, ' scadenze mancate')
      .replace(/ blocks$/, ' blocchi')
      .replace(/ messages$/, ' messaggi')
      .replace(/ cables$/, ' cavi')
      .replace(/ events$/, ' eventi')
      .replace(/ voices$/, ' voci')
      .replace(/ voice$/, ' voce');
  }

  function translate(s) {
    if (Object.hasOwn(it, s)) return it[s];
    if (!/[a-z]/i.test(s)) return s;
    const limits = ' Fixed16 · 2048 bytes · 256 instructions · 24 labels maximum. The board validates each installation.';
    if (s.endsWith(limits)) {
      const help = s.slice(0, -limits.length);
      const notes = help.match(/^Use (\.shared notes b\d \d+),/);
      return (notes ? 'Usa ' + notes[1] + ', gli hook attack e release, un’uscita mono e fino a 128 campioni privati. In sample usa una sequenza lineare con gruppi native, write 0, x e ret.' : label(help))
        + ' Fixed16 · 2048 byte · 256 istruzioni · massimo 24 etichette. La scheda verifica ogni installazione.';
    }
    const draft = ' Select Load draft to edit.';
    if (s.endsWith(draft)) return label(s.slice(0, -draft.length)) + ' Seleziona «Carica bozza» per modificare.';
    if (s.startsWith('Track 1 scene · ')) {
      return s.split(' / ').map(segment => segment.split(' · ').map(part).join(' · ')).join(' / ')
        .replace('MIDI A, B masks', 'Maschere MIDI A, B');
    }
    if (s.startsWith('Enabling this shortcut')) return s.replace(
      'Enabling this shortcut sends Keys A to Rec + MIDI FX, then to ',
      'Questa scorciatoia invia Tasti A a Rec + MIDI FX, poi a ');
    if (s.startsWith('Saved ')) return s.replace(/^Saved /, 'Salvato ').replace(/ bytes$/, ' byte');
    if (s.startsWith('Loaded ')) return s.replace(/^Loaded /, 'Caricato ')
      .replace(/in simulation$/, 'nel simulatore').replace(/read back from Pico$/, 'riletto dal Pico');
    if (s.startsWith('Installing in ')) return s.replace(/^Installing in /, 'Installazione su ');
    if (s.endsWith(' B exceeds the 2048 B slot limit.')) return s.replace(' B exceeds the 2048 B slot limit.', ' B superano il limite di 2048 B dello slot.');
    if (s.startsWith('Upload failed')) return s.replace(/^Upload failed/, 'Caricamento non riuscito');
    if (s.startsWith('Wrong audio ports for ')) return s.replace('Wrong audio ports for ', 'Porte audio errate per ')
      .replace('See What can I change?', 'Vedi «Cosa posso modificare?».');
    if (s.startsWith('Pico rejected ')) return s.replace('Pico rejected ', 'Comando rifiutato dal Pico: ');
    if (s.startsWith('No Pico reply')) return s.replace('No Pico reply', 'Il Pico non risponde');
    return s.split(' · ').map(segment => Object.hasOwn(it, segment) ? it[segment] :
      segment.split(' → ').map(route => Object.hasOwn(it, route) ? it[route] :
        route.split(' + ').map(part).join(' + ')).join(' → ')).join(' · ');
  }

  // The desk refreshes status and replaces controls while audio runs. Change
  // text nodes in place so a switch preserves focus, held notes and drafts.
  const originals = new WeakMap();
  const attrs = ['title', 'aria-label'];
  function localize(node, attr = '') {
    const raw = attr ? node.getAttribute(attr) : node.data;
    if (!raw || !/[a-z]/i.test(raw)) return;
    const english = raw.trim().replace(/\s+/g, ' ');
    const translated = translate(english);
    if (translated === english) return;
    const value = raw.replace(raw.trim(), () => translated);
    if (!originals.has(node)) originals.set(node, {});
    originals.get(node)[attr] = [raw, value];
    if (attr) node.setAttribute(attr, value);
    else node.data = value;
  }
  function visit(node) {
    if (node.nodeType === Node.TEXT_NODE) {
      localize(node);
    } else if (node.nodeType === Node.ELEMENT_NODE) {
      if (node.matches('script,style,svg,code,#studio-language,#svPrograms,[translate=no]')) return;
      if (node.matches('pre') && node.textContent.trim() !== 'Play Tide or send a command here.') return;
      for (const attr of attrs) if (node.hasAttribute(attr)) localize(node, attr);
      if (!node.matches('textarea,input')) node.childNodes.forEach(visit);
    }
  }
  function restore(node) {
    const entries = originals.get(node);
    if (entries) {
      for (const [attr, [raw, value]] of Object.entries(entries)) {
        if (!attr) {
          if (node.data === value) node.data = raw;
        } else if (node.getAttribute(attr) === value) node.setAttribute(attr, raw);
      }
      originals.delete(node);
    }
    node.childNodes.forEach(restore);
  }
  // The USB snapshot marks these controls as English. The gallery has its own translations.
  const sound = document.querySelector('#deck .mm-audition');
  sound?.removeAttribute('translate');
  sound?.removeAttribute('lang');
  const roots = document.querySelectorAll('#deck,body > .view');
  const observer = new MutationObserver(records => {
    observer.disconnect();
    for (const rec of records) {
      if (!rec.target.isConnected || rec.target.closest('pre,textarea,code,script,style,svg,#studio-language,[translate=no]')) continue;
      if (rec.type === 'attributes') localize(rec.target, rec.attributeName);
      else rec.addedNodes.forEach(visit);
    }
    observe();
  });
  function observe() {
    for (const root of roots) observer.observe(root, {subtree:true, childList:true, attributeFilter:attrs});
  }
  function apply(lang, explicit) {
    language = lang === 'it' ? 'it' : 'en';
    document.documentElement.lang = language;
    selector.value = language;
    selector.setAttribute('aria-label', language === 'it' ? 'Lingua' : 'Language');
    if (explicit) {
      try { localStorage.setItem(preference, language); } catch {}
    }
    observer.disconnect();
    if (language === 'it') {
      roots.forEach(visit);
      observe();
    } else roots.forEach(restore);
  }
  window.studioConfirm = message => window.confirm(language === 'it' ? translate(message) : message);
  selector.onchange = () => {
    apply(selector.value, true);
    const current = new URL(location.href);
    current.searchParams.set('lang', language);
    if (location.protocol !== 'file:') history.replaceState(history.state, '', current);
  };
  apply(language, ['en','it'].includes(requested));
})();
