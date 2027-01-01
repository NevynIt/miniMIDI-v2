"""Find the Git commit time of each directory entry's source page."""

from datetime import datetime, timezone
from pathlib import Path
import re
import subprocess
from urllib.parse import unquote, urlsplit

REPO = Path(__file__).resolve().parents[2]

# Published routes whose source names differ from the URL.
ALIASES = {
    "afterglow/": "labs/usb-descriptors/web/index.html",
    "apc-emulator/live/APC-Live.html": "labs/apc-emulator/web/live/index.html",
    "atlas.html": "docs/firmware-atlas.html",
    "audio-buffers/tape.html": "labs/audio-buffers/r15/results/tape.html",
    "dsp-vm/comparison.html": "labs/dsp-vm/r16/Comparison.src.html",
    "dsp-vm/spread.html": "labs/dsp-vm/spread/Spread.src.html",
    "dsp-vm/sweep.html": "labs/dsp-vm/r05/Sweep.src.html",
    "dsp-vm/undertow.html": "labs/dsp-vm/r27/page.py",
    "dsp-vm/voices.html": "labs/dsp-vm/r33/Voices.src.html",
    "dsp-vm/tracks.html": "labs/dsp-vm/r194/index.html",
    "firmware-architecture/": "firmware/architecture/explorer.html",
    "patchbay/Patchbay.html": "labs/patchbay/web/index.html",
    "object-store/": "docs/showcase/demos/object-store/index.html",
    "probe-hub/bench-map.html": "labs/probe-hub/docs/bench-map.html",
    "probe-hub/wiring.html": "labs/probe-hub/docs/bench-map.html",
    "probe-hub/wiring-explorer.html": "labs/probe-hub/tools/wiring.py",
    "sequencer/Glasshouse.html": "labs/sequencer/r04/index.html",
    "sequencer/after-you.html": "labs/sequencer/r125/index.html",
    "sequencer/night-train.html": "labs/sequencer/tools/board.py",
    "sequencer/rehearsal.html": "labs/sequencer/r106/index.html",
    "sequencer/tape.html": "labs/sequencer/r141/index.html",
    "sequencer/circuit.html": "labs/sequencer/r192/index.html",
    "sequencer/jump.html": "labs/sequencer/r04/index.html",
    "sequencer/miniMIDI-sequencer.html": "labs/sequencer/web/index.html",
    "sequencer/night8.html": "labs/sequencer/r47/index.html",
    "sequencer/memory.html": "labs/sequencer/r92/index.html",
    "stack-boot/": "labs/stack-boot/r28/web/index.html",
    "usb-descriptors/drive/": "labs/usb-descriptors/pico-drive/example/start.html",
    "usb-descriptors/duet/": "labs/usb-descriptors/engine/duet/start.html",
    "usb-descriptors/duet/guide.html": "labs/usb-descriptors/usb-host/cheatsheet.html",
    "usb-descriptors/pocket/": "labs/usb-descriptors/demo/start.html",
    "usb-descriptors/role/": "labs/usb-descriptors/r50/start.html",
    "usb-descriptors/comm/": "labs/usb-descriptors/r209/trace.html",
    "usb-descriptors/q03/": "labs/usb-descriptors/r276/trace.html",
    "usb-descriptors/q04/": "labs/usb-descriptors/r277/trace.html",
    "virtual-rig/r199/": "labs/virtual-rig/r199/build.py",
    "virtual-rig/r199/patch.html": "labs/virtual-rig/r199/patch.js",
    "virtual-rig/Stack.html": "labs/virtual-rig/r21/page.html",
    "virtual-rig/Rehearsal.html": "labs/virtual-rig/r48/index.html",
    "virtual-rig/Patch-views.html": "labs/virtual-rig/r89/index.html",
}
SEQUENCER_ROUNDS = {"clock": 206, "edit": 262, "keep": 244, "player": 243, "sram": 232,
                    "timed": 242, "transport": 228}

