package org.minimidi.portable;
import android.hardware.usb.UsbDevice;
import android.media.midi.*;
import android.os.*;
import java.io.*;
import java.util.*;
import java.util.function.Consumer;
import org.json.JSONObject;

@SuppressWarnings("deprecation")  // Byte-stream APIs shared by API 26 and later.
final class Usb extends MidiManager.DeviceCallback {
    private final Sound audio;
    private final MidiManager manager;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private MidiDevice device;
    private MidiOutputPort keys, panel;
    private MidiInputPort lights;
    private volatile int generation;
    private boolean active;
    volatile String label="Connect a USB MIDI keyboard";
    volatile int keyBytes, panelBytes, ledPackets;

    private final Consumer<String> js;
    private boolean identified, wrapped;
    private volatile int route;

    Usb(Sound a, MidiManager m) { this(a,m,null); }
    Usb(Sound a, MidiManager m, Consumer<String> web) {
        js=web;
        audio=a;
        manager=m;
        if(m==null) { label="USB MIDI unavailable"; return; }
        try {
            m.registerDeviceCallback(this,ui);
            active=true;
            scan();
        } catch(RuntimeException e) { label="USB MIDI unavailable"; }
    }
    public void onDeviceAdded(MidiDeviceInfo info) { if(active && usb(info)) scan(); }
    public void onDeviceRemoved(MidiDeviceInfo info) { if(active && usb(info)) scan(); }
    private static boolean usb(MidiDeviceInfo info) {
        return info.getType()==MidiDeviceInfo.TYPE_USB && info.getOutputPortCount()>0;
    }
    private static boolean isApc(MidiDeviceInfo info) {
        Bundle b=info.getProperties();
        UsbDevice u=b.getParcelable(MidiDeviceInfo.PROPERTY_USB_DEVICE);
        if(u!=null) return u.getVendorId()==0x09e8 && u.getProductId()==0x004e;
        String s=(b.getString(MidiDeviceInfo.PROPERTY_PRODUCT,"")+" "+
                b.getString(MidiDeviceInfo.PROPERTY_NAME,"")).toLowerCase(Locale.ROOT).replaceAll("[^a-z0-9]","");
        return s.contains("apckey25mk2");
    }
    private void scan() {
        detach();
        int token=generation;
        label="Connect a USB MIDI keyboard";
        try {
            MidiDeviceInfo selected=null;
            for(MidiDeviceInfo info:manager.getDevices()) if(usb(info)) {
                selected=info;
                if(isApc(info)) break;
            }
            if(selected==null) return;
            final boolean apc=isApc(selected);
            label="Opening USB MIDI…";
            manager.openDevice(selected,d -> {
                if(token!=generation || !active) { close(d); return; }
                if(d==null) { label="MIDI busy • reconnect USB"; return; }
                device=d;
                try {
                    keys=listen(d,0,token);
                    if(apc && d.getInfo().getOutputPortCount()>=2) panel=listen(d,1,token);
                    if(apc && d.getInfo().getInputPortCount()>=2) lights=d.openInputPort(1);
                    label=(apc?"APC":"USB MIDI")+" • "+(keys==null?"keys unavailable":"keys")
                        +(apc?(panel==null?" • no panel":" • panel")+(lights==null?" • no LEDs":" • LEDs"):"");
                    if(!apc && keys!=null && js!=null) identify(d.getInfo());
                    if(lights!=null) sendLights(lights,token);
                } catch(RuntimeException e) { detach(); label="MIDI open failed • reconnect USB"; }
            },ui);
        } catch(RuntimeException e) { label="MIDI unavailable • reconnect USB"; }
    }
    private void identify(MidiDeviceInfo info) {
        UsbDevice u=info.getProperties().getParcelable(MidiDeviceInfo.PROPERTY_USB_DEVICE);
        if(u==null || u.getVendorId()==0) return; // Stay on the default route without a stable ID.
        String id=String.format(Locale.ROOT,"%04x:%04x",u.getVendorId(),u.getProductId());
        String name=u.getProductName();
        if(name==null || name.isEmpty()) name=info.getProperties().getString(MidiDeviceInfo.PROPERTY_NAME,id);
        synchronized(audio.synth) { identified=true; }
        js.accept("window.wrapDevice&&window.wrapDevice("+JSONObject.quote(id)+","+JSONObject.quote(name)+")");
    }
    void wrap(boolean on) {
        synchronized(audio.synth) {
            if(!identified || wrapped==on) return;
            route++;
            wrapped=on;
            audio.synth.offer(Synth.RESET);
        }
    }
    private MidiOutputPort listen(MidiDevice d, int index, int token) {
        MidiOutputPort port=d.openOutputPort(index);
        if(port!=null) port.connect(new MidiReceiver() {
            final Synth.Decoder decoder=new Synth.Decoder(audio.synth,index) {
                @Override void emit(int status,int n,int v) {
                    if(!wrapped) { super.emit(status,n,v); return; }
                    int epoch=route;
                    ui.post(()-> {
                        if(epoch==route && token==generation)
                            js.accept("window.wrapInput&&window.wrapInput("+status+","+n+","+v+")");
                    });
                }
            };
            public void onSend(byte[] bytes,int offset,int count,long time) {
                synchronized(audio.synth) {
                    if(token!=generation) return;
                    if(index==0) keyBytes+=count; else panelBytes+=count;
                    decoder.parse(bytes,offset,count);
                }
            }
        });
        return port;
    }
    // Never block the AudioTrack writer on MIDI or Android binder calls.
    private void sendLights(MidiInputPort out,int token) {
        new Thread(() -> {
            byte[] prior=new byte[165], frame=new byte[165], delta=new byte[165];
            try {
                while(token==generation) {
                    if(audio.copyTo(frame)) {
                        int n=0;
                        for(int i=0;i<165;i+=3) {
                            if(frame[i]==prior[i] && frame[i+2]==prior[i+2]) continue;
                            System.arraycopy(frame,i,delta,n,3);
                            n+=3;
                        }
                        if(n>0) {
                            out.send(delta,0,n);
                            if(token==generation) ledPackets+=n/3;
                            System.arraycopy(frame,0,prior,0,165);
                        }
                    }
                    Thread.sleep(20);
                }
            } catch(IOException | RuntimeException e) {
                ui.post(() -> { if(token==generation) label="APC • LED send failed"; });
            } catch(InterruptedException ignored) {}
        },"APC lights").start();
    }
    private static void close(Closeable port) {
        try { if(port!=null) port.close(); } catch(IOException | RuntimeException ignored) {}
    }
    private void detach() {
        synchronized(audio.synth) {
            generation++;
            identified=wrapped=false;
            if(device!=null) audio.synth.offer(Synth.RESET);
        }
        if(js!=null) js.accept("window.wrapDevice&&window.wrapDevice('','')");
        close(keys); close(panel); close(lights); close(device);
        keys=null; panel=null; lights=null; device=null;
        keyBytes=panelBytes=ledPackets=0;
    }
    void stop() {
        if(active) {
            active=false;
            manager.unregisterDeviceCallback(this);
        }
        detach();
    }
}
