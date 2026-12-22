package org.minimidi.portable;

final class Synth {
    static { System.loadLibrary("minimidi"); }
    static native long create();
    static native void load(long id,byte[] pcm);
    static native void destroy(long id);
    static native int render(long id, int[] events, int count, short[] pcm, byte[] lamps);
    static final int RESET=-1, SHOW=-2;
    static int midi(int port, int status, int note, int value) {
        return (port<<24) | (status<<16) | (note<<8) | value;
    }
    private final int[] pending = new int[128];
    private int size;
    synchronized void offer(int event) {
        if (event<0) size=0;
        if (size==pending.length) { size=0; event=RESET; }
        pending[size++]=event;
    }
    synchronized int drain(int[] destination) {
        int n=size;
        System.arraycopy(pending,0,destination,0,n);
        size=0;
        return n;
    }
    // A decoder per cable keeps running status across Android packet boundaries.
    static class Decoder {
        final Synth target;
        final int port;
        int code, first=-1;
        Decoder(Synth s,int p) { target=s; port=p; }
        void emit(int status,int n,int v) { target.offer(midi(port,status,n,v)); }
        void parse(byte[] packet, int offset, int count) {
            for(int i=offset;i<offset+count;++i) {
                int b=packet[i]&255;
                if(b>=248) continue;
                if(b>=128) { code=b&240; first=-1; }
                else if(code==128 || code==144 || code==176) {
                    if(first<0) first=b;
                    else { emit(code,first,b); first=-1; }
                }
            }
        }
    }
}
