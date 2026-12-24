package org.minimidi.crossing;

import android.app.*;
import android.content.*;
import android.media.*;
import android.os.*;
import java.io.*;
import java.util.concurrent.atomic.AtomicInteger;

// One playback session. Activity recreation never owns an AudioTrack.
public final class Audio extends Service {
    private static final AudioAttributes ATTRS = new AudioAttributes.Builder()
                                                     .setUsage(AudioAttributes.USAGE_MEDIA)
                                                     .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                                                     .build();
    private static final String CHANNEL = "crossing.player";
    static volatile Audio live;
    static volatile boolean muted;
    private volatile boolean interrupted;
    private volatile int output;
    static volatile String notice = "Ready";
    static volatile int peak, underruns;
    static final AtomicInteger flush = new AtomicInteger();
    private AudioFocusRequest focus;
    private PowerManager.WakeLock wake;
    private Thread writer;
    private volatile int high, blocks, darkBlocks, darkPeak, darkEvents;
    private volatile boolean running;
    private PowerManager power;
    private Ports ports;
    private final Handler ui = new Handler(Looper.getMainLooper());
    static void enable(Context context, boolean on) {
        Intent service = new Intent(context, Audio.class);
        if (on)
            context.startForegroundService(service);
        else
            context.stopService(service);
    }
    static void panic() {
        Engine.cmd(1, 0, 0, 0);
        flush.incrementAndGet();
        Ports.silence();
    }
    static String endpoints() {
        Audio a = live;
        return a == null ? "Enable sound for MIDI discovery" : a.ports.summary;
    }
    static void assign(int id, int role) {
        Audio a = live;
        if (a != null)
            a.ports.choose(id, role);
    }
    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
    @Override
    public int onStartCommand(Intent intent, int flags, int id) {
        if (intent == null || "end".equals(intent.getAction())) {
            stopSelf();
            return START_NOT_STICKY;
        }
        if (running)
            return START_NOT_STICKY;
        NotificationManager nm = getSystemService(NotificationManager.class);
        nm.createNotificationChannel(
            new NotificationChannel(CHANNEL, "Instrument", NotificationManager.IMPORTANCE_LOW));
        PendingIntent stop = PendingIntent.getService(
            this, 0, new Intent(this, Audio.class).setAction("end"), PendingIntent.FLAG_IMMUTABLE);
        PendingIntent show = PendingIntent.getActivity(
            this, 0, new Intent(this, Main.class).addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP), PendingIntent.FLAG_IMMUTABLE);
        startForeground(1,
            new Notification.Builder(this, CHANNEL)
                .setSmallIcon(R.drawable.icon)
                .setContentTitle("miniMIDI Crossing")
                .setContentText("Native instrument active")
                .setContentIntent(show)
                .setOngoing(true)
                .addAction(new Notification.Action.Builder(null, "End session", stop).build())
                .build());
        focus = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                    .setAudioAttributes(ATTRS)
                    .setOnAudioFocusChangeListener(change -> {
                        interrupted = change < 0;
                        notice = interrupted ? "Audio focus lost · output silent" : "Audio focus restored";
                    })
                    .build();
        if (getSystemService(AudioManager.class).requestAudioFocus(focus)
            != AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            notice = "Audio focus unavailable";
            stopSelf();
            return START_NOT_STICKY;
        }
        power = getSystemService(PowerManager.class);
        wake = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "miniMIDI:Crossing");
        wake.acquire();
        ports = new Ports(this);
        Engine.cmd(0, 1, 0, 0);
        running = true;
        live = this;
        notice = "Ready · touch or connect MIDI";
        writer = new Thread(this::stream, "Crossing PCM");
        writer.start();
        return START_NOT_STICKY;
    }
    private void stream() {
        AudioTrack track = null;
        try {
            android.os.Process.setThreadPriority(android.os.Process.THREAD_PRIORITY_AUDIO);
            int min = AudioTrack.getMinBufferSize(
                48000, AudioFormat.CHANNEL_OUT_STEREO, AudioFormat.ENCODING_PCM_16BIT);
            if (min <= 0)
                throw new IllegalStateException();
            track = new AudioTrack.Builder()
                        .setAudioAttributes(ATTRS)
                        .setAudioFormat(new AudioFormat.Builder()
                                            .setSampleRate(48000)
                                            .setChannelMask(AudioFormat.CHANNEL_OUT_STEREO)
                                            .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
                                            .build())
                        .setPerformanceMode(AudioTrack.PERFORMANCE_MODE_LOW_LATENCY)
                        .setBufferSizeInBytes(Math.max(min, 5760))
                        .build();
            short[] pcm = new short[960];
            int epoch = flush.get();
            track.play();
            while (running) {
                if (flush.get() != epoch) {
                    epoch = flush.get();
                    track.pause();
                    track.flush();
                    track.play();
                    peak = 0;
                }
                int level = Engine.render(pcm);
                if (level < 0)
                    throw new IllegalStateException();
                if (muted || interrupted)
                    java.util.Arrays.fill(pcm, (short) 0);
                int writtenPeak = 0;
                for (short sample : pcm)
                    writtenPeak = Math.max(writtenPeak, Math.abs((int) sample));
                output = writtenPeak;
                blocks++;
                high = Math.max(high, level);
                peak = Math.max(level, peak * 91 / 100);
                if (!power.isInteractive()) {
                    darkBlocks++;
                    darkPeak = Math.max(darkPeak, level);
                }
                underruns = track.getUnderrunCount();
                int at = 0;
                while (running && epoch == flush.get() && at < pcm.length) {
                    int n = track.write(pcm, at, pcm.length - at, AudioTrack.WRITE_BLOCKING);
                    if (n <= 0)
                        throw new IllegalStateException();
                    at += n;
                }
            }
        } catch (RuntimeException ex) {
            notice = "Audio unavailable · tap Enable to retry";
            ui.post(this::stopSelf);
        } finally {
            if (track != null)
                track.release();
        }
    }
    void midi() {
        if (!power.isInteractive())
            darkEvents++;
    }
    @Override
    protected void dump(FileDescriptor fd, PrintWriter w, String[] args) {
        int[] s = Engine.state();
        w.println("running=" + running + " interactive=" + power.isInteractive()
            + " wake=" + (wake != null && wake.isHeld()) + " blocks=" + blocks + " peak=" + high
            + " darkBlocks=" + darkBlocks + " darkPeak=" + darkPeak + " darkMidi=" + darkEvents
            + " frame=" + s[0] + " events=" + s[31] + " underruns=" + underruns + " playing=" + s[6]
            + " panic=" + s[2] + " enabledSlots=" + s[3] + " muted=" + muted + " output=" + output
            + " rows=" + s[36] + " preset=" + s[256] + " volume=" + s[322] + " step=" + s[7]);
    }
    @Override
    public void onDestroy() {
        live = null;
        muted = false;
        running = false;
        if (ports != null)
            ports.close();
        Engine.cmd(0, 0, 0, 0);
        Recovery.flush();
        if (writer != null)
            try {
                writer.join(600);
            } catch (InterruptedException ex) {
                Thread.currentThread().interrupt();
            }
        peak = 0;
        if (wake != null && wake.isHeld())
            wake.release();
        if (focus != null)
            getSystemService(AudioManager.class).abandonAudioFocusRequest(focus);
        stopForeground(true);
        super.onDestroy();
    }
}
