package org.minimidi.portable;
import android.media.*;
import android.os.Process;

final class Sound extends Thread {
    static final AudioAttributes ATTRS = new AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_MEDIA).setContentType(AudioAttributes.CONTENT_TYPE_MUSIC).build();
    final Synth synth = new Synth();
    volatile boolean running = true;
    volatile int status, peak, underruns;
    volatile byte[] sample;
    volatile String failure;
    private final byte[] lights = new byte[175];
    private boolean ready;
    private synchronized void publish(byte[] frame) {
        System.arraycopy(frame,0,lights,0,175);
        ready=true;
    }
    synchronized boolean copyTo(byte[] frame) {
        if(ready) System.arraycopy(lights,0,frame,0,frame.length);
        return ready;
    }
    public void run() {
        long id=Synth.create();
        AudioTrack track=null;
        try {
            Process.setThreadPriority(Process.THREAD_PRIORITY_AUDIO);
            int min=AudioTrack.getMinBufferSize(48000,AudioFormat.CHANNEL_OUT_STEREO,AudioFormat.ENCODING_PCM_16BIT);
            if(min<=0) throw new IllegalStateException();
            track=new AudioTrack.Builder().setAudioAttributes(ATTRS)
                .setAudioFormat(new AudioFormat.Builder().setSampleRate(48000)
                    .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
                    .setEncoding(AudioFormat.ENCODING_PCM_16BIT).build())
                .setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
                .setBufferSizeInBytes(Math.max(3072,min)).build();
            int[] batch=new int[128];
            byte[] frame=new byte[175];
            short[] pcm=new short[384];
            int i=0;
            byte[] current=null;
            track.play();
            while(running) {
                boolean snapshot=(i++%5)==0;
                byte[] bank=sample;
                if(bank!=null && current!=bank){ Synth.load(id,bank); current=bank; }
                status=Synth.render(id,batch,synth.drain(batch),pcm,snapshot ? frame : null);
                peak=Math.max(peak*95/100,status&65535);
                if(snapshot) { publish(frame); underruns=track.getUnderrunCount(); }
                int at=0;
                while(running && at<pcm.length) {
                    int wrote=track.write(pcm,at,pcm.length-at,AudioTrack.WRITE_BLOCKING);
                    if(wrote<=0) throw new IllegalStateException();
                    at+=wrote;
                }
            }
        } catch(RuntimeException e) {
            failure="Audio unavailable. Tap Retry.";
        } finally {
            if(track!=null) track.release();
            Synth.destroy(id);
        }
    }
}
