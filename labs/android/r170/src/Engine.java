package org.minimidi.crossing;

import java.io.*;
import java.util.*;

final class Engine {
    static {
        System.loadLibrary("crossing");
    }
    static synchronized native boolean font(byte[] sf2);
    static synchronized native boolean bank(byte[] pcm);
    static synchronized native boolean open(byte[] data, int slot, String bank, int preset);
    static synchronized native byte[] save();
    static synchronized native byte[] profile(long id);
    static synchronized native boolean restore(byte[] profile, long id);
    static synchronized native boolean cmd(int action, int a, int b, int c);
    static synchronized native String message();
    static synchronized native int render(short[] pcm);
    static synchronized native int drain(int[] messages);
    static synchronized native void view(int[] state, byte[] lamps, int panel);
    // Independent replay workspace. No active project or output is touched.
    static native int replay(byte[] project);
    static native byte[] result(int index);
    static byte[] read(InputStream input) throws IOException {
        try (InputStream s = input; ByteArrayOutputStream d = new ByteArrayOutputStream()) {
            byte[] buf = new byte[32768];
            for (int n; (n = s.read(buf)) != -1;) {
                d.write(buf, 0, n);
            }
            return d.toByteArray();
        }
    }
    static synchronized int[] state() {
        int[] v = new int[344];
        view(v, new byte[293], 0);
        return v;
    }
}
