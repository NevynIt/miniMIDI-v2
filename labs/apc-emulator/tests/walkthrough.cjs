// Record the actual demo deterministically, twelve and a half frames per
// second. 60 x 64 stereo samples per video frame. Never open a MIDI device.
const { chromium } = require("playwright");
const { execFileSync } = require("node:child_process");
const fs = require("node:fs");
const path = require("node:path");
const out = path.resolve(__dirname,"../build");
const source = fs.readFileSync(path.join(out,"APC-Surfaces.html"),"utf8");
const tmp = fs.mkdtempSync(path.join(out,"frames-"));
async function record() {
  const browser = await chromium.launch({ args:["--disable-audio-output","--mute-audio"] });
  try {
    const page = await browser.newPage({ viewport:{ width:1360, height:940 }, offline:true });
    const html = source.replace("setInterval(pump, 8);","window.session = session;")
      .replace("setInterval(() => surface.refresh(), 1000 / 30);","window.surface = surface;");
    await page.setContent(html);
    await page.waitForSelector("#play:enabled");
    await page.evaluate(() => {
      // The offline demo hides the Labs navigation. Reserve the bottom band
      // for captions, keeping controls and the live inspector unobstructed.
      document.querySelectorAll(".brand,#raw,footer").forEach(el => el.hidden = true);
      const note = document.createElement("div");
      note.id = "note";
      note.style.cssText = "position:fixed;inset:auto 0 0;background:#202529;color:white;padding:21px;text-align:center;font:600 23px system-ui";
      document.body.append(note);
      const style = document.createElement("style");
      style.textContent = "header{padding:10px 0}.rail{margin:12px 0}.below{margin-top:22px}";
      document.head.append(style);
      for(let i=0;i<8;i++) document.querySelector("#faster").click();
    });
    const pcm = [];
    await page.click("#play");
    const hold = async n => {
      await page.locator("apc-key-25 [data-note='"+n+"']").focus();
      await page.keyboard.down("Space");
    };
    const up = () => page.keyboard.up("Space");
    const type = (method, keys) => keys.split("").reduce((p,k) => p.then(() => page.keyboard[method](k)),Promise.resolve());
    const caption = value => page.evaluate(v => document.getElementById("note").textContent = v, value);
    const press = new Map([
      [6,35], [50,83], [56,39], [66,24], [84,30],
      [108,1], [116,11], [130,13], [151,84], [158,65], [184,0],
      [200,85], [206,20], [220,36], [232,3], [240,3],
      [250,86], [256,20], [270,36], [277,28], [290,36], [295,28], [303,81]
    ]);
    const captions = new Map([
      [0,"Patchbay   /   Layer the keys with Pad, then play a chord."],
      [50,"Steps   /   Choose Lead. Hold a step and play a key to write a note."],
      [100,"Lanes   /   Swap layouts mid-bar and add two hits to the same Lead pattern."],
      [150,"Patterns   /   Queue row 2 for the next bar, then mute the bass."],
      [200,"Mixer   /   Drop Kit to 50, lift it to 100 and briefly mute Pad."],
      [250,"Sends   /   Send Kit to Echo. Cut Left and Right to hear just the echoes."],
      [290,"Restore the dry kit. Stop the pattern and let the returns ring out."]
    ]);
    const keyDown = new Map([[13,"wry"], [33,"etu"], [68,"i"], [86,"y"]]);
    const keyUp = new Map([[24,"wry"], [46,"etu"], [71,"i"], [89,"y"]]);
    let release = -1;
    for (let frame = 0; frame < 325; ++frame) {
      if (captions.has(frame)) await caption(captions.get(frame));
      if (frame === 104) await page.click("#swap");
      if (frame === release) await up();
      if (press.has(frame)) {
        await hold(press.get(frame));
        release = frame + (frame === 66 || frame === 84 ? 8 : 3);
      }
      if (keyDown.has(frame)) await type("down",keyDown.get(frame));
      if (keyUp.has(frame)) await type("up",keyUp.get(frame));
      const data = await page.evaluate(() => {
        const samples = new Int16Array(2*3840);
        for (let n = 0; n < 2; n++) {
          const [l,r] = window.session.render(30);
          for (let i=0;i<l.length;i++) {
            samples[n*3840+2*i] = l[i]*32768;
            samples[n*3840+2*i+1] = r[i]*32768;
          }
        }
        window.surface.refresh();
        return btoa(String.fromCharCode(...new Uint8Array(samples.buffer)));
      });
      pcm.push(Buffer.from(data,"base64"));
      await page.screenshot({path:path.join(tmp,frame+".png")});
      if ([41,95,141,191,241,281,320].includes(frame)) {
        const check = await page.evaluate(() => {
          const v = window.surface.view(), s = v.state;
          return [v.titles[v.index],s.bar,s.tracks[7].slots[0],s.tracks[0].slot,s.tracks[0].mute,
            s.strips[4].level,s.strips[4].routes,s.playing,s.dropped];
        });
        if (check[8] || check[2] !== (frame < 50 ? 0 : frame < 100 ? 2 : 4))
          throw Error("Unexpected walkthrough state at frame " + frame + " · " + check);
        console.log(frame,check);
        fs.copyFileSync(path.join(tmp,frame+".png"),path.join(out,"shot-"+frame+".png"));
      }
    }
    fs.writeFileSync(path.join(tmp,"song.raw"),Buffer.concat(pcm));
  } finally { await browser.close(); }
  execFileSync("ffmpeg",["-loglevel","error","-y","-framerate","25/2","-i",path.join(tmp,"%d.png"),
    "-f","s16le","-ar","48000","-ac","2","-i",path.join(tmp,"song.raw"),"-c:v","libx264","-threads","3",
    "-preset","fast","-crf","17","-pix_fmt","yuv420p","-af","volume=5dB","-c:a","aac","-b:a","192k","-movflags","+faststart",
    path.join(out,"APC-Surfaces.mp4")]);
}
record().catch(err => {console.error(err); process.exitCode = 1;})
  .finally(() => fs.rmSync(tmp,{recursive:true,force:true}));
