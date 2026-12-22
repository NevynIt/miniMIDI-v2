package org.minimidi.portable;
import java.io.*;
import java.util.Arrays;
import static org.minimidi.portable.Synth.*;
public final class Smoke {
    static long session;
    static Synth queue=new Synth();
    static byte[] lamps=new byte[165];
    static short[] sound=new short[384];
    static int[] events=new int[128];
    static int frame() {
        return render(session,events,queue.drain(events),sound,lamps);
    }
    static void expect(boolean pass) {
        if(!pass) throw new AssertionError();
    }
    public static void main(String[] args) throws Exception {
        session=create();
        expect((frame()&65535)==0);
        byte[] init=lamps.clone();
        int on=0;
        for(int i=0;i<165;i+=3) {
            expect((lamps[i]&240)==144 && lamps[i+1]>=0 && lamps[i+2]>=0);
            if(lamps[i+2]!=0) ++on;
        }
        expect(on>0);
        Decoder keys=new Decoder(queue,0);
        keys.parse(new byte[]{1,(byte)147,60},1,2);
        keys.parse(new byte[]{(byte)248,90,64,90},0,4);
        int peak=0;
        for(int i=0;i<60;i++) peak=Math.max(peak,frame()&65535);
        expect(peak>0);
        keys.parse(new byte[]{60,0,64,0},0,4);
        for(int i=0;i<500;i++) frame();
        expect((frame()&65535)==0);
        keys.parse(new byte[]{(byte)144,65,108},0,3);
        for(int i=0;i<60;i++) frame();
        expect((frame()&65535)>0);
        keys.parse(new byte[]{(byte)176,123,0},0,3);
        for(int i=0;i<500;i++) frame();
        expect((frame()&65535)==0);
        Decoder panel=new Decoder(queue,1);
        panel.parse(new byte[]{(byte)144,91,127},0,3);
        expect((frame()>>>28)==1 && !Arrays.equals(init,lamps));
        panel.parse(new byte[]{98,127,81,127},0,4);
        expect((frame()>>>28)==3);
        queue.offer(RESET);
        expect((frame()&65535)==0 && Arrays.equals(init,lamps));
        for(int i=0;i<129;i++) queue.offer(midi(0,144,60,90));
        expect((frame()&65535)==0);
        queue.offer(SHOW);
        try(OutputStream out=new BufferedOutputStream(new FileOutputStream(args[0]))) {
            for(int i=0;i<4000;i++) {
                int status=frame();
                expect((status>>>28)==2 && ((status>>24)&15)==i/500+1);
                for(short v:sound) { out.write(v); out.write(v>>8); }
            }
        }
        expect((frame()>>>28)==0);
        queue.offer(SHOW);
        expect((frame()>>>28)==2);
        queue.offer(midi(1,144,81,127));
        expect((frame()>>>28)==0);
        queue.offer(midi(0,144,60,90));
        frame();
        queue.offer(RESET);
        expect((frame()&65535)==0);
        destroy(session);
        System.out.println("Live peak "+peak+", initial lamps "+on+". MIDI, running status, transport, demo, panic and queue overflow passed.");
    }
}
