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
    "stack-boot": ("Stack Boot", "planned", "audio-buffers",
        "What happens when an effect drops out? In a three-board test, all 24 notes played and the dry signal survived. The reset cut off the remaining echoes.",
        "Cosa succede se un effetto si interrompe? In una prova con tre schede sono state eseguite tutte le 24 note. Il segnale diretto è rimasto intatto, ma il riavvio ha interrotto le ultime ripetizioni dell’eco."),
    "object-store": ("Object Store", "planned", "mmedia",
        "How many streams fit the SD card’s read budget? Replaying the measured timings offline supported eight 16-bit stereo streams at 48 kHz at normal speed and four at double speed. This test measured reads only.",
        "Quanti flussi può sostenere la scheda SD? La simulazione basata sui tempi di lettura misurati ha sostenuto otto flussi stereo a 16 bit e 48 kHz a velocità normale e quattro a velocità doppia. La prova riguarda solo la lettura."),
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
    "probe-hub": "Probe Hub", "audio-buffers": "Switchback", "mmedia": "mMedia",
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
