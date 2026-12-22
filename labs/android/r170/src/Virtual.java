package org.minimidi.crossing;
import android.media.midi.*;
import java.io.IOException;

// Virtual roles are exclusive with their USB counterparts. Closing a port
// retires its ticket before another client can play it.
public final class Virtual extends MidiDeviceService {
    static volatile Virtual active;
    static final int[] roles = {101, 104, 105, 106};
    private final Ports.Decoder[] in = new Ports.Decoder[4];
    private final boolean[] opened = new boolean[4];
    @Override
    public MidiReceiver[] onGetInputPortReceivers() {
        for (int i = 0; i < 4; i++) in[i] = new Ports.Decoder(roles[i], null);
        active = this;
        return in;
    }
    @Override
    public void onDeviceStatusChanged(MidiDeviceStatus state) {
        synchronized (Engine.class) {
            for (int i = 0; i < 4; i++) {
                boolean on = state.isInputPortOpen(i);
                if (opened[i] && !on && !Ports.usbOwns(roles[i])) {
                    in[i].reset();
                    if (Audio.live != null)
                        Ports.retire(roles[i], false);
                }
                opened[i] = on;
            }
        }
        Ports.refresh++;
    }
    @Override
    public void onDestroy() {
        synchronized (Engine.class) {
            if (active == this)
                active = null;
            for (int i = 0; i < 4; i++)
                if (opened[i] && Audio.live != null && !Ports.usbOwns(roles[i]))
                    Ports.retire(roles[i], false);
        }
        super.onDestroy();
    }
    static void send(int port, byte[] data, int length) throws IOException {
        Virtual v = active;
        if (v == null)
            return;
        MidiReceiver[] outputs = v.getOutputPortReceivers();
        if (outputs != null && port < outputs.length)
            outputs[port].send(data, 0, length);
    }
}
