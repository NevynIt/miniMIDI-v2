package org.minimidi.crossing;

import android.app.*;
import android.content.*;
import android.net.Uri;
import android.os.*;
import android.util.*;
import android.view.*;
import android.webkit.*;
import java.io.*;
import java.util.Arrays;
import java.util.concurrent.*;
import org.json.JSONObject;

public final class Main extends Activity {
    private static boolean initialized;
    private static final ExecutorService files = Recovery.files;
    private WebView page;
    private volatile boolean visible;
    private boolean busy;
    private int destination, preset;
    private String bank;
    private byte[] export;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private File local(String name) {
        return new File(getFilesDir(), name + ".mmp");
    }
    private static final String[] songs={"Glass-Harbour","Moon-Kite","Red-Line","Drum-Room"};
    private boolean song(int index) throws IOException {
        if(index<0||index>=songs.length)return false;
        byte[] image=Engine.read(getAssets().open(songs[index]+".mmp"));
        synchronized(Engine.class){
            if(!install(image,0,null,0)||!Engine.cmd(31,0,0,0))return false;
            Audio.notice=songs[index].replace('-', ' ')+" · press Play";
            return true;
        }
    }
    private byte[] builtIn() throws IOException {
        return Engine.read(getAssets().open("Crossing.mmp"));
    }
    private boolean saved(String name) {
        return local(name).exists() || new File(local(name).getPath()+".bak").exists();
    }
    private byte[] read(String name) throws IOException {
        return Engine.read(new AtomicFile(local(name)).openRead());
    }
    private void save(String name, byte[] data) throws IOException {
        AtomicFile file = new AtomicFile(local(name));
        FileOutputStream out = file.startWrite();
        try {
            out.write(data);
            out.getFD().sync();
            file.finishWrite(out);
        } catch (IOException e) {
            file.failWrite(out);
            throw e;
        }
        if (!Arrays.equals(data, read(name)))
            throw new IOException("Readback failed");
    }
    private boolean install(byte[] data, int slot, String bank, int preset) {
        synchronized (Engine.class) {
            if (!Engine.open(data, slot, bank, preset)) {
                Audio.notice = Engine.message();
                return false;
            }
            Recovery.edit();
            Ports.epoch++;
            Ports.refresh++;
            Audio.flush.incrementAndGet();
            if (Audio.live != null)
                Engine.cmd(0, 1, 0, 0);
        }
        if (Audio.live != null)
            Ports.silence();
        return true;
    }
    @Override
    public void onCreate(Bundle b) {
        super.onCreate(b);
        SharedPreferences mix = getSharedPreferences("drums", 0);
        if (!initialized) {
            try {
                if (!Engine.font(Engine.read(getAssets().open("TimGM6mb.sf2"))) ||
                    !Engine.bank(Engine.read(getAssets().open("Pocket.pcm"))) || !song(0))
                    throw new IOException("Factory project invalid");
                for (int i = 0; i < 64; ++i)
                    Engine.cmd(32, i, mix.getInt("pad" + i, 100), 0);
                initialized = true;
                boolean restored = false;
                if (saved("Current")) {
                    try {
                        restored = install(read("Current"), 0, null, 0);
                    } catch (IOException ignored) { }
                    if (restored) {
                        Recovery.status = "Autosaved";
                        Audio.notice = "Current song restored · press Play";
                    } else Recovery.status = "Recovery failed · check saved copies";
                }
                if (!restored && saved("Boot"))
                    Audio.notice = install(read("Boot"),0,null,0) ? "Boot snapshot restored" : "Boot failed";
            } catch (IOException e) {
                Audio.notice = "Storage unavailable · " + e.getMessage();
            }
        }
        if (initialized) Recovery.init(local("Current"));
        page = new WebView(this);
        page.setBackgroundColor(0xff10181c);
        page.setOnApplyWindowInsetsListener((v, i) -> {
            v.setPadding(i.getSystemWindowInsetLeft(), i.getSystemWindowInsetTop(),
                i.getSystemWindowInsetRight(), i.getSystemWindowInsetBottom());
            return i;
        });
        WebSettings settings = page.getSettings();
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setBlockNetworkLoads(true);
        settings.setJavaScriptEnabled(true);
        page.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView w, WebResourceRequest r) {
                return true;
            }
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView w, WebResourceRequest r) {
                return new WebResourceResponse(
                    "text/plain", "UTF-8", new ByteArrayInputStream(new byte[0]));
            }
            @Override
            public boolean onRenderProcessGone(WebView view, RenderProcessGoneDetail detail) {
                Engine.cmd(27, 0, 0, 0);
                setContentView(new android.widget.TextView(Main.this));
                page = null;
                view.destroy();
                finish();
                return true;
            }
        });
        page.addJavascriptInterface(new Controls(), "Crossing");
        page.setWebChromeClient(new WebChromeClient());
        setContentView(page);
        try {
            String html = new String(Engine.read(getAssets().open("index.html")), "UTF-8");
            page.loadDataWithBaseURL("https://crossing.invalid/", html, "text/html", "UTF-8", null);
        } catch (IOException e) {
            finish();
        }
    }
    // View selection belongs to this process, never to the saved song.
    private static volatile String selection = "";
    private final class Controls {
        @JavascriptInterface
        public String selected() { return selection; }
        @JavascriptInterface
        public void select(String current) { selection = current; }
        private final int[] state = new int[352];
        private final byte[] lamps = new byte[293];
        @JavascriptInterface
        public String snapshot() {
            Engine.view(state, lamps, 0);
            return "[" + Arrays.toString(state) + ",\"" + Base64.encodeToString(lamps, Base64.NO_WRAP)
                + "\"," + Audio.peak + "," + Audio.underruns + "," + JSONObject.quote(Audio.notice) + ","
                + JSONObject.quote(Audio.endpoints()) + "," + Audio.muted + "," + JSONObject.quote(Recovery.status) + "]";
        }
        @JavascriptInterface
        public int drumLevel(int pad) {
            return getSharedPreferences("drums", 0).getInt("pad" + pad, 100);
        }
        @JavascriptInterface
        public void sound(boolean on) {
            ui.post(() -> {
                if (!on || visible)
                    Audio.enable(Main.this, on);
            });
        }
        @JavascriptInterface
        public void mute(boolean on) {
            if (Audio.live != null)
                Audio.muted = on;
        }
        @JavascriptInterface
        public void landscape(boolean on) {
            ui.post(() -> {
                setRequestedOrientation(on ? 6 : -1);
                immersive();
            });
        }
        @JavascriptInterface
        public void profile(int index, boolean save) {
            synchronized (Engine.class) {
                long id = Ports.pianoId();
                if (id == 0)
                    id = index == 1 ? 1 : 2;
                SharedPreferences prefs = getSharedPreferences("ports", 0);
                String key = "piano" + id;
                if (save) {
                    byte[] data = Engine.profile(id);
                    if (data == null) {
                        Audio.notice = "Invalid profile";
                        return;
                    }
                    prefs.edit().putString(key, Base64.encodeToString(data, Base64.NO_WRAP)).apply();
                    Audio.notice = id > 0 && id < 3 ? "Saved local profile" : "Remembered USB profile";
                } else {
                    String value = prefs.getString(key, null);
                    Recovery.edit();
                    Audio.notice = value != null && Engine.restore(Base64.decode(value, 0), id)
                        ? "Recalled profile"
                        : "No matching profile";
                }
            }
        }
        @JavascriptInterface
        public void assign(int id, int role) {
            ui.post(() -> Audio.assign(id, role));
        }
        @JavascriptInterface
        public void act(int op, int a, int b, int c) {
            if (op <= 0 || op == 20 || op >= 104)
                return;
            if (!visible && (op == 12 || op == 13 || op == 102 || op == 103))
                return;
            if (op == 1) {
                Recovery.edit();
                Audio.panic();
                Audio.notice = "Panic · press Resume";
                return;
            }
            if ((op >= 101 || op == 12 || op == 13 || op == 3 || op == 5 || op == 7 || op == 8
                    || op == 25)
                && Audio.live == null) {
                Audio.notice = "Enable sound first";
                return;
            }
            synchronized (Engine.class) {
                if (!Engine.cmd(op, a, b, c))
                    Audio.notice = Engine.message();
                else if (op == 32)
                    getSharedPreferences("drums", 0).edit().putInt("pad" + a, b).apply();
                else {
                    if (op != 12 && op != 19 && op != 27 && op != 33 && op != 102)
                        Recovery.edit();
                    if (op < 100 && op != 12 && op != 13) Audio.notice = "Applied";
                }
            }
        }
        @JavascriptInterface
        public void file(int op, int slot, String name, int index) {
            ui.post(() -> {
                if (visible && !busy)
                    begin(op, slot, name, index);
            });
        }
    }
    private void begin(int op, int slot, String name, int index) {
        busy = true;
        destination = slot;
        preset = index;
        bank = name.isEmpty() ? null : name;
        if (op == 4 || op == 5) {
            Intent pick =
                new Intent(op == 4 ? Intent.ACTION_OPEN_DOCUMENT : Intent.ACTION_CREATE_DOCUMENT)
                    .addCategory(Intent.CATEGORY_OPENABLE)
                    .setType(op == 4 ? "*/*" : "application/octet-stream")
                    .putExtra(Intent.EXTRA_LOCAL_ONLY, true);
            if (op == 5) {
                export = Engine.save();
                if (export == null) {
                    busy = false;
                    Audio.notice = Engine.message();
                    return;
                }
                pick.putExtra(Intent.EXTRA_TITLE, "Crossing.mmp");
            }
            try {
                startActivityForResult(pick, op);
            } catch (ActivityNotFoundException ex) {
                busy = false;
                Audio.notice = "No document picker";
            }
        } else
            task(op, null);
    }
    @Override
    protected void onActivityResult(int op, int result, Intent data) {
        super.onActivityResult(op, result, data);
        Uri uri = data == null ? null : data.getData();
        if (result != RESULT_OK || uri == null || !"content".equals(uri.getScheme())) {
            busy = false;
            export = null;
            Audio.notice = "Cancelled · project retained";
            return;
        }
        task(op, uri);
    }
    private void task(int op, Uri uri) {
        files.execute(() -> {
            try {
                String slot = destination == 1 ? "A" : "B";
                if (op == 7) {
                    if (install(read("Boot"),0,null,0)) Audio.notice = "Boot snapshot opened";
                } else if (op == 6) {
                    if(!song(destination))Audio.notice="Song unavailable";
                } else if (op == 4) {
                    InputStream in = getContentResolver().openInputStream(uri);
                    if (in == null)
                        throw new IOException("No input");
                    if (install(Engine.read(in), destination, bank, preset)) {
                        if(destination==0)Audio.notice="Opened stopped";
                        else {
                            int mask=Engine.state()[13] | (1 << (destination-15));
                            if(Engine.cmd(4,mask,0,0))Audio.notice="Imported · play slot "+destination;
                            else Audio.notice="Imported · release held keys and load streams";
                        }
                    }
                } else if (op == 5) {
                    try (OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                        if (out == null)
                            throw new IOException("No output");
                        out.write(export);
                    }
                    Audio.notice = "Exported new copy";
                } else if (op == 1 || op == 3) {
                    byte[] bytes = Engine.save();
                    if (bytes == null) {
                        Audio.notice = Engine.message();
                        return;
                    }
                    save(op == 1 ? slot : "Boot", bytes);
                    Audio.notice = op == 1 ? "Saved to " + slot : "Boot snapshot saved";
                } else if (op == 0 || op == 2) {
                    if (install(op == 0 ? builtIn() : read(slot), 0, null, 0))
                        Audio.notice = "Opened stopped";
                }
            } catch (IOException | RuntimeException ex) {
                Audio.notice = "Storage unavailable · " + ex.getMessage();
            } finally {
                ui.post(() -> {
                    busy = false;
                    export = null;
                });
            }
        });
    }
    private void immersive() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController controller = getWindow().getInsetsController();
            if (controller != null) {
                controller.setSystemBarsBehavior(
                    WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                controller.hide(WindowInsets.Type.systemBars());
            }
        } else {
            getWindow().getDecorView().setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
                View.SYSTEM_UI_FLAG_FULLSCREEN);
        }
    }
    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) immersive();
    }
    @Override
    protected void onResume() {
        super.onResume();
        visible = true;
        immersive();
        if (page != null)
            page.onResume();
    }
    @Override
    protected void onPause() {
        visible = false;
        Recovery.flush();
        Engine.cmd(27, 0, 0, 0);
        if (page != null) {
            page.evaluateJavascript("window.releaseTouches && releaseTouches()", null);
            page.onPause();
        }
        super.onPause();
    }
    @Override
    protected void onDestroy() {
        if (page != null) {
            page.removeJavascriptInterface("Crossing");
            page.destroy();
        }
        super.onDestroy();
    }
}