# Short descriptions for generated pages and views that share one HTML source.
DESCRIPTIONS = {
    "configurator/hardware-design/board.html": "Control MIDI and monitor audio on a compatible Waveshare RP2350-USB-C board over Web Serial.",
    "configurator/hardware-design/controllers/": "Play a browser MIDI controller and route its notes into the wizard rack.",
    "configurator/hardware-design/webtracks/": "Sequence browser instruments and drums with the synthetic starter pack or a local Pack.",
    "configurator/": "Choose boards, assign roles and inspect a design.",
    "configurator/hardware-design/": "Compare boards and components and open an editable hardware design.",
    "configurator/hardware-design/shop.html": "Browse the illustrated gallery of all 50 builds and filter by board, musical goal or price.",
    "configurator/hardware-design/bench.html": "Explore 50 breadboard builds, with wiring diagrams and portable projects.",
    "sequencer/circuit.html": "Open a local Circuit Tracks session or Pack in the browser.",
    "apc-emulator/set.html": "Play the sampled APC set and browse its songs on a virtual card.",
    "atlas.html": "Explore the firmware modules, their interfaces and the relationships between them.",
    "dsp-vm/capacity.html": "See how instruments and effects share the available processing and audio buses.",
    "dsp-vm/native.html": "Explore how a native instrument is loaded and allocated in a 64-page SRAM pool.",
    "dsp-vm/sampler.html": "Play sampled instruments in WebAssembly and compare SoundFont and Decent Sampler voices.",
    "dsp-vm/tide.html": "Play Glass Tide and hear how its FM instrument responds to changes in harmony.",
    "probe-hub/": "Inspect probe connections, board signals and diagnostic snapshots from the bench.",
    "sequencer/night-train.html": "Play the eight-track Night Train arrangement and edit its beat as it runs.",
    "stack-boot/r217.html": "Inspect how Stack Boot discovers peers and builds a picture of the hardware stack.",
    "usb-descriptors/": "Compare miniMIDI USB profiles and explore the Studio, Solo and recording demos.",
    "usb-descriptors/drive/": "Explore a Pico presenting a small drive to the computer over USB.",
    "./#firmware": "Download ready-to-flash UF2 demos for the original Pico and Pico 2.",
    "afterglow/": "Replay the Afterglow concert and follow its changes on the timeline.",
    "apc-emulator/live/#brightness": "Compare the brightness levels of the APC pad LEDs.",
    "apc-emulator/live/#pads": "Play drums on the APC pad grid in your browser.",
    "apc-emulator/shared/": "Inspect the controller surface intended to be shared across miniMIDI apps.",
    "apc-emulator/standard/": "Build a rack and audition the Standard instrument on the virtual APC.",
    "apc-emulator/standard/planner.html": "Plan how a rack fits on the available boards and inspect the resulting allocation.",
    "apc-emulator/standard/usb/?mode=web": "Play APC Live on screen or connect an APC Key 25 mk2 through Web MIDI.",
    "apc-emulator/xy/": "Move the XY controls and inspect their effect on the virtual APC surface.",
    "audio-buffers/": "Compare how audio frames and messages move between boards in the Switchback demo.",
    "contracts/": "Browse the miniMIDI interfaces, with examples and playable design experiments.",
    "contracts/D04R/player.html": "Try reusable processors in the callable-library contract’s browser player.",
    "contracts/V02/": "Explore how eight voices share one processing kernel while keeping separate state.",
    "cpp/": "Read the C++ library guide and run the starter examples in your browser.",
    "cpp/demo/": "Play the C++ library demo and inspect its signal path in the browser.",
    "dsp-vm/": "Build and audition DSP patches, instruments and effects in a browser workbench.",
    "dsp-vm/starter.html": "Play Soft Keys and explore the controls on a small starter instrument.",
    "dsp-vm/streaming.html": "Explore how sampled instruments can read from SD while using a limited amount of RAM.",
    "dsp-vm/tracks.html": "Audition Circuit Tracks project sounds with the DSP-VM patch renderer.",
    "lua-runtime/tide/": "Hear a Lua duet and explore how the script shapes the performance.",
    "mmedia/#compare": "Compare the sound of two instruments from your own SoundFonts.",
    "mmedia/#r90": "Explore the Circuit library in mMedia.",
    "mmedia/assets/media241.html": "Inspect the programs, samples and other items in a media library.",
    "object-store/": "Explore SD-backed streams, saving and recovery in the browser.",
    "object-store/#restore": "Walk through restoring a saved object from a snapshot.",
    "object-store/#saves": "See what the storage system retains when it saves or snapshots the current state.",
    "object-store/#studio": "Explore how Studio can be served over USB from external storage.",
    "patchbay/r75/": "Hold a note on two sources, reroute one over TDM and release the sources separately.",
    "patchbay/r77/": "Reproduce a missing note-off in the simulator and see how the patch clears held notes.",
    "patchbay/r87/": "Play a keyboard through the patch and listen as the routing changes.",
    "patchbay/r100/": "Disconnect a cable during a performance and hear what continues playing.",
    "patchbay/r117/": "Play a four-part group and see how each part is routed through the mix.",
    "patchbay/r130/": "Solo the reflected audio to hear what the patch sends to its effects.",
    "probe-hub/wiring.html": "Inspect the reference wiring for the earlier three-board rig.",
    "probe-hub/wiring-explorer.html": "Follow cables, ports and signal paths in the Wired R9 rig.",
    "sequencer/": "Edit a score, control playback and open the Sequencer performance demos.",
    "sequencer/Afterimage-AB.html": "Compare the Glass and Felt versions of the Afterimage performance.",
    "sequencer/memory.html": "Capture recent MIDI events and bring a phrase back into the sequence.",
    "sequencer/miniMIDI-sequencer.html": "Open the self-contained score editor and player in a single HTML file.",
    "sequencer/night8.html": "Play Night 8 and compare what happens when recording starts at different points.",
    "sequencer/r83.html": "Inspect the timing of Night 8 and locate the first late audio block.",
    "stack-boot/": "Explore how modules are allocated during startup and how the stack recovers when one drops out.",
    "stack-boot/r281.html": "Replay the process of loading Charlie from RAM and inspect each step.",
    "studio/First-Light.html": "Follow the First Light performance in a self-contained Studio page.",
    "usb-descriptors/#concert": "Replay the multi-board Afterglow performance from the USB workbench.",
    "usb-descriptors/#hub": "Explore how the rig enumerates and routes connected devices through a USB hub.",
    "usb-descriptors/#roles": "Compare how miniMIDI boards act as USB hosts or devices in different setups.",
    "usb-descriptors/#sessions": "See how a USB session handles a disconnect and reconnect.",
    "usb-descriptors/#solo": "Explore the Studio and Solo USB profiles on a Pico.",
    "usb-descriptors/#timing": "Inspect latency measurements across the USB signal path.",
    "usb-descriptors/#weact": "Explore the Studio build and downloads for the WeAct board.",
    "usb-descriptors/First-Light.html": "Follow the First Light performance from the USB and Studio workbench.",
    "usb-descriptors/comm/": "Inspect the communication lanes used to move signals between the boards.",
    "usb-descriptors/pocket/": "Try the compact Pocket interface for the miniMIDI instrument.",
    "usb-descriptors/q04/": "Inspect how the USB hub behaves under load.",
    "virtual-rig/": "Open a browser-based rig with separate controller, player, mixer and patchbay views.",
    "virtual-rig/Patch-views.html": "Compare views of the same patch in the virtual rig.",
    "virtual-rig/Rehearsal.html": "Follow a frame-by-frame rehearsal of the virtual rig.",
    "virtual-rig/Stack.html": "Rehearse the board stack using a self-contained WebAssembly simulation.",
    "virtual-rig/apc.html": "Play the virtual APC and send its controls to the other rig tabs.",
    "virtual-rig/mixer.html": "Mix the rig’s parts and inspect their levels as they play.",
    "virtual-rig/patchbay.html": "Connect the virtual instruments, effects and audio outputs.",
    "virtual-rig/sequencer.html": "Edit and play the score that drives the virtual rig.",
    "virtual-rig/synth.html": "Play the virtual instruments and send their audio into the rig.",
    "virtual-rig/three/": "Follow the three-tab rehearsal with its sequencer and synth connected in the browser.",
    "virtual-rig/three/sequencer.html": "Play the score for the three-tab virtual rig rehearsal.",
    "virtual-rig/three/synth.html": "Open the synth used by the three-tab virtual rig rehearsal.",
    "webcam/": "View the bench camera to check the display, LEDs and controller pads.",
}


