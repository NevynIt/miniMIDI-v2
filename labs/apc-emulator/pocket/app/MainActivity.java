package org.minimidi.portable;

import android.app.Activity;
import android.content.Intent;
import android.media.*;
import android.media.midi.MidiManager;
import android.net.Uri;
import android.os.*;
import android.util.Base64;
import android.view.*;
import android.webkit.*;
import java.io.*;
import org.json.JSONObject;

public final class MainActivity extends Activity {
    private static final String HOME="https://pocket.invalid/";
    final Handler handler=new Handler(Looper.getMainLooper());
    volatile Sound audio;
    volatile byte[] sample;
    volatile Usb usb;
    AudioManager manager;
    AudioFocusRequest focus;
    WebView page;
    boolean foreground, wanted;
    ValueCallback<Uri[]> chooser;
    final byte[] frame=new byte[248];
    private boolean leaving;
    private void compact(){
        if(leaving || isFinishing() || isDestroyed())return;
        leaving=true;
        wanted=false;
        halt("");
        if(page!=null){
            ((ViewGroup)page.getParent()).removeView(page);
            page.destroy();
            page=null;
        }
        startActivity(new Intent(this,ClassicActivity.class));
        finish();
    }
    final Runnable fallback=this::compact;
    final class Bridge {
        @JavascriptInterface public void ready(){ handler.removeCallbacks(fallback); }
        @JavascriptInterface public void enable(boolean on) {
            handler.post(()->{ if(leaving)return; wanted=on; if(on) start(); else halt(""); });
        }
        @JavascriptInterface public void wrap(boolean on) {
            Usb current=usb;
            if(current!=null) current.wrap(on);
        }
        @JavascriptInterface public void event(int word) {
            Sound a=audio;
            if(a!=null && (word==-1 || word==-2 || (word>>>24)<=3)) a.synth.offer(word);
        }
        @JavascriptInterface public boolean load(String text) {
            if(text==null || text.length()>2560000) return false;
            try {
                byte[] bytes=Base64.decode(text,Base64.NO_WRAP);
                if(bytes.length>1920000 || bytes.length%2!=0)return false;
                sample=bytes;
                Sound a=audio;
                if(a!=null)a.sample=bytes;
                return true;
            } catch(IllegalArgumentException ex) { return false; }
        }
    }
    @Override @SuppressWarnings("deprecation") protected void onCreate(Bundle b) {
        super.onCreate(b);
        manager=getSystemService(AudioManager.class);
        try { page=new WebView(this); }
        catch(RuntimeException e) { compact(); return; }
        page.setBackgroundColor(0xff11151b);
        page.setOnApplyWindowInsetsListener((v,i)->{
            v.setPadding(i.getSystemWindowInsetLeft(),i.getSystemWindowInsetTop(),
                i.getSystemWindowInsetRight(),i.getSystemWindowInsetBottom());
            return i;
        });
        WebSettings s=page.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setAllowFileAccess(false);
        s.setAllowContentAccess(true);
        s.setBlockNetworkLoads(true);
        page.addJavascriptInterface(new Bridge(),"Pocket");
        page.setWebViewClient(new WebViewClient() {
            @Override public boolean onRenderProcessGone(WebView view,RenderProcessGoneDetail detail){
                compact();
                return true;
            }
            @Override public boolean shouldOverrideUrlLoading(WebView v, WebResourceRequest r){ return true; }
            @Override public WebResourceResponse shouldInterceptRequest(WebView v, WebResourceRequest r) {
                return new WebResourceResponse("text/plain","UTF-8",new ByteArrayInputStream(new byte[0]));
            }
        });
        page.setWebChromeClient(new WebChromeClient(){
            @Override public boolean onShowFileChooser(WebView v,ValueCallback<Uri[]> cb,FileChooserParams p){
                if(chooser!=null) return false;
                chooser=cb;
                Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("audio/*");
                try { startActivityForResult(i,42); }
                catch(android.content.ActivityNotFoundException e){ chooser=null;cb.onReceiveValue(null); }
                return true;
            }
        });
        setContentView(page);
        handler.postDelayed(fallback,30000);
        try(InputStream in=getAssets().open("index.html")) {
            ByteArrayOutputStream bytes=new ByteArrayOutputStream();
            byte[] buf=new byte[8192];
            int len;
            while((len=in.read(buf))!=-1) bytes.write(buf,0,len);
            page.loadDataWithBaseURL(HOME,bytes.toString("UTF-8"),"text/html","UTF-8",null);
        } catch(IOException e) { throw new IllegalStateException(e); }
    }
    @Override protected void onActivityResult(int request,int result,Intent data) {
        super.onActivityResult(request,result,data);
        if(request==42 && chooser!=null) {
            Uri uri=result==RESULT_OK && data!=null ? data.getData():null;
            chooser.onReceiveValue(uri!=null && "content".equals(uri.getScheme()) ? new Uri[]{uri}:null);
            chooser=null;
        }
    }
    void js(String script) { if(page!=null)page.evaluateJavascript(script,null); }
    final Runnable tick=new Runnable() {
        public void run() {
            if(audio==null)return;
            if(audio.failure!=null) { halt(audio.failure); return; }
            if(audio.copyTo(frame))js("window.frameIn&&frameIn("+audio.status+",'"+
                Base64.encodeToString(frame,Base64.NO_WRAP)+"',"+JSONObject.quote(usb.label)+","+audio.underruns+")");
            handler.postDelayed(this,55);
        }
    };
    void start() {
        if(!foreground || audio!=null)return;
        focus=new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
            .setAudioAttributes(Sound.ATTRS)
            .setOnAudioFocusChangeListener(change -> {
                if(change<0)halt("Audio interrupted. Enable sound again.");
            },handler).build();
        if(manager.requestAudioFocus(focus)!=AudioManager.AUDIOFOCUS_REQUEST_GRANTED) {
            halt("Audio busy. Try again."); return;
        }
        audio=new Sound();
        audio.sample=sample;
        usb=new Usb(audio,getSystemService(MidiManager.class),this::js);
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
        if(!message.isEmpty()) {
            wanted=false;
            js("window.paused&&paused("+JSONObject.quote(message)+")");
        }
    }
    @Override protected void onResume() { super.onResume(); foreground=true; if(wanted)start(); }
    @Override protected void onPause() {
        foreground=false;
        halt(chooser==null?"Sound paused":"");
        super.onPause();
    }
    @Override protected void onDestroy() {
        if(chooser!=null)chooser.onReceiveValue(null);
        handler.removeCallbacksAndMessages(null);
        if(page!=null){page.removeJavascriptInterface("Pocket"); page.destroy();page=null;}
        super.onDestroy();
    }
}
