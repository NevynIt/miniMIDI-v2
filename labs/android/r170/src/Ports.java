package org.minimidi.crossing;

import android.content.*;
import android.hardware.usb.UsbDevice;
import android.media.midi.*;
import android.os.*;
import java.io.*;
import java.util.*;

@SuppressWarnings("deprecation")
final class Ports extends MidiManager.DeviceCallback {
    private final MidiManager manager;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final SharedPreferences prefs;
    private final Map<Integer, Link> links = new HashMap<>();
    private static final Link[] owner = new Link[107]; // guarded by Engine.class
    static volatile int refresh;
    volatile String summary = "No USB MIDI";
    private volatile boolean running = true;
    static int epoch;
    static boolean usbOwns(int role) {
        return owner[role] != null;
    }
    static void retire(int role, boolean usb) {
        if (role >= 105) {
            Engine.cmd(20, 105, usb ? 1 : 0, 0);
            Engine.cmd(20, 106, usb ? 1 : 0, 0);
        } else
            Engine.cmd(20, role, usb ? 1 : 0, 0);
        refresh++;
    }
    // Preserve running status across Android packet boundaries. Realtime
    // events may interrupt a partially received message.
    static final class Decoder extends MidiReceiver {
        final int role;
        final Link source;
        int code, first = -1, seen;
        Decoder(int r, Link link) {
            role = r;
            source = link;
        }
        void reset() {
            code = 0;
            first = -1;
            seen = epoch;
        }
        void emit(int status, int a, int b) {
            Audio audio = Audio.live;
            if (audio == null || owner[role] != source)
                return;
            if (role != 101 && status >= 240)
                return;
            if (!Engine.cmd(role, status, a, b))
                Audio.notice = Engine.message();
            else if (role == 106 || role == 104) Recovery.edit();
            audio.midi();
        }
        @Override
        public void onSend(byte[] bytes, int off, int n, long timestamp) {
            synchronized (Engine.class) {
                if (seen != epoch)
                    reset();
                if (Audio.live == null || owner[role] != source)
                    return;
                for (int i = off; i < off + n; i++) {
                    int b = bytes[i] & 255;
                    if (b >= 248) {
                        emit(b, 0, 0);
                        continue;
                    }
                    if (b >= 128) {
                        first = -1;
                        code = b;
                        if (b == 246)
                            emit(b, 0, 0);
                        if (b >= 240 && b != 241 && b != 242 && b != 243)
                            code = 0;
                    } else if (code != 0) {
                        if ((code & 224) == 192 || code == 241 || code == 243) {
                            emit(code, b, 0);
                            if (code >= 240)
                                code = 0;
                        } else if (first < 0)
                            first = b;
                        else {
                            emit(code, first, b);
                            first = -1;
                            if (code >= 240)
                                code = 0;
                        }
                    }
                }
            }
        }
    }
    static final class Link {
        final int role, id;
        MidiDevice device;
        MidiOutputPort keys, panel;
        MidiInputPort out;
        Link(int id, int role) {
            this.id = id;
            this.role = role;
        }
        void close() {
            synchronized (Engine.class) {
                if (owner[role] == this) {
                    owner[role] = null;
                    if (role == 105)
                        owner[106] = null;
                    retire(role, false);
                }
            }
            for (Closeable c : new Closeable[] {keys, panel, out, device})
                if (c != null)
                    try {
                        c.close();
                    } catch (IOException ignored) {
                    }
        }
    }
    Ports(Context context) {
        manager = context.getSystemService(MidiManager.class);
        prefs = context.getSharedPreferences("ports", 0);
        if (manager != null) {
            manager.registerDeviceCallback(this, ui);
            scan();
        } else
            summary = "Android MIDI unavailable";
        new Thread(this::output, "Crossing MIDI out").start();
    }
    private static String key(MidiDeviceInfo i) {
        UsbDevice u = i.getProperties().getParcelable(MidiDeviceInfo.PROPERTY_USB_DEVICE);
        return u != null ? u.getVendorId() + ":" + u.getProductId()
                         : i.getProperties().getString(MidiDeviceInfo.PROPERTY_MANUFACTURER, "") + " / "
                + i.getProperties().getString(MidiDeviceInfo.PROPERTY_PRODUCT, "USB MIDI");
    }
    private List<MidiDeviceInfo> devices() {
        List<MidiDeviceInfo> devices = new ArrayList<>();
        if (manager != null)
            for (MidiDeviceInfo d : manager.getDevices())
                if (d.getType() == MidiDeviceInfo.TYPE_USB && d.getOutputPortCount() > 0)
                    devices.add(d);
        return devices;
    }
    private static String roleName(int role) {
        return role == 101 ? "Keys" : role == 104 ? "P85" : role == 105 ? "APC B" : "Unassigned";
    }
    void choose(int id, int role) {
        if (!running || !(role == 0 || role == 101 || role == 104 || role == 105))
            return;
        for (MidiDeviceInfo d : devices())
            if (d.getId() == id) {
                Link old = links.remove(id);
                if (old != null)
                    old.close();
                prefs.edit().putInt(key(d), role).apply();
                if (role != 0)
                    connect(d, role);
                describe();
                return;
            }
        Audio.notice = "USB device not found";
    }
    private void scan() {
        if (!running)
            return;
        List<MidiDeviceInfo> all = devices();
        for (MidiDeviceInfo d : all) {
            if (links.containsKey(d.getId()))
                continue;
            int count = 0;
            for (MidiDeviceInfo other : all)
                if (key(other).equals(key(d)))
                    count++;
            int role = prefs.getInt(key(d), key(d).equals("2536:78") ? 105 : 0);
            if (count == 1 && role != 0)
                connect(d, role);
        }
        describe();
    }
    private void describe() {
        StringBuilder text = new StringBuilder();
        for (MidiDeviceInfo d : devices()) {
            Link l = links.get(d.getId());
            text.append("#")
                .append(d.getId())
                .append(" ")
                .append(key(d))
                .append(" · ")
                .append(d.getOutputPortCount())
                .append(" in / ")
                .append(d.getInputPortCount())
                .append(" out · ")
                .append(l == null          ? "Select role by ID"
                        : l.device == null ? "Opening"
                                           : roleName(l.role))
                .append("\n");
        }
        summary = text.length() == 0 ? "USB MIDI absent" : text.toString();
    }
    static long pianoId() {
        synchronized (Engine.class) {
            Link link = owner[104];
            if (link == null)
                return 0;
            UsbDevice u =
                link.device.getInfo().getProperties().getParcelable(MidiDeviceInfo.PROPERTY_USB_DEVICE);
            return u == null ? 0 : ((long) u.getVendorId() << 48) | ((long) u.getProductId() << 32);
        }
    }
    private void connect(MidiDeviceInfo info, int role) {
        for (Link l : links.values())
            if (l.role == role) {
                Audio.notice = "Role busy · unassign the other device";
                return;
            }
        Link link = new Link(info.getId(), role);
        links.put(link.id, link);
        manager.openDevice(info, d -> {
            if (!running || links.get(link.id) != link) {
                if (d != null)
                    try {
                        d.close();
                    } catch (IOException ignored) {
                    }
                return;
            }
            try {
                if (d == null)
                    throw new IOException();
                link.device = d;
                link.keys = d.openOutputPort(0);
                if (link.keys == null)
                    throw new IOException();
                if (role == 105) {
                    if (info.getOutputPortCount() < 2 || (link.panel = d.openOutputPort(1)) == null)
                        throw new IOException();
                }
                int number = role == 105 ? 1 : 0;
                if (info.getInputPortCount() > number)
                    link.out = d.openInputPort(number);
                synchronized (Engine.class) {
                    retire(role, true);
                    owner[role] = link;
                    if (role == 105)
                        owner[106] = link;
                }
                if (role == 104 && pianoId() != 0) {
                    long id = pianoId();
                    String profile = prefs.getString("piano" + id, null);
                    if (profile != null && !Engine.restore(android.util.Base64.decode(profile, 0), id))
                        Audio.notice = "Saved profile unavailable · using project";
                }
                link.keys.connect(new Decoder(role, link));
                if (link.panel != null)
                    link.panel.connect(new Decoder(106, link));
                if (link.out == null)
                    Audio.notice = "USB input active · no feedback port";
            } catch (RuntimeException | IOException e) {
                links.remove(link.id);
                link.close();
                Audio.notice = "USB busy or required port missing";
            }
            describe();
        }, ui);
    }
    @Override
    public void onDeviceAdded(MidiDeviceInfo d) {
        if (d.getType() == MidiDeviceInfo.TYPE_USB)
            scan();
    }
    @Override
    public void onDeviceRemoved(MidiDeviceInfo d) {
        Link link = links.remove(d.getId());
        if (link != null) {
            link.close();
            Audio.notice = "Disconnected " + roleName(link.role);
        }
        describe();
    }
    static void send(int index, byte[] msg, int n) throws IOException {
        Link dest;
        synchronized (Engine.class) {
            dest = owner[index == 0 ? 101 : index == 1 ? 105 : 104];
        }
        if (index <= 2 && dest != null && dest.out != null)
            dest.out.send(msg, 0, n);
        Virtual.send(index, msg, n);
    }
    static void silence() {
        byte[] all = new byte[96];
        for (int i = 0; i < 16; i++) {
            all[6 * i] = all[6 * i + 3] = (byte) (176 + i);
            all[6 * i + 1] = 64;
            all[6 * i + 4] = 123;
        }
        for (int i = 0; i < 16; i++)
            if (i != 1)
                try {
                    send(i, all, all.length);
                } catch (IOException ignored) {
                }
    }
    private void output() {
        int[] msgs = new int[512], state = new int[320];
        byte[] packet = new byte[3], lamps = new byte[293], old = new byte[293], delta = new byte[165];
        int last = -1;
        while (running) {
            try {
                Thread.sleep(24);
            } catch (InterruptedException ex) {
                return;
            }
            if (!running)
                return;
            try {
                int count = Engine.drain(msgs);
                for (int i = 0; i < count; i++) {
                    int x = msgs[i], s = x >> 16 & 255;
                    packet[0] = (byte) s;
                    packet[1] = (byte) (x >> 8);
                    packet[2] = (byte) x;
                    send(x >>> 24, packet,
                        s >= 248 || s == 246                           ? 1
                            : (s & 224) == 192 || s == 241 || s == 243 ? 2
                                                                       : 3);
                }
                Engine.view(state, lamps, 1);
                int n = 0, gen = refresh;
                for (int j = 0; j < 220; j += 4)
                    if (last != gen || old[j + 3] != lamps[j + 3]) {
                        System.arraycopy(lamps, j + 1, delta, n, 3);
                        n += 3;
                    }
                if (n > 0)
                    send(1, delta, n);
                System.arraycopy(lamps, 0, old, 0, 293);
                last = gen;
            } catch (IOException | RuntimeException ex) {
                Audio.notice = "MIDI output interrupted";
            }
        }
    }
    void close() {
        running = false;
        if (manager != null)
            manager.unregisterDeviceCallback(this);
        silence();
        for (Link link : links.values()) link.close();
        links.clear();
        synchronized (Engine.class) {
            epoch++;
        }
    }
}
