"""Inject simulated APC ports and bridge Web MIDI output to real Duet via ALSA."""

import subprocess as sp
import sys
from array import array
from pathlib import Path

from playwright.sync_api import sync_playwright

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "host"))
from console import Console

with Console() as c, sync_playwright() as pw:
    s = c.send("status")
    assert s.get("duet") and not s["streams"] and not s["engine"][0]
    b = pw.chromium.launch()
    p = b.new_page()
    p.context.set_offline(True)
    p.set_default_timeout(4000)

    def tx(port, msg):
        sp.run(
            ["amidi", "-p", c.board["pcm"] + "," + port, "-S", bytes(msg).hex(" ")],
            check=True,
        )

    p.expose_function("tx", tx)
    p.goto(Path("build/duet-site/APC.HTM").resolve().as_uri())
    assert p.evaluate("!!navigator.requestMIDIAccess")
    p.evaluate("""()=>{
    window.ledsSent=[];
    window.queue=Promise.resolve();
    const make=(id)=>({id,name:id,state:"connected",send(msg){
     if(id==="leds")ledsSent.push(msg);else queue=queue.then(()=>tx(id,msg));
    }});
    const ports=ids=>new Map(ids.map(id=>[id,make(id)]));
    window.mocks={inputs:ports(["keys","panel"]),outputs:ports(["0","1","leds"])};
    navigator.requestMIDIAccess=async()=>mocks;
    window.inputMsg=(port,msg)=>mocks.inputs.get(port).onmidimessage({data:msg});
    }""")

    def flush():
        p.evaluate("queue")
        p.wait_for_timeout(40)
        return c.send("status")

    try:
        p.click("#link")
        for selector, name in [
            ("dest0", "0"),
            ("dest1", "1"),
            ("src0", "keys"),
            ("src6", "panel"),
            ("lights", "leds"),
        ]:
            p.select_option("#" + selector, name)
        p.click("#go")
        assert p.evaluate("ledsSent.length===40")
        p.evaluate("""()=>{
        for(let i=0;i<8;i++)inputMsg("panel",[176,48+i,i===2?127:1]);
        inputMsg("panel",[144,33,127]);inputMsg("panel",[144,33,0]);
        }""")
        s = flush()
        print(s["duet"], s["fx"], s["knobs"], flush=True)
        assert s["duet"][:4] == [1, 1, 0, 0] and s["fx"] == [1, 66, 1]
        assert [(k & 127, k >> 16) for k in s["knobs"]] == [(14, 98), (98, 102)]
        with sp.Popen(
            [
                "arecord",
                "-q",
                "-D",
                c.board["pcm"],
                "-c2",
                "-r48000",
                "-fS16_LE",
                "-traw",
                "-d2",
                "build/knobs.raw",
            ]
        ) as rec:
            p.wait_for_timeout(140)
            p.evaluate('inputMsg("keys",[144,60,99])')
            assert flush()["duet"][2:4] == [1, 1]
            p.wait_for_timeout(175)
            p.evaluate('inputMsg("panel",[144,39,127])')
            assert flush()["duet"][2:4] == [0, 0]
            p.evaluate('inputMsg("keys",[128,60,0])')
            rec.wait(timeout=4)
        samples = array("h", Path("build/knobs.raw").read_bytes())
        assert max(samples) > 500 and max(samples[96000:]) > 10
        p.click("#link")
        assert p.evaluate("!live")
        p.evaluate("queue")
        print("APC live bridge, eight knobs, both parts, mute and echo tail passed")
    finally:
        b.close()
        c.send("quiet")