def git(*args):
    return subprocess.check_output(["git", "-C", REPO, *args], text=True)


def source_paths(routes, revision, private):
    tracked = set(git("ls-tree", "-r", "--name-only", revision).splitlines())
    sources = {}
    for route in routes:
        path = unquote(urlsplit(route).path).removeprefix("./")
        if not path and urlsplit(route).fragment == "firmware":
            sources[route] = "labs/README.md"
            continue
        path = path + "index.html" if path.endswith("/") else path
        module, _, relative = path.partition("/")
        lab = "labs/" + {"cpp": "minimidi-cpp", "contracts": "contract-design"}.get(module, module)
        alias = ALIASES.get(route.split("?", 1)[0].split("#", 1)[0])
        candidates = [
            f"{lab}/web/{relative}", f"{lab}/{relative}", f"{lab}/artifacts/{relative}",
            f"docs/showcase/demos/{module}/{relative}",
        ]
        if alias and (not private or module != "object-store"):
            candidates.insert(0, alias)
        if module == "sequencer":
            number = SEQUENCER_ROUNDS.get(relative.split("/")[0])
            if number:
                candidates += [f"{lab}/r{number}/page.html"]
        if module == "virtual-rig" and relative in {"index.html", "apc.html", "mixer.html",
                                                    "patchbay.html", "sequencer.html", "synth.html"}:
            candidates += [f"{lab}/src/shell.html"]
        if module == "circuit-tracks":
            candidates.insert(0, f"labs/usb-descriptors/r198/site/{relative}")
        if module == "configurator":
            candidates.insert(0, f"configurator/web/{relative}")
        if module == "studio":
            artifact = "miniMIDI-Studio.html" if relative == "index.html" else relative
            candidates.insert(0, f"labs/usb-descriptors/artifacts/{artifact}")
        if module == "crossing-1.5" or route.startswith("usb-descriptors/studio/"):
            candidates.append("docs/showcase/demos/crossing-1.5/Studio-1.5.zip")
        if module == "usb-descriptors" and route.startswith("usb-descriptors/circuit/"):
            leaf = relative.removeprefix("circuit/")
            candidates.insert(0, f"{lab}/r198/site/{leaf}")
        round_id = re.search(r"(?:^|[a-z])(?:r)?(\d{2,3})(?:/|\.html$)", relative)
        if round_id:
            folder = f"{lab}/r{round_id.group(1)}"
            candidates += [
                f"{folder}/{Path(relative).name}", f"{folder}/web/{Path(relative).name}",
                f"{folder}/page.html", f"{folder}/index.html", f"{folder}/web/index.html",
            ]
        if module in {"webcam", "config-compiler", "parser-engine", "synth-engine", "fixed-point", "diagnostics"}:
            candidates += ["labs/environment/WEBCAM.md" if module == "webcam" else f"{lab}/BRIEF.md"]
        if module == "mmedia":
            candidates.insert(0, f"{lab}/artifacts/{relative}")
        if module == "audio-buffers":
            candidates.append(f"{lab}/web/index.html")
        if module == "lua-runtime" and relative == "tide/index.html":
            candidates.append(f"{lab}/tide/standalone.html")
        for candidate in candidates:
            if candidate in tracked:
                sources[route] = candidate
                break
    return sources


def commit_times(routes, revision="HEAD", private=False):
    """Use committer timestamps from the chosen revision, never file mtimes."""
    sources = source_paths(routes, revision, private)
    paths = sorted(set(sources.values()))
    if not paths:
        return {}
    log = git("log", "--full-history", "--format=@%ct", "--name-only", revision, "--", *paths)
    stamps = {}
    timestamp = 0
    for line in log.splitlines():
        if line.startswith("@"):
            timestamp = int(line[1:])
        elif line:
            stamps[line] = max(timestamp, stamps.get(line, 0))
    return {route: datetime.fromtimestamp(stamps[path], timezone.utc)
            for route, path in sources.items() if path in stamps}
