"""Shared end-to-end checks for the board and the simulated Pico."""

from pathlib import Path


def stereo_mix(page):
    """Recreate the manual Fog bank edit, then reconnect only the instruments."""
    page.evaluate("Ensemble.send('ferry 2')")
    page.wait_for_function("Ensemble.status.audio.join() === '1,2,4,9,0,2,2'")
    page.click("#x2")
    page.click("#y3")
    page.wait_for_function("Ensemble.status.audio.join() === '1,2,0,1,0,2,2'")
    assert page.get_attribute("#right3", "aria-pressed") == "false"
    page.click("#right3")
    page.wait_for_function("Ensemble.status.audio[3] === 3")
    page.click("#x2")
    page.wait_for_function("Ensemble.status.audio[2] === 4")
    page.click("#stereoMix")
    page.wait_for_function("Ensemble.status.audio.join() === '1,2,7,3,3,2,2'")
    assert page.get_attribute("#left2", "aria-pressed") == "true"
    assert page.get_attribute("#right2", "aria-pressed") == "true"


def play(page, tab, status, snap, *, simulation=False):
    page.on("dialog", lambda dialog: dialog.accept())
    page.evaluate("""() => {
        const input={id:"keys",name:"Live controller",state:"connected"};
        const self={id:"loop",name:"miniMIDI Studio",state:"connected"};
        window.keyboard=input;
        window.midiOutput=[];
        const output={id:"out",name:"Virtual speaker",state:"connected",send:bytes=>midiOutput.push(bytes)};
        navigator.requestMIDIAccess=async()=>({
            inputs:new Map([[input.id,input],[self.id,self]]),
            outputs:new Map([[output.id,output]])
        });
    }""")
    page.click("#set5")
    page.wait_for_function(
        "Ensemble.status.show[0]===5 && !Ensemble.status.script && Ensemble.status.automation[0] && Ensemble.status.images.every(Boolean)"
    )
    page.wait_for_function(
        "document.querySelector('#lua [data-t=code]').value.startsWith('-- Afterglow')"
    )
    page.wait_for_timeout(650)
    snap("afterglow")
    page.click("#set0")
    page.wait_for_function("Ensemble.status.show[0]===0 && Ensemble.status.show[4]===1")
    if simulation:
        page.wait_for_function("document.getElementById('audible').textContent==='WASM signal'")
    else:
        page.click("#listen")
        page.wait_for_function("document.getElementById('audible').textContent==='Pico signal'")
        assert page.locator("#speaker option").count() == 2
    snap("perform")
    page.click("#midiSetup")
    page.wait_for_function("document.getElementById('external').options.length===2")
    page.select_option("#external", "keys")
    page.select_option("#cable", "1")  # Afterglow leaves the keyboard on Keys B.
    page.click("#runSet")
    page.wait_for_function("!Ensemble.status.show[4]")
    page.evaluate("keyboard.onmidimessage({data:[144,68,99]})")
    page.wait_for_function("Ensemble.status.duet[2]>=1")
    page.evaluate("keyboard.onmidimessage({data:[128,68,0]})")
    if simulation:
        assert page.input_value("#midiA") == ""
        page.evaluate("Ensemble.send('wire 0 9')")
        page.locator("#home summary").click()
        page.select_option("#midiA", "out")
        page.evaluate("keyboard.onmidimessage({data:[146,64,100]})")
        page.evaluate("keyboard.onmidimessage({data:[130,64,0]})")
        page.wait_for_function("midiOutput.length>=2")
        assert page.evaluate("midiOutput") == [[146, 64, 100], [130, 64, 0]]
        page.select_option("#midiA", "")
        page.locator("#home summary").click()
    page.click("#mute3")
    page.wait_for_function("(Ensemble.status.strips[3]&65536)!==0")
    page.click("#mute3")
    page.click("#set2")
    page.wait_for_function("Ensemble.status.show[0]===2")
    tab("sequencer")
    step = page.locator('#sequencer button[data-at="2"]').first
    step.click()
    page.wait_for_function("Ensemble.status.seq[5]===126")
    snap("sequencer")
    step.click()
    page.wait_for_function("Ensemble.status.seq[5]===125")
    tab("patchbay")
    page.click('[data-pb="tour"]')
    page.wait_for_function("Ensemble.status.show[0]===3")
    snap("patchbay")
    page.click('[data-pb="lead"]')
    page.wait_for_function("!Ensemble.status.show[1]")
    tab("home")
    stereo_mix(page)
    tab("lua")
    page.click("#lua [data-t=preset]")
    page.wait_for_function("Ensemble.status.show[0]===4 && !Ensemble.status.script && Ensemble.status.automation[0]")
    snap("lua")
    page.click("#lua [data-t=unscript]")
    page.wait_for_function("!Ensemble.status.automation[0]")
    page.fill(
        "#lua [data-t=code]",
        'assert(mm.studio.send("master",79)) print("Live",mm.studio.get("master"))',
    )
    page.click("#lua [data-t=run]")
    page.wait_for_function("Ensemble.status.master===79")
    page.click("#panic")
    tab("synth")
    for slot in [0, 1, 2, 3, 4]:
        if slot == 4:
            page.click("#svSix")
            page.wait_for_function("Ensemble.status.rack[0]===1")
        page.locator("#svSlots button").nth(slot % 4).click()
        n = page.locator("#svBank option").count()
        print("bank", slot, n)
        for index in range(n):
            page.select_option("#svBank", index=index)
            page.click("#svLoad")
            page.click("#svBuild")
            page.wait_for_selector("#svUpload:enabled")
            checksum = page.evaluate("""async()=>{
                const b=await Ensemble.compile(document.getElementById('svCode').value);
                return new DataView(b.buffer,b.byteOffset,b.byteLength).getUint32(b.length-4,true);
            }""")
            page.click("#svUpload")
            page.wait_for_function(
                "([slot,hash])=>Ensemble.status.images[slot]===hash&&!document.getElementById('svUpload').disabled",
                arg=[slot % 4, checksum],
            )
            print("installed", slot + 1, index, hex(checksum))
        if slot == 1:
            page.locator("#svSlots button").nth(1).focus()
            for k in "adg":
                page.keyboard.down(k)
            page.wait_for_function("Ensemble.status.duet[3]===3")
            snap("synth")
            for k in "adg":
                page.keyboard.up(k)
        if slot == 3:
            page.click("#svPatch")
            page.wait_for_function("Ensemble.status.buses[0]===4")
            before = status()
            tab("home")
            page.click("#runSet")
            page.wait_for_function("Ensemble.status.show[4]")
            with page.expect_download() as downloading:
                page.click("#saveFile")
            dest = Path("build/studio-sim/session.mms" if simulation else "build/session.mms")
            downloading.value.save_as(dest)
            page.click("#set1")
            page.wait_for_function("Ensemble.status.show[0]===1")
            page.set_input_files("#chooseFile", dest)
            page.wait_for_function(
                "document.getElementById('saveState').textContent.startsWith('Loaded')"
            )
            after = status()
            for name in ("images", "routes", "audio", "buses", "strips", "master"):
                assert before[name] == after[name], (name, before[name], after[name])
            print("project", dest.stat().st_size, after["images"])
            tab("synth")
    page.evaluate("Ensemble.send('wire 0 1')")
    for note in range(60, 66):
        page.evaluate("s=>Ensemble.send(s)", f"key 1 {note} 101")
    page.wait_for_function("Ensemble.status.duet[2]===6")
    assert status()["engine"][3] == 0
    snap("six")
    page.click("#panic")
    before = status()["images"]
    refused = page.evaluate("""async()=>{
        const b=await Ensemble.compile(document.getElementById('svCode').value);
        b[b.length-1]^=1;
        try { await Ensemble.upload(1,b) } catch(e) {return e.message}
        return "";
    }""")
    assert "rejected install" in refused
    assert page.evaluate("Ensemble.send('status')")["images"] == before
    page.set_viewport_size({"width": 350, "height": 800})
    for name in ["synth", "sequencer", "patchbay", "lua", "home"]:
        tab(name)
        width = page.evaluate("document.documentElement.scrollWidth")
        assert width <= 350, (name, width)
    page.click("#panic")
    page.click("#simulate" if simulation else "#plug")
    page.wait_for_function("!Ensemble.status")
