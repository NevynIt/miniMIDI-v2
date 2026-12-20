"use strict";
// Two complete Studio workers. The old one is the untouched studio-pack output.
// The edited one uses exactly the command handler linked into the two ELFs.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
global.self = {location:{href:"file:///pico.js"}};
global.postMessage = () => {};
const make = [require("../build-r18/stock.js"),require("../build-r18/sim.js")];
const rows = ["path,edit,policy,preSilent,postSilent,afterAttackSilent,voices,activeA,activeX,drops,faults,simBefore,simPeak,simAfter,commitOps"];
require("../build-r18/r18.js")().then(c => {
  c._restart();
  const images = [0,1,2,3].map(n => {
    const slot = n>>1;
    assert.equal(c.ccall("assemble_edit","string",["number","string"],[slot,c.UTF8ToString(c._source(n))]),"");
    const pos = c._image_bytes(slot);
    return Buffer.from(c.HEAPU8.subarray(pos,pos+c._read_edit(slot+6)));
  });
  const image = i => images[i].readUInt32LE(images[i].length-4);
  const performance = ["policy,frames,cues,events,zeroAtSwitch,zeroAtUndo,pcmHash,editedA,editedX,restoredA,restoredX"];
  const snapshots = ["edit,before,peak,after,heapOps"];
  const positions = [];
  function session(test, mask, mode, invalid, perform=false) {
    assert.ok(!fs.existsSync("/tmp/minimidi-watch-20261219/STOP"));
    const p = make[+test]();
    p._storage();
    assert.ok(p._start());
    const cmd = s => p.ccall("command","string",["string","number"],[s,0]);
    const send = s => assert.equal(cmd(s),"OK",s);
    const status = () => JSON.parse(cmd("status"));
    const control = (op, frame=0) => {
      let action;
      if(op===1) action="on";
      else if(op===2) action="stage "+mask;
      else {
        const delay=(frame-JSON.parse(cmd("edit status")).frame)/64;
        action=(op===3?"go ":"back ")+delay+" "+mode;
      }
      const answer=cmd("edit "+action);
      return answer==="OK"?"":answer;
    };
    function upload(i,bad=false,stage=false){
      const buf = Buffer.from(images[i]);
      if(bad) buf[38]^=1;
      send("upload "+(i<2?1:4)+" "+buf.length);
      for(let pos=0;pos<buf.length;pos+=32)
        send("chunk "+pos+" "+buf.subarray(pos,pos+32).toString("hex"));
      if(stage) { if(mask===3 && i<2) send("edit keep"); }
      else assert.equal(cmd("install"),bad?"ERR":"OK");
    }
    send("show 1");
    send("quiet");
    send("wire 0 1");
    upload(0);
    upload(2);
    send("bus 0 4 127");
    send("audio 2 5");
    send("audio 5 2");
    send("master 100");
    send("quiet");
    if(test) {
      assert.equal(control(1),"");
      assert.match(cmd("snapshot"),/^ERR/);
    }
    if (perform==="memory") {
      for (let i=0;i<10;++i) {
        upload(1-i%2,false,true);
        upload(3-i%2,false,true);
        const before=p._payload(0);
        assert.equal(control(2),"");
        const peak=p._payload(1);
        assert.equal(control(3,64*i),"");
        const prev=p._payload(2);
        p._render();
        const ops=p._payload(2)-prev;
        const after=p._payload(3);
        assert.equal(ops,0);
        if(i>2) assert.equal(before,after);
        snapshots.push([i+1,before,peak,after,ops].join(","));
      }
      return;
    }
    if (perform) {
      // The real R08 Glass Tide arrangement, with only the rehearsal desk changed.
      // Compare the sequencer clock and cue delivery against an unedited run.
      send("follow");
      send("start");
      const on = 24000, undo = 96000, end = 1596800;
      let sum = 2166136261, zeros = [0,0], edited;
      for (let frame=0;frame<end;frame+=64) {
        if (mask && frame===on-640) {
          upload(1,false,true);
          upload(3,false,true);
          assert.equal(control(2),"");
          assert.equal(control(3,on),"");
        }
        if (mask && frame===undo-640) assert.equal(control(4,undo),"");
        if (frame===undo+640) p._detach();
        const ptr=p._render()/2;
        const pcm=p.HEAP16.subarray(ptr,ptr+128);
        for(const v of pcm) sum=Math.imul(sum^(v&65535),16777619)>>>0;
        if(Math.abs(frame-on)<256 && pcm.every(v=>v===0)) ++zeros[0];
        if(Math.abs(frame-undo)<256 && pcm.every(v=>v===0)) ++zeros[1];
        if(frame===on) {
          const ids=status().images;
          edited=[ids[0],ids[3]];
          assert.deepEqual(edited,[image(mask?1:0),image(mask?3:2)]);
        }
        if(frame===undo){
          const ids=status().images;
          assert.deepEqual([ids[0],ids[3]],[image(0),image(2)]);
        }
        if(frame%4800===0) {
          const s=status();
          const position = [s.show,s.seq,s.automation.slice(0,2),s.engine,s.drops];
          if(!mask) positions.push(position);
          else assert.deepEqual(position,positions[frame/4800]);
        }
      }
      const s=status();
      assert.deepEqual(zeros,[0,0]);
      assert.deepEqual([s.show[4],s.automation[0],s.automation[1],s.engine[3],s.drops],[1,1,21,0,0]);
      performance.push([mask?["new","copy","fade"][mode]:"reference",end,s.automation[1],s.engine[2],
        ...zeros,sum.toString(16),...edited.map(n=>n.toString(16)),s.images[0].toString(16),s.images[3].toString(16)].join(","));
      // Leaving rehearsal must clear active, pending and retained versions.
      send("show 5");
      assert.match(cmd("edit status"),/^ERR/);
      for(let j=0;j<20;j++)p._render();
      assert.equal(status().engine[3],0);
      assert.ok(status().images.every(Boolean));
      return;
    }
    const silent = [0,0,0];
    let voices, before="", peak="", after="", operations="";
    for(let i=0;i<375+188+16;i++){
      if(!i) for(const key of [57,60,64]) p._midi(1,144,key,72);
      if(i===373) p._midi(1,176,64,127);
      if(i===374) p._midi(1,128,57,0);
      if(i===345 && test){
        if(mask&1) upload(1,false,true);
        if(mask&2) upload(3,invalid,true);
        before=p._payload(0);
        const error=control(2);
        peak=p._payload(1);
        after=p._payload(3);
        if(invalid) assert.match(error,/rejected/);
        else {
          assert.equal(error,"");
          assert.equal(control(3,375*64),"");
        }
      }
      if(i===375){
        assert.equal(status().duet[2],3);
        if(!test){
          if(mask&1) upload(1);
          if(mask&2) upload(3,invalid);
        }
      }
      if(i===563) p._midi(1,144,72,100);
      const count = test && p._payload(2);
      const ptr = p._render()>>1;
      if(i===375 && test) {
        operations=p._payload(2)-count;
        assert.equal(operations,0);
      }
      if(p.HEAP16.subarray(ptr,ptr+128).every(v=>v===0)) ++silent[i<375?0:i<563?1:2];
      if(i===375) voices=status().duet[2];
    }
    const s = status();
    const [a,,,x] = s.images;
    assert.deepEqual([a,x],[image((mask&1)&&!invalid?1:0),image((mask&2)&&!invalid?3:2)]);
    const gap = !test && mask ? 188 : 0;
    assert.deepEqual(silent,[0,gap,0]);
    assert.deepEqual([s.drops,s.engine[3],voices],[0,0,gap?0:3]);
    if(test && invalid){
      upload(1,false,true);
      p._detach();
      upload(3,false,true);
      assert.match(control(2),/^ERR/);
      assert.equal(JSON.parse(cmd("edit status")).state,0);
    }
    rows.push([test?"staged":"stock",invalid?"invalidX":["none","A","X","AX"][mask],
      test?["new","copy","fade"][mode]:"install",...silent,voices,a.toString(16),x.toString(16),s.drops,s.engine[3],
      before,peak,after,operations].join(","));
  }
  for(const mask of [0,1,2,3]) session(false,mask,0,false);
  session(false,2,0,true);
  for(const mask of [1,2,3]) for(const mode of [0,1,2]) session(true,mask,mode,false);
  session(true,3,1,true);
  session(true,0,0,false,true);
  for (const mode of [0,1,2]) session(true,3,mode,false,true);
  session(true,3,1,false,"memory");
  fs.writeFileSync(path.join(__dirname,"../build-r18/results/studio-heap.csv"),snapshots.join("\n")+"\n");
  fs.writeFileSync(path.join(__dirname,"../build-r18/results/glass.csv"),performance.join("\n")+"\n");
  assert.equal(new Set(performance.slice(1).map(s=>s.split(",")[6])).size,4);
  console.log("Studio passed 15 upload tests, four Glass runs and ten swaps with Patchbay and MIDI.");
  fs.writeFileSync(path.join(__dirname,"../build-r18/results/session.csv"),rows.join("\n")+"\n");
}).catch(e=>{console.error(e);process.exitCode=1;});
