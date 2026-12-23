package org.minimidi.crossing;
import static org.minimidi.crossing.Engine.*;

import java.io.*;
import java.util.*;

public class Probe {
    static void require(boolean ok) {
        if (!ok)
            throw new AssertionError(message());
    }
    static void call(int op, int a, int b, int c) {
        require(cmd(op, a, b, c));
    }
    static byte[] file(String name) throws IOException {
        return read(new FileInputStream(name));
    }
    static void write(String name, byte[] bytes) throws IOException {
        try (FileOutputStream s = new FileOutputStream(name)) {
            s.write(bytes);
        }
    }
    static int peak(int blocks) {
        short[] pcm = new short[960];
        int max = 0;
        for (int i = 0; i < blocks; i++) max = Math.max(max, render(pcm));
        return max;
    }
    public static void main(String[] args) throws Exception {
        if (args.length > 0) {
            require(open(file("Return.mmp"), 0, null, 0));
            int[] state = state();
            require(
                state[19] == 4 && state[14] == 2 && state[36] == 9 && state[1] == 0 && state[6] == 0);
            call(0, 1, 0, 0);
            call(5, 1, 0, 0);
            require(peak(100) > 0);
            call(5, 0, 0, 0);
            call(9, 0, 0, 0);
            call(5, 1, 0, 0);
            require(peak(100) > 0);
            write("Reopened.mmp", save());
            System.out.println("WASM return generation 4, stopped, nine events, tape and undo OK");
            return;
        }
        byte[] source = file("Crossing.mmp");
        long begin = System.nanoTime();
        int rc = replay(source);
        System.out.println(
            "Reference result " + rc + " elapsed ms " + (System.nanoTime() - begin) / 1000000);
        require(rc == 0);
        for (int i = 0; i < 3; i++)
            write(new String[] {"events.bin", "take.pcm", "After.mmp"}[i], result(i));
        require(open(source, 0, null, 0));
        System.out.println("Player bytes " + state()[41]);
        require(state()[3] == 1 && state()[1] == 0 && peak(1) == 0);
        call(0, 1, 0, 0);
        call(3, 2, 0, 0);
        require(peak(150) > 0 && state()[3] == 513);
        require(open(source, 0, null, 0));
        call(0, 1, 0, 0);
        call(28, 2, 94, 0);
        require(state()[322] == 94);
        call(28, 2, 1, 1);
        call(12, 1, 60, 101);
        require(peak(10) == 0);
        call(12, 1, 60, 0);
        call(28, 2, 0, 1);
        call(19, 0, 11, 0);
        for (int n : new int[]{24, 25, 25}) {
            if (n == 24)
                call(29, 0, 0, 0);
            if (n == 25 && state()[338] < 0)
                call(29, 1, 0, 0);
            call(103, 144, n, 127);
            call(103, 128, n, 0);
        }
        require(state()[342] == 512 && state()[343] == 513);
        System.out.println("APC copy, confirmed paste, track volume and mute OK");
        call(12, 1, 60, 101);
        int p = peak(6);
        require(p > 0);
        require(!open(new byte[8], 0, null, 0) && peak(1) > 0);
        call(12, 1, 60, 0);
        call(10, 10, -1, 0);
        call(10, 2, -1, 0);
        require(!cmd(10, 3, -1, 0) && state()[3] == 515);
        call(13, 48, 100, 0);
        require(state()[32] == 2);
        call(13, 48, 0, 0);
        call(13, 67, 100, 0);
        require(state()[32] == 1);
        call(13, 67, 0, 0);
        call(17, 25, 3, 60);
        require(state()[21] == 25 && state()[23] == 3);
        byte[] stored = profile(85);
        call(17, 88, 0, 60);
        require(!restore(stored, 86) && state()[21] == 88);
        require(restore(stored, 85) && state()[21] == 25);
        call(12, 1, 61, 97);
        call(13, 62, 99, 0);
        call(27, 0, 0, 0);
        int applied = state()[31];
        call(12, 1, 61, 0);
        call(13, 62, 0, 0);
        require(state()[31] == applied);
        System.out.println("Profile identity and independent touch release OK");
        call(19, 0, 4, 0);
        call(19, 1, 11, 0);
        call(3, 1, 0, 0);
        for (int step : new int[] {3, 4, 7, 8, 31, 0, 23, 2}) {
            call(6, step, 0, 0);
            int[] a = state(), b = new int[320];
            view(b, new byte[293], 1);
            require(a[7] == step && a[8] == (step & ~3) && a[10] == 4 && b[10] == 11 && b[7] == step);
        }
        call(3, 0, 0, 0);
        call(21, 3, 3, 0);
        call(22, 1, 8, 0);
        call(23, 0, 1, 0);
        call(101, 146, 69, 101);
        call(101, 130, 69, 41);
        int[] m = new int[512];
        int n = drain(m);
        System.out.println("Mapped and thru " + Arrays.toString(Arrays.copyOf(m, n)));
        require(n >= 4);
        call(24, 0, 128, 0);
        require(state()[240] == 128);
        call(101, 144, 62, 99);
        call(20, 101, 0, 0);
        call(1, 0, 0, 0);
        require(peak(5) == 0);
        call(2, 0, 0, 0);
        call(4, 3, 0, 0);
        call(12, 16, 60, 101);
        require(peak(16) > 0);
        call(12, 16, 60, 0);
        call(7, 1, 0, 0);
        call(12, 1, 60, 100);
        peak(25);
        call(12, 1, 60, 0);
        peak(76);
        call(8, 0, 0, 0);
        peak(201);
        require(state()[14] == 2);
        call(5, 0, 0, 0);
        byte[] song = save();
        require(song != null);
        write("Live.mmp", song);
        require(open(song, 0, null, 0));
        require(state()[14] == 2 && state()[21] == 25 && state()[226] == 3);
        call(9, 0, 0, 0);
        call(0, 1, 0, 0);
        call(5, 1, 0, 0);
        require(peak(100) > 0);
        System.out.println("Live touch peak " + p
            + ", capacity, P85, follow, maps, stereo, project swap, panic, stream, record, overdub and undo OK");
        require(!open(new byte[20], 15, null, 0));
        require(open(file("Wood.wav"), 15, null, 0));
        call(0, 1, 0, 0);
        call(12, 15, 60, 100);
        require(peak(5) > 0);
        byte[] library = file("Full.mmp");
        for (String name : new String[] {"Light.sf2", "Dusk.dspreset", "Ready/Prepared.dspreset"}) {
            require(open(library, 16, name, name.endsWith("sf2") ? 2 : 0));
            call(0, 1, 0, 0);
            call(12, 16, 60, 100);
            int v = peak(50);
            require(v > 0);
            System.out.println(name + " peak " + v);
        }
    }
}
