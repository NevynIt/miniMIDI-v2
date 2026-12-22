package org.minimidi.portable;

import android.app.Activity;
import android.content.res.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.media.*;
import android.media.midi.MidiManager;
import android.os.*;
import android.view.*;
import android.widget.*;
import static org.minimidi.portable.Synth.*;

public final class ClassicActivity extends Activity {
    static final int INK=0xff10171c, WHITE=0xfff4f3ec, MINT=0xff86f4ca,
        ORANGE=0xffffb286, GREY=0xffa4b7c1, DARK=0xff23313a;
    static final String[] PAGES={"MIDI","Audio","Mixer","Scenes","Steps","Play","Voice","Files",
        "FX","Macros","Edit","32 steps","Pages","Name"};
    static final String[] NOTES={"C4","D","E","F","G","A","B","C5"};
    static final int[] PITCH={60,62,64,65,67,69,71,72};
    final Handler handler=new Handler(Looper.getMainLooper());
    Sound audio;
    Usb usb;
    AudioManager manager;
    AudioFocusRequest focus;
    TextView title,details,ports,meters;
    ProgressBar level;
    Button retry,band;
    LinearLayout root;
    boolean foreground, enabled;
    final Button[] pads=new Button[40];
    final byte[] frame=new byte[175];

    int dp(int value) { return Math.round(value*getResources().getDisplayMetrics().density); }
    LinearLayout row() {
        LinearLayout l=new LinearLayout(this);
        l.setOrientation(LinearLayout.HORIZONTAL);
        l.setGravity(Gravity.CENTER_VERTICAL);
        root.addView(l,new LinearLayout.LayoutParams(-1,-2));
        return l;
    }
    void add(LinearLayout l,View child,int height) {
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,height==0?-2:dp(height),1);
        p.setMargins(dp(3),dp(4),dp(3),dp(4));
        l.addView(child,p);
    }
    TextView text(LinearLayout l,String s,int color,int size,boolean bold) {
        TextView t=new TextView(this);
        t.setText(s); t.setTextSize(size); t.setTextColor(color);
        if(bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        add(l,t,0);
        return t;
    }
    GradientDrawable fill(int color) {
        GradientDrawable g=new GradientDrawable();
        g.setColor(color); g.setCornerRadius(dp(12));
        return g;
    }
    Button button(LinearLayout l,String s,int color,int h,View.OnClickListener action) {
        Button b=new Button(this);
        b.setSoundEffectsEnabled(false);
        b.setText(s); b.setAllCaps(false); b.setTextSize(h>70?21:15);
        b.setTypeface(Typeface.DEFAULT_BOLD);
        b.setTextColor(color==DARK?WHITE:INK);
        StateListDrawable skin=new StateListDrawable();
        skin.addState(new int[]{android.R.attr.state_pressed},fill(color==MINT?WHITE:MINT));
        skin.addState(new int[]{},fill(color));
        b.setBackground(skin);
        b.setPadding(dp(2),0,dp(2),0);
        b.setOnClickListener(action);
        add(l,b,h);
        return b;
    }
    void send(int event) { if(audio!=null) audio.synth.offer(event); }
    void pulse(int port,int n) {
        send(midi(port,144,n,99)); send(midi(port,128,n,0));
    }
    void key(LinearLayout l,int index, int height) {
        int n=PITCH[index];
        Button k=button(l,NOTES[index],WHITE,height,v -> {
            Sound s=audio;
            if(s==null)return;
            s.synth.offer(midi(0,144,n,98));
            handler.postDelayed(() -> s.synth.offer(midi(0,128,n,0)),320);
        });
        k.setOnTouchListener((v,e) -> {
            switch(e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    v.getParent().requestDisallowInterceptTouchEvent(true);
                    v.setPressed(true);
                    send(midi(0,144,n,98));
                    break;
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_CANCEL:
                    v.setPressed(false);
                    send(midi(0,128,n,0));
                    break;
            }
            return true;
        });
    }
    @Override public void onCreate(Bundle saved) {
        super.onCreate(saved);
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        manager=getSystemService(AudioManager.class);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        layout();
    }
    @SuppressWarnings("deprecation") void layout() {
        boolean wide=getResources().getConfiguration().screenWidthDp>=600;
        ScrollView scroll=new ScrollView(this);
        scroll.setBackgroundColor(INK);
        scroll.setOnApplyWindowInsetsListener((v,i)->{
            v.setPadding(i.getSystemWindowInsetLeft(),i.getSystemWindowInsetTop(),
                i.getSystemWindowInsetRight(),i.getSystemWindowInsetBottom());
            return i;
        });
        root=new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(15),dp(wide?6:20),dp(15),dp(16));
        scroll.addView(root);
        LinearLayout brand=row();
        text(brand,"miniMIDI",MINT,24,true);
        title=text(brand,"Live",WHITE,19,true);
        title.setGravity(Gravity.END);
        details=text(row(),"Tap a key or play the eight-bar demo.",GREY,14,false);
        level=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        level.setMax(32768);
        level.setProgressTintList(ColorStateList.valueOf(MINT));
        add(row(),level,12);
        text(row(),"Compact mode • WebView unavailable",ORANGE,14,false);
        retry=button(row(),"Enable sound",MINT,48,v->{enabled=true;start();});
        if(audio!=null)retry.setVisibility(View.GONE);
        LinearLayout first=row();
        button(first,"Eight bars",MINT,50,v->send(SHOW));
        band=button(first,"Play band",DARK,50,v->pulse(1,91));
        LinearLayout second=wide?first:row();
        button(second,"Stop",DARK,50,v->pulse(1,81));
        button(second,"Panic",ORANGE,50,v->send(RESET));
        LinearLayout notes=null;
        for(int i=0;i<8;i++) {
            if(i==0 || (!wide && i==4)) notes=row();
            key(notes,i,wide?80:92);
        }
        LinearLayout pick=row();
        button(pick,"Pages",DARK,44,v->pulse(1,98));
        button(pick,"Drums",DARK,44,v->send(midi(3,0,5,0)));
        button(pick,"Mixer",DARK,44,v->send(midi(3,0,2,0)));
        for(int r=4;r>=0;--r){
            LinearLayout strip=row();
            for(int i=0;i<8;i++){
                final int n=r*8+i;
                Button b=pads[n]=button(strip,""+(33-r*8+i),DARK,40,v->pulse(1,n));
                b.setTextSize(12);
                b.setOnTouchListener((v,e)->{
                    int a=e.getActionMasked();
                    if(a==MotionEvent.ACTION_DOWN){
                        v.getParent().requestDisallowInterceptTouchEvent(true);
                        send(midi(1,144,n,127));
                    }
                    if(a==MotionEvent.ACTION_UP||a==MotionEvent.ACTION_CANCEL)send(midi(1,128,n,0));
                    return true;
                });
            }
        }
        ports=text(row(),"USB MIDI",MINT,16,true);
        meters=text(row(),"",GREY,13,false);
        text(row(),"Stop ends playback. Panic reloads the instrument and clears edits.",GREY,13,false);
        setContentView(scroll);
    }
    @Override public void onConfigurationChanged(Configuration next) {
        super.onConfigurationChanged(next);
        for(int n:PITCH) send(midi(0,128,n,0));
        layout();
    }
    final Runnable tick=new Runnable() {
        public void run() {
            if(audio==null)return;
            if(audio.failure!=null) { halt(audio.failure); return; }
            int state=audio.status, mode=state>>>28;
            title.setText(mode==2?"Bar "+((state>>24)&15)+" / 8":mode==1?"Playing":mode==3?"Panic":"Live");
            band.setText(mode==1?"Pause band":mode==3?"Resume":"Play band");
            details.setText(mode==2?"Demo • Stop to play keys":mode==3?"Press Resume to rearm the APC":
                PAGES[(state>>16)&255]+"   /   48 kHz stereo   /   Tap a key");
            level.setProgress(audio.peak);
            if(audio.copyTo(frame))for(int i=0;i<165;i+=3){
                int n=frame[i+1]&255;
                if(n<40)pads[n].setTextColor(frame[i+2]!=0?MINT:GREY);
            }
            ports.setText(usb.label);
            meters.setText("Keys "+usb.keyBytes+" B   •   Panel "+usb.panelBytes+
                " B   •   LEDs "+usb.ledPackets+"   •   Underruns "+audio.underruns);
            handler.postDelayed(this,75);
        }
    };
    void start() {
        if(!foreground || audio!=null)return;
        focus=new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(Sound.ATTRS)
            .setOnAudioFocusChangeListener(change -> {
                if(change<0)halt("Audio interrupted. Tap Retry.");
            },handler).build();
        if(manager.requestAudioFocus(focus)!=AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            halt("Audio busy. Tap Retry."); return;
        }
        retry.setVisibility(View.GONE);
        audio=new Sound();
        usb=new Usb(audio,getSystemService(MidiManager.class));
        audio.start();
        handler.post(tick);
    }
    void halt(String message) {
        handler.removeCallbacks(tick);
        if(audio!=null) {
            audio.running=false;
            usb.stop(); usb=null;
            audio=null;
        }
        if(focus!=null) { manager.abandonAudioFocusRequest(focus); focus=null; }
        title.setText("Paused");
        details.setText(message);
        level.setProgress(0); meters.setText(""); ports.setText("USB paused");
        retry.setVisibility(View.VISIBLE);
    }
    @Override protected void onResume() { super.onResume(); foreground=true; if(enabled)start(); }
    @Override protected void onPause() { foreground=false; halt("Paused"); super.onPause(); }
}
