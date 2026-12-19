"""Generate informational pages only. Never copy a lab tree into the web root."""

import argparse
from html import escape
from pathlib import Path
from string import Template

STATES = {
    "planned": ("Planned · No interactive demo yet", "In programma · Demo non ancora disponibile"),
    "parked": ("Parked · Work paused", "In pausa · Sviluppo sospeso"),
    "retired": ("Retired · Reference only", "Archiviato · Solo per consultazione"),
}

# Lab, state, related workbench, English and Italian scope.
PAGES = {
    "stack-boot": ("Stack Boot", "planned", "probe-hub",
        "How can a stack keep playing if an effect disappears? The plan covers board discovery, resource allocation, recovery and safe firmware updates.",
        "Come continuare a suonare se un effetto scompare? Il progetto prevede il riconoscimento delle schede, l’assegnazione delle risorse, il ripristino e l’aggiornamento sicuro del firmware."),
    "apc-emulator": ("APC Emulator · R09", "planned", "usb-descriptors",
        "A standalone APC Key 25 for any browser page. Keys, 40 pads and knobs will send MIDI while a separate input controls the LEDs. Studio already has its own APC example.",
        "Un APC Key 25 da inserire in qualsiasi pagina web. Tasti, 40 pad e manopole invieranno messaggi MIDI e un ingresso separato controllerà i LED. Studio offre già un esempio con l’APC."),
    "audio-buffers": ("Audio Buffers", "planned", "patchbay",
        "Follow a musical phrase across three boards. This lab will explore buffering, multichannel audio over TDM and the messages that keep the boards in step.",
        "Segui una frase musicale su tre schede. Il laboratorio studierà i buffer, l’audio multicanale via TDM e i messaggi che mantengono le schede sincronizzate."),
    "object-store": ("Object Store", "planned", "lua-runtime",
        "How many samples can play at once from an SD card? This lab will cover flash and SD storage, a common file system and read-only snapshots over USB.",
        "Quanti campioni si possono riprodurre insieme da una scheda SD? Il laboratorio studierà la memoria flash, le schede SD, un file system comune e le copie in sola lettura via USB."),
    "virtual-rig": ("Virtual Rig · R10", "planned", "patchbay",
        "Connect a controller, sequencer and synth in three browser tabs. The plan includes named MIDI ports, editable cables, event tracing and safe reconnection. Each tab will render its own audio.",
        "Collega un controller, un sequencer e un sintetizzatore in tre schede del browser. Sono previsti porte MIDI con nome, cavi modificabili, tracciamento degli eventi e riconnessione sicura. Ogni scheda genererà il proprio audio."),
    "mmedia": ("mMedia", "planned", "object-store",
        "Browse and organize samples, instruments, songs and effects on your SD card. The planned browser tool will open the read-only drive shared by miniMIDI over USB or a card connected directly to your computer.",
        "Esplora e organizza campioni, strumenti, brani ed effetti sulla scheda SD. Lo strumento in programma permetterà di aprire nel browser sia l’unità in sola lettura condivisa da miniMIDI via USB sia la scheda collegata direttamente al computer."),
    "config-compiler": ("Config Compiler", "parked", "lua-runtime",
        "This proposal turns configuration text into linked binary packages with references, alignment and embedded Lua expressions. Explore binary packing in Lua Runtime.",
        "La proposta trasforma il testo di configurazione in pacchetti binari collegati, con riferimenti, allineamento ed espressioni Lua. Esplora la codifica binaria in Lua Runtime."),
    "parser-engine": ("Parser Engine", "parked", "config-compiler",
        "The original design brings grammars, regular expressions and syntax trees together to read configuration files. Config Compiler describes the next step.",
        "Il progetto originale combina grammatiche, espressioni regolari e alberi sintattici per leggere i file di configurazione. Config Compiler descrive il passaggio successivo."),
    "synth-engine": ("Synth Engine", "retired", "dsp-vm",
        "Synth Engine preserves the original instrument and oscillator designs. Instrument development now continues in DSP-VM.",
        "Synth Engine conserva i progetti originali di strumenti e oscillatori. Lo sviluppo degli strumenti continua in DSP-VM."),
    "fixed-point": ("Fixed Point", "retired", "dsp-vm",
        "The fixed-point arithmetic and precision studies remain available for reference. Visit DSP-VM for the current instrument and effect processors.",
        "Gli studi sulla precisione e sull’aritmetica in virgola fissa restano consultabili. In DSP-VM trovi i processori attuali per strumenti ed effetti."),
    "diagnostics": ("Diagnostics", "retired", "probe-hub",
        "The logging and diagnostic channel designs are preserved here for reference. Probe Hub now covers diagnostics and UART verification.",
        "I progetti per i registri degli eventi e i canali diagnostici restano consultabili. Probe Hub si occupa ora della diagnostica e della verifica UART."),
}

RELATED = {
    "object-store": "Object Store",
    "probe-hub": "Probe Hub", "usb-descriptors": "Studio", "patchbay": "Patchbay",
    "lua-runtime": "Lua Runtime", "config-compiler": "Config Compiler", "dsp-vm": "DSP-VM",
}


def generate(root, public):
    template = Template(Path(__file__).with_name("landing.html").read_text())
    for name, (title, state, related, en, it) in PAGES.items():
        dest = root / name
        if dest.exists():
            raise FileExistsError(f"Refusing to overwrite {dest}")
        dest.mkdir(parents=True)
        label, label_it = STATES[state]
        target = "studio" if public and related == "usb-descriptors" else related
        page = template.substitute(
            title=escape(title.split(" · ")[0] if public else title), state=state, label=label, label_it=label_it,
            en=escape(en), it=escape(it), target=target, related=RELATED[related],
            brief=f"https://github.com/NevynIt/miniMIDI-v2/blob/main/labs/{name}/BRIEF.md",
        )
        (dest / "index.html").write_text(page)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--public", action="store_true", help="Link to the Pages version of Studio")
    args = parser.parse_args()
    generate(args.root, args.public)
