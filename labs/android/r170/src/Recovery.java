package org.minimidi.crossing;

import android.util.AtomicFile;
import java.io.*;
import java.util.concurrent.*;

// Keep disk I/O off the audio lock. Only the single files worker writes Current.
final class Recovery {
    static final ScheduledExecutorService files = Executors.newSingleThreadScheduledExecutor();
    static volatile String status = "No autosave yet";
    private static AtomicFile current;
    private static ScheduledFuture<?> pending;
    private static long revision;
    private static boolean dirty;

    static synchronized void init(File file) {
        current = new AtomicFile(file);
    }
    static synchronized void edit() {
        if (current == null) return;
        dirty = true;
        revision++;
        status = "Saving…";
        if (pending == null) schedule(450);
    }
    private static void schedule(int delay) {
        pending = files.schedule(Recovery::write, delay, TimeUnit.MILLISECONDS);
    }
    static synchronized void flush() {
        if (!dirty) return;
        if (pending != null) pending.cancel(false);
        schedule(0);
    }
    private static void write() {
        long captured;
        synchronized (Recovery.class) {
            pending = null;
            if (!dirty) return;
            captured = revision;
        }
        try {
            byte[] data = Engine.save();
            if (data == null) {
                synchronized (Recovery.class) {
                    status = "Autosave waiting · finish recording";
                    if (pending == null) schedule(2000);
                }
                return;
            }
            FileOutputStream out = current.startWrite();
            try {
                out.write(data);
                out.getFD().sync();
                current.finishWrite(out);
            } catch (IOException e) {
                current.failWrite(out);
                throw e;
            }
            synchronized (Recovery.class) {
                if (revision == captured) {
                    dirty = false;
                    status = "Autosaved";
                }
            }
        } catch (IOException | RuntimeException e) {
            status = "Autosave failed · export a copy";
            Audio.notice = status;
        }
    }
}
