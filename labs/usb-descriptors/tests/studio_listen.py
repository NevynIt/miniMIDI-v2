"""Measure both playback devices in Chromium from a local START.HTM, no board required."""

import cmath
import math
import os
import subprocess as sp
import sys
import tempfile
import time
import wave
from array import array
from contextlib import ExitStack
from pathlib import Path

from playwright.sync_api import sync_playwright


def run(site):
    with ExitStack() as stack:
        root = Path(stack.enter_context(tempfile.TemporaryDirectory()))
        socket = root / "native"
        # Run in a private server. Never use a lab microphone or real speakers.
        env = dict(
            os.environ,
            XDG_RUNTIME_DIR=str(root),
            PULSE_SERVER="unix:" + str(socket),
            PULSE_STATE_PATH=str(root / "state"),
        )
        cfg = root / "pulse.pa"
        cfg.write_text(f"""load-module module-native-protocol-unix socket={socket}
load-module module-null-sink sink_name=hdmi sink_properties=device.description=Display_Audio rate=48000
load-module module-null-sink sink_name=pico sink_properties=device.description=miniMIDI_Studio rate=48000
load-module module-null-sink sink_name=pc sink_properties=device.description=Speakers_Realtek rate=48000
load-module module-remap-source master=pico.monitor source_name=line source_properties=device.description=Line_in_miniMIDI_Studio
set-default-sink pc
set-default-source line
""")

        def start(args, **kw):
            p = stack.enter_context(sp.Popen(args, env=env, **kw))
            stack.callback(p.terminate)
            return p

        server = start(
            [
                "pulseaudio",
                "--daemonize=no",
                "--exit-idle-time=-1",
                "--use-pid-file=no",
                "-nF",
                str(cfg),
            ],
            stderr=sp.DEVNULL,
        )
        for _ in range(100):
            if socket.exists():
                break
            assert server.poll() is None
            time.sleep(0.02)
        assert sp.check_output(["pactl", "get-default-sink"], env=env).strip() == b"pc"
        assert sp.check_output(["pactl", "get-default-source"], env=env).strip() == b"line"
        # A different pitch on each wire catches dropped, swapped and summed channels.
        audio = array(
            "h",
            (
                int(8000 * math.sin(math.tau * hz * i / 48000))
                for i in range(48000)
                for hz in (440, 880)
            ),
        ).tobytes()
        tape = root / "music.raw"
        tape.write_bytes(audio * (1 + 30 * 192000 // len(audio)))
        start(
            [
                "pacat",
                "--playback",
                "--device=pico",
                "--rate=48000",
                "--channels=2",
                "--latency-msec=35",
            ],
            stdin=stack.enter_context(tape.open("rb")),
        )
        outputs = {name: root / name for name in ("hdmi", "pc")}
        for name, path in outputs.items():
            start(
                [
                    "parec",
                    "--device=" + name + ".monitor",
                    "--latency-msec=35",
                    "--channels=2",
                    "--rate=48000",
                ],
                stdout=stack.enter_context(path.open("wb")),
            )
        pw = stack.enter_context(sync_playwright())
        browser = pw.chromium.launch(
            channel="chromium",
            env=env,
            args=["--use-fake-ui-for-media-stream"],
            ignore_default_args=["--mute-audio"],
        )
        stack.callback(browser.close)
        page = browser.new_page()
        page.context.set_offline(True)
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.set_default_timeout(4000)
        page.goto(site.resolve().as_uri())

        def peaks():
            result = {}
            for name, path in outputs.items():
                samples = array("h", path.read_bytes()[-48000:])
                assert samples, name
                result[name] = max(map(abs, samples))
            return result

        def check_sink(want):
            page.wait_for_timeout(630)
            values = peaks()
            print(page.inner_text("#audible"), values)
            assert values[want] > 150 and values["pc" if want == "hdmi" else "hdmi"] == 0, values
            samples = array("h", outputs[want].read_bytes()[-48000:])
            for side in (0, 1):
                levels = [
                    abs(
                        sum(
                            x * cmath.exp(-1j * math.tau * hz * i / 48000)
                            for i, x in enumerate(samples[side::2])
                        )
                    )
                    for hz in (440, 880)
                ]
                assert levels[side] > 10 * levels[1 - side], (want, side, levels)

        page.click("#listen")
        page.wait_for_selector("#speaker:visible")
        assert "miniMIDI" not in page.inner_text("#speaker")
        page.select_option("#speaker", label="Display_Audio")
        page.wait_for_function("document.getElementById('signal').value>0.005")
        check_sink("hdmi")
        # A normal mic playback page uses the OS default. The original picker hid it.
        if page.locator('#speaker option[value="default"]').count():
            page.select_option("#speaker", "default")
        check_sink("pc")
        assert page.locator('#speaker option[value="default"]').count() == 1
        page.select_option("#speaker", label="Display_Audio")
        check_sink("hdmi")
        page.select_option("#speaker", label="Speakers_Realtek")
        check_sink("pc")
        page.click("#listen")
        page.wait_for_timeout(650)
        assert peaks() == {"hdmi": 0, "pc": 0}
        # Windows may expose the Pico as the default output and also give
        # its playback endpoint a generic label. Neither may feed capture.
        page.evaluate("""() => {
            const md=navigator.mediaDevices;
            const enumerate=md.enumerateDevices.bind(md);
            md.enumerateDevices=async()=>{
              const list=await enumerate();
              const src=list.find(d=>d.label.startsWith("Line_in"));
              return [
                src,
                {kind:"audiooutput",deviceId:"default",label:"Default - Speakers (miniMIDI Studio)",groupId:"alias"},
                {kind:"audiooutput",deviceId:"hidden",label:"USB Audio Device",groupId:src.groupId},
                list.find(d=>d.label.startsWith("Speakers_Realtek"))
              ];
            };
        }""")
        page.click("#listen")
        page.wait_for_function("document.getElementById('signal').value>0.005")
        assert page.locator("#speaker option").all_text_contents() == [
            "Choose speakers",
            "Speakers_Realtek",
        ]
        check_sink("pc")
        page.evaluate('navigator.mediaDevices.dispatchEvent(new Event("devicechange"))')
        page.wait_for_selector("#monitor", state="hidden")
        page.wait_for_timeout(650)
        assert peaks() == {"hdmi": 0, "pc": 0}

        # A temporary grant may identify devices only while capture is live.
        page.reload()
        page.evaluate("""() => {
            const md=navigator.mediaDevices;
            const capture=md.getUserMedia.bind(md), enumerate=md.enumerateDevices.bind(md);
            md.getUserMedia=async constraints=>{
                const stream=await capture(constraints);
                if (constraints.audio===true) window.grant=stream;
                return stream;
            };
            md.enumerateDevices=async()=>{
                const list=await enumerate();
                return window.grant?.active ? list : ["audioinput","audiooutput"].map(
                  kind=>({kind,label:"",deviceId:"",groupId:""}));
            };
        }""")
        page.click("#listen")
        page.wait_for_selector("#monitor:visible")
        assert "miniMIDI" in page.inner_text("#capture"), "Input disappeared during discovery"
        assert "Speakers_Realtek" in page.inner_text("#speaker")
        page.wait_for_function("!grant.active")
        page.select_option("#speaker", label="Speakers_Realtek")
        check_sink("pc")
        page.click("#listen")

        # Even with anonymous IDs the user can explicitly opt into the
        # default line input. Never pipe a microphone to the speakers on open.
        page.reload()
        page.evaluate("""() => {
            const md=navigator.mediaDevices, capture=md.getUserMedia.bind(md);
            md.enumerateDevices=async()=>["audioinput","audiooutput"].map(
              kind=>({kind,label:"",deviceId:"",groupId:""}));
            window.selectedInput=false;
            md.getUserMedia=async constraints=>{
                if (constraints.audio!==true) {
                    if (constraints.audio.deviceId) throw Error("No usable input ID");
                    window.selectedInput=true;
                }
                return capture(constraints);
            };
        }""")
        page.click("#listen")
        page.wait_for_selector("#testSpeaker:enabled")
        assert not page.evaluate("selectedInput")
        assert page.input_value("#capture") == ""
        assert page.input_value("#speaker") == "default"
        page.select_option("#capture", "default")
        page.select_option("#speaker", "default")
        page.wait_for_function("selectedInput && document.getElementById('signal').value>0.005")
        check_sink("pc")
        assert page.locator("#signalR").evaluate("meter => meter.value") > 0.005
        # A missing right channel on the board must remain visible as such.
        for left, right in [(100, 0), (0, 100), (100, 100)]:
            sp.run(
                ["pactl", "set-source-volume", "line", f"{left}%", f"{right}%"],
                check=True,
                env=env,
            )
            page.wait_for_function(
                """([l,r]) => (document.getElementById('signal').value > 0.05) === l &&
                    (document.getElementById('signalR').value > 0.05) === r""",
                arg=[bool(left), bool(right)],
            )
        print("Input meters · left only, right only, stereo")
        page.click("#listen")

        # Denied permission must be distinguishable from missing speakers.
        page.reload()
        page.evaluate("""() => {
            const md=navigator.mediaDevices;
            const capture=md.getUserMedia.bind(md), enumerate=md.enumerateDevices.bind(md);
            window.restoreAccess=()=>{md.getUserMedia=capture; md.enumerateDevices=enumerate};
            md.getUserMedia=async()=>{throw new DOMException("Permission denied","NotAllowedError")};
            md.enumerateDevices=async()=>[];
        }""")
        page.click("#listen")
        page.wait_for_selector("#testSpeaker:enabled")
        assert "microphone" in page.inner_text("#monitorHint").lower()
        assert page.input_value("#capture") == ""
        page.evaluate("restoreAccess()")
        page.click("#rescan")
        page.wait_for_function("document.getElementById('capture').value!==''")
        page.select_option("#speaker", label="Speakers_Realtek")
        check_sink("pc")
        page.click("#listen")

        # A late permission result after Mute must not bring the audio back.
        page.reload()
        page.evaluate("""() => {
            const md=navigator.mediaDevices;
            const capture=md.getUserMedia.bind(md);
            md.getUserMedia=async constraints=>{
                const stream=await capture(constraints);
                if(constraints.audio===true) return stream;
                window.pendingStream=stream;
                return new Promise(resolve=>window.releaseAudio=()=>resolve(stream));
            };
        }""")
        page.click("#listen")
        page.select_option("#speaker", label="Speakers_Realtek")
        page.wait_for_function("!!window.pendingStream")
        page.click("#listen")
        page.evaluate("releaseAudio()")
        page.wait_for_function("!pendingStream.active")
        assert page.is_hidden("#monitor")
        page.reload()
        # Test speakers without a board, with an ordinary unselected mic.
        page.evaluate("""() => {
            const enumerate = navigator.mediaDevices.enumerateDevices.bind(navigator.mediaDevices);
            navigator.mediaDevices.enumerateDevices=async()=> (await enumerate()).map(
                d=>d.kind==="audioinput" ? {kind:d.kind,deviceId:d.deviceId,label:"Ordinary mic",groupId:d.groupId} : d);
        }""")
        page.click("#listen")
        page.select_option("#speaker", label="Speakers_Realtek")
        page.wait_for_timeout(420)
        assert peaks() == {"hdmi": 0, "pc": 0}
        offset = outputs["pc"].stat().st_size
        page.click("#testSpeaker")
        page.wait_for_timeout(1200)
        chime = array("h", outputs["pc"].read_bytes()[offset:])
        pulses = [[i for i, x in enumerate(chime[side::2]) if abs(x) > 100] for side in (0, 1)]
        assert all(pulses) and pulses[0][-1] < pulses[1][0], "Expected left, then right"
        print("Speaker test · left then right")
        assert peaks() == {"hdmi": 0, "pc": 0}
        page.set_viewport_size({"width": 350, "height": 810})
        assert page.evaluate("document.documentElement.scrollWidth") == 350
        page.click("#listen")
        # Record the output of the real WASM renderer. Use the same two-tone
        # input as the USB test to check the file loop and both matrix rows.
        page.reload()
        page.set_viewport_size({"width": 1260, "height": 1050})
        page.click("#simulate")
        page.wait_for_function("Ensemble.status?.sim && Ensemble.status.blocks>150", timeout=8000)
        page.wait_for_timeout(500)
        song = array("h", outputs["pc"].read_bytes()[-48000:])
        levels = [max(map(abs, song[i::2])) for i in (0, 1)]
        print("Afterglow · browser speaker peaks", levels)
        assert min(levels) > 100 and song[0::2] != song[1::2]
        page.click("#panic")
        page.wait_for_timeout(620)
        assert peaks() == {"hdmi": 0, "pc": 0}
        loop = root / "stereo.wav"
        with wave.open(str(loop), "wb") as w:
            w.setparams((2, 2, 48000, 0, "NONE", ""))
            w.writeframes(audio)
        page.set_input_files("#audioFile", loop)
        page.wait_for_selector("#stopLoop:visible")
        check_sink("pc")
        page.click("#right1")
        page.wait_for_function("Ensemble.status.audio[1]===0")
        page.wait_for_timeout(520)
        pcm = array("h", outputs["pc"].read_bytes()[-48000:])
        assert max(map(abs, pcm[::2])) > 150 and max(map(abs, pcm[1::2])) == 0
        page.click("#right1")
        check_sink("pc")
        page.click("#stopLoop")
        page.wait_for_timeout(620)
        assert peaks() == {"hdmi": 0, "pc": 0}
        page.click("#simulate")
        assert not errors, errors


if __name__ == "__main__":
    run(Path(sys.argv[1]) if len(sys.argv) > 1 else Path("build/studio/START.HTM"))
