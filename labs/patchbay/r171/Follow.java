package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;
import java.util.Arrays;
import java.util.Base64;

// Capture applied JNI frames for the unmodified APK view in a muted browser.
public final class Follow {
    public static void main(String[] args) throws Exception {
        Probe.require(open(Probe.file("Crossing.mmp"),0,null,0));
        Probe.call(0,1,0,0);
        Probe.call(19,0,4,0);
        Probe.call(19,1,11,0);
        Probe.call(3,1,0,0);
        for (int step : new int[]{3,4,7,8,31,0,23,2}) {
            if(step==4 || step==8 || step==0) {
                for(int n=0; n<30 && state()[7]!=step; ++n) Probe.peak(1);
            } else Probe.call(6,step,0,0);
            int[] a=new int[320],b=new int[320];
            byte[] leds=new byte[293];
            view(b,new byte[293],1);
            view(a,leds,0);
            Probe.require(a[7]==step && a[8]==(step&~3) && a[10]==4 && b[10]==11 && b[7]==step);
            System.out.println("["+Arrays.toString(a)+",\""+Base64.getEncoder().encodeToString(leds)+"\",0,0,\"\",\"\",false]");
        }
    }
}
