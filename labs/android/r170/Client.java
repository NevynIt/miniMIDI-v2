package org.minimidi.client;

import android.app.*;
import android.content.*;
import android.media.midi.*;
import android.os.*;
import android.util.Log;
import java.io.*;

// Independent Android process. No permission to call the instrument's UI bridge.
public class Client extends Activity {
    private MidiDevice device;
    private final Handler timer = new Handler(Looper.getMainLooper());
    private volatile int lamps;
    @Override
    public void onCreate(Bundle b) {
        super.onCreate(b);
        MidiManager manager = getSystemService(MidiManager.class);
        for (MidiDeviceInfo info : manager.getDevices())
            if ("Crossing".equals(info.getProperties().getString(MidiDeviceInfo.PROPERTY_PRODUCT))) {
                manager.openDevice(info, d -> {
                    if (d == null) {
                        Log.e("R170", "open failed");
                        return;
                    }
                    device = d;
                    new Thread(this::play).start();
                }, timer);
                return;
            }
        Log.e("R170", "no virtual instrument");
    }
    private void play() {
        try (MidiInputPort keys = device.openInputPort(0); MidiInputPort piano = device.openInputPort(1);
             MidiInputPort panel = device.openInputPort(3);
             MidiOutputPort feedback = device.openOutputPort(1)) {
            feedback.connect(new MidiReceiver() {
                public void onSend(byte[] bytes, int off, int n, long t) {
                    lamps += n / 3;
                }
            });
            PowerManager power = getSystemService(PowerManager.class);
            Log.i("R170", "connected to Crossing virtual ports");
            for (int i = 0; i < 60 && power.isInteractive(); i++) Thread.sleep(500);
            Thread.sleep(800);
            Log.i("R170", "interactive=" + power.isInteractive() + " before notes");
            for (int i = 0; i < 3; i++) {
                keys.send(new byte[] {(byte) 144, 60}, 0, 2);
                keys.send(new byte[] {(byte) 248, 101, 64, 92}, 0, 4);
                Thread.sleep(360);
                keys.send(new byte[] {(byte) 128, 60, 37, 64, 55}, 0, 5);
                piano.send(new byte[] {(byte) 144, 68, 99}, 0, 3);
                Thread.sleep(340);
                piano.send(new byte[] {(byte) 128, 68, 0}, 0, 3);
                Thread.sleep(250);
            }
            panel.send(new byte[] {(byte) 144, 91, 127, (byte) 128, 91, 0}, 0, 6);
            Thread.sleep(950);
            panel.send(new byte[] {(byte) 144, 81, 127, (byte) 128, 81, 0}, 0, 6);
            keys.send(new byte[] {(byte) 144, 65, 99, (byte) 176, 64, 127}, 0, 6);
            Thread.sleep(400);
            Log.i("R170",
                "interactive=" + power.isInteractive() + " feedback packets=" + lamps
                    + " closing held key and pedal");
        } catch (Exception e) {
            Log.e("R170", "test failed", e);
        } finally {
            try {
                device.close();
            } catch (IOException ignored) {
            }
            timer.post(this::finish);
        }
    }
}
