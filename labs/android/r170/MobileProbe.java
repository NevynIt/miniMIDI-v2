package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;
import static org.minimidi.crossing.Probe.*;
import java.util.*;
import java.nio.*;

public final class MobileProbe {
    public static void main(String[] args) throws Exception {
        require(font(file("TimGM6mb.sf2")));
        require(bank(file("Pocket.pcm")));
        short[] pcm = new short[960];
        for(String name : new String[]{"Glass-Harbour","Moon-Kite","Red-Line","Drum-Room"}) {
            require(open(file(name+".mmp"),0,null,0));
            call(31,0,0,0);
            call(0,1,0,0);
            int[] s=state();
            require(s[4]==14 && s[256]==9 && s[265]==5);
            call(3,1,0,0);
            int high=0;
            for(int i=0;i<12;i++){
                int level=peak(400);
                require(level>0);
                high=Math.max(high,level);
            }
            call(3,0,0,0);
            require(state()[35]==0);
            System.out.println(name+" rows "+s[36]+" peak "+high+" events "+state()[31]);
            require(open(save(),0,null,0));
            require(state()[4]==14 && state()[256]==9 && state()[36]==s[36]);
        }
        call(0,1,0,0);
        call(25,0,0,0);
        for(int i=0;i<36;i++){
            call(12,10,36+i%8,114);
            peak(4);
            call(12,10,36+i%8,0);
            peak(15);
        }
        require(state()[30]==0 && state()[36]==120);
        call(25,0,0,0);
        call(3,0,0,0);
        call(25,2,0,0);
        for(int i=0;i<12;i++){
            call(12,1,60,90);call(12,1,60,0);peak(1);
        }
        call(25,2,0,0);
        call(3,0,0,0);
        require(open(save(),0,null,0)&&state()[36]==144);
        call(0,1,0,0);
        System.out.println("Overdub across chain and reopen beyond 128 rows OK");
        call(30,0,0,0);
        int[] levels = new int[4];
        int[] gains = {100,50,0,100};
        for (int i=0;i<4;i++) {
            call(32,0,gains[i],0);
            call(12,10,36,110);
            levels[i]=render(pcm);
            call(12,10,36,0);
            peak(150);
            if(i==2){
                call(12,10,37,110);
                require(render(pcm)>0);
                call(12,10,37,0);
                peak(150);
            }
        }
        System.out.println("Kick peaks at 100/50/0/100% "+Arrays.toString(levels));
        require(levels[0]>0 && levels[1]<levels[0] && levels[1]>0 &&
                levels[2]==0 && levels[3]==levels[0]);
        Set<Integer> hits=new HashSet<>();
        for(int bank=0;bank<8;bank++){
            call(30,bank,0,0);
            for(int key=36;key<44;key++){
                int pad=bank*8+key-36;
                call(32,pad,0,0);
                call(12,10,key,110);
                require(render(pcm)==0);
                call(12,10,key,0);
                peak(130);
                call(32,pad,100,0);
                call(12,10,key,110);
                int high=render(pcm);
                hits.add(Arrays.hashCode(pcm));
                call(12,10,key,0);
                require(high>0);
                peak(130);
            }
        }
        System.out.println(hits.size()+" distinct drum attacks");
        require(hits.size()==64);
        for(int i=1;i<=16;i++){
            call(10,i,-1,0);
            for(int n=60;n<64;n++)call(12,i,n,97);
        }
        require(peak(4)>0);
        System.out.println(state()[4]+" active parts, "+state()[5]+" simultaneous voices");
        require(state()[4]==16 && state()[5]==64);
        call(1,0,0,0);
        require(peak(4)==0 && state()[5]==0);
        call(2,0,0,0);
        call(10,15,-2,0);
        call(10,16,-2,0);
        call(4,3,0,0);
        for(int i=0;i<12;i++)call(12,15,50+i,102);
        require(peak(3)>0 && state()[35]==0);
        for(int i=0;i<12;i++)call(12,15,50+i,0);
        require(peak(100)>=0 && peak(2)==0);
        call(7,10,0,0);
        call(12,1,62,90);
        peak(20);
        call(12,1,62,0);
        peak(986);
        require(state()[14]!=0 && open(save(),0,null,0));
        System.out.println("Panic, twelve stream notes, ten-second tape and reopen passed");
        // Stereo 24-bit, 192 kHz, longer than the old eight MiB file gate.
        int bytes=192000*6*9;
        ByteBuffer w=ByteBuffer.allocate(bytes+44).order(ByteOrder.LITTLE_ENDIAN);
        w.putInt(0x46464952).putInt(bytes+36).putInt(0x45564157).putInt(0x20746d66);
        w.putInt(16).putShort((short)1).putShort((short)2).putInt(192000);
        w.putInt(192000*6).putShort((short)6).putShort((short)24);
        w.putInt(0x61746164).putInt(bytes);
        for(int i=0;i<bytes/6;i++) {
            int v=(i%384-192)*100;
            w.put((byte)0).putShort((short)v).put((byte)0).putShort((short)v);
        }
        require(open(w.array(),15,null,0));
        call(0,1,0,0);
        call(12,15,60,101);
        require(peak(5)>0);
        call(12,15,60,0);
        require(open(save(),0,null,0));
        System.out.println("24-bit stereo 192 kHz, 10368044-byte WAV import, playback and save OK");
        require(open(file("Glass-Harbour.mmp"),0,null,0));
        call(0,1,0,0);
        for(int i=0;i<136;i++){
            call(10,1,16+i,0);
            require(state()[256]==16+i);
            int key=i<128?60:36;
            call(12,1,key,110);
            int high=peak(45);
            call(12,1,key,0);
            if(high==0) throw new AssertionError("Silent program "+i);
            call(1,0,0,0);call(2,0,0,0);
        }
        require(open(save(),0,null,0) && state()[256]==151);
        call(33,2,4,0);
        require(state()[341]==4 && state()[10]==11);
        int before=state()[36];
        call(103,144,24,127);peak(4);call(103,128,24,0);
        require(state()[36]==before+1);
        call(35,0,8,0);
        call(35,4,16,0);
        call(34,4<<3,3,0);
        require(open(save(),0,null,0));
        int[] restored=state();
        require(restored[36]==before+1 && restored[344]==3 && restored[345]==32 && restored[346]==8 && restored[350]==16);
        call(0,1,0,0);call(3,1,0,0);
        require(!cmd(35,0,1,0));
        peak(145);require(state()[351]==4);
        call(3,0,0,0);
        System.out.println("A E A chain and 8/16 step lengths reopened and advanced to E");
        System.out.println("128 GM programs + 8 kits rendered, final kit reopened");
    }
}
