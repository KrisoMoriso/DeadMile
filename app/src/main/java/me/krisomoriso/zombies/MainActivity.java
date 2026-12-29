package me.krisomoriso.zombies;

import android.app.Activity;
import android.content.SharedPreferences;
import android.content.pm.ActivityInfo;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.*;
import android.widget.FrameLayout;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public final class MainActivity extends Activity {
    static {
        System.loadLibrary("deadmile");
    }
    private static native void create(int[] profile, long[] totals, int options);
    private static native void snapshot(int[] profile, long[] totals);
    private static native int frame(
        long now, int width, int height, int input, float x, float y, float drag);
    private Stage stage;
    private Sounds sounds;
    private SharedPreferences prefs;

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        if (getResources().getConfiguration().smallestScreenWidthDp < 600)
            setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_PORTRAIT);
        prefs = getSharedPreferences("local", MODE_PRIVATE);
        sounds = new Sounds(this);
        setContentView(R.layout.activity_main);
        stage = new Stage();
        FrameLayout root = findViewById(R.id.stage);
        root.setBackgroundColor(0xff101928);
        root.addView(stage, new FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT,
            Gravity.CENTER));
        if (android.os.Build.VERSION.SDK_INT >= 33)
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(0, this::back);
    }
    private void back() {
        if (stage.home)
            finish();
        else
            stage.command(2);
    }
    @Override
    public void onBackPressed() {
        back();
    }
    @Override
    protected void onResume() {
        super.onResume();
        getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_FULLSCREEN
            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
        stage.onResume();
        stage.active = true;
        stage.requestRender();
    }
    @Override
    protected void onPause() {
        stage.active = false;
        stage.clock.removeFrameCallback(stage);
        stage.suspendRun();
        stage.onPause();
        stage.saveRecords();
        sounds.pause();
        super.onPause();
    }
    @Override
    protected void onDestroy() {
        super.onDestroy();
        sounds.release();
    }

    private final class Stage
        extends GLSurfaceView implements GLSurfaceView.Renderer, Choreographer.FrameCallback {
        final Choreographer clock = Choreographer.getInstance();
        final Pacer pacer = new Pacer();
        volatile boolean active, playing, pending, home = true;
        volatile int fps = 60;
        volatile long tick;
        // Easy keeps the original keys so upgrades preserve 1.1 records.
        final String[] keys = {
            "best", "bestWave", "coinsBest", "laneBest", "laneWave", "laneCoinsBest",
            "normalBest", "normalWave", "normalCoins", "normalLaneBest", "normalLaneWave", "normalLaneCoins",
            "hardBest", "hardWave", "hardCoins", "hardLaneBest", "hardLaneWave", "hardLaneCoins",
            "wallet", "owned", "color", "difficulty", "ownedWeapons", "weaponSkin"
        };
        final int[] profile = new int[keys.length];
        final String[] counterKeys = {"ticks", "kills", "shots", "hits", "damage", "coinsEarned",
            "longestStreak", "bomberChain", "cleanWave", "bossMask"};
        final long[] totals = new long[counterKeys.length];
        int w, h, input, options = prefs.getInt("options", 3);
        boolean initialized;

        void saveRecords() {
            if (!initialized) return;
            snapshot(profile, totals);
            SharedPreferences.Editor changes = null;
            for (int i = 0; i < keys.length; i++) {
                if (prefs.getInt(keys[i], 0) == profile[i]) continue;
                if (changes == null) changes = prefs.edit();
                changes.putInt(keys[i], profile[i]);
            }
            for (int i = 0; i < counterKeys.length; i++) {
                if (prefs.getLong(counterKeys[i], 0) == totals[i]) continue;
                if (changes == null) changes = prefs.edit();
                changes.putLong(counterKeys[i], totals[i]);
            }
            if (changes != null) changes.apply();
        }
        float px, py, last, delta;

        Stage() {
            super(MainActivity.this);
            setEGLContextClientVersion(3);
            setEGLConfigChooser(8, 8, 8, 0, 0, 0);
            setPreserveEGLContextOnPause(true);
            setRenderer(this);
            setRenderMode(RENDERMODE_WHEN_DIRTY);
        }
        @Override
        protected void onMeasure(int widthSpec, int heightSpec) {
            // Size the actual GL surface so touch coordinates stay local to the playfield.
            int height = MeasureSpec.getSize(heightSpec);
            int width = Playfield.width(MeasureSpec.getSize(widthSpec), height);
            setMeasuredDimension(width, height);
        }
        synchronized void suspendRun() {
            input = 3;
            delta = 0;
            pending = false;
            playing = false;
        }
        synchronized void command(int action) {
            input = action;
            if (!playing && active)
                requestRender();
        }
        @Override
        public synchronized boolean onTouchEvent(MotionEvent e) {
            float scale = 360f / getWidth();
            float x = e.getX() * scale;
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    px = last = x;
                    py = e.getY() * scale;
                    command(1);
                    break;
                case MotionEvent.ACTION_MOVE:
                case MotionEvent.ACTION_UP:
                    if (playing)
                        delta += x - last;
                    last = x;
                    break;
                case MotionEvent.ACTION_POINTER_UP:
                    if (e.getActionIndex() == 0)
                        last = e.getX(1) * scale;
                    break;
            }
            return true;
        }
        @Override
        public void doFrame(long now) {
            if (!active || !playing)
                return;
            if (!pending && pacer.due(now, fps)) {
                tick = now;
                pending = true;
                requestRender();
            }
            clock.postFrameCallback(this);
        }
        @Override
        public void onSurfaceCreated(GL10 gl, EGLConfig config) {
            if (initialized) saveRecords();
            for (int i = 0; i < keys.length; i++) profile[i] = prefs.getInt(keys[i], 0);
            for (int i = 0; i < counterKeys.length; i++)
                totals[i] = prefs.getLong(counterKeys[i], 0);
            create(profile, totals, options);
            initialized = true;
        }
        @Override
        public void onSurfaceChanged(GL10 gl, int width, int height) {
            w = width;
            h = height;
        }
        @Override
        public void onDrawFrame(GL10 gl) {
            if (!active || w == 0) {
                pending = false;
                return;
            }
            int action;
            float x, y, dx;
            synchronized (this) {
                action = input;
                input = 0;
                x = px;
                y = py;
                dx = delta;
                delta = 0;
            }
            long stamp = pending ? tick : System.nanoTime();
            int flags = frame(stamp, w, h, action, x, y, dx);
            int settings = flags & (64 | 7);
            fps = (settings & 64) != 0 ? 120 : (settings & 4) != 0 ? 30 : 60;
            home = (flags & 16) != 0;
            boolean begin = !playing && (flags & 8) != 0;
            boolean end = playing && (flags & 8) == 0;
            playing = (flags & 8) != 0;
            if (begin || end || action == 3)
                post(this::updateRefreshRate);
            if (!playing || (flags & 128) != 0) saveRecords();
            if (settings != options)
                prefs.edit().putInt("options", options = settings).apply();
            if (active && (flags & 1) != 0)
                sounds.play((flags >>> 8) & 255);
            pending = false;
            if (begin)
                post(() -> {
                    clock.removeFrameCallback(this);
                    pacer.start(stamp, fps);
                    if (active)
                        clock.postFrameCallback(this);
                });
        }
        private void updateRefreshRate() {
            float requested = active && playing && fps == 120 ? 120f : 0f;
            if (android.os.Build.VERSION.SDK_INT >= 30) {
                Surface surface = getHolder().getSurface();
                if (surface.isValid())
                    surface.setFrameRate(requested, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT);
            } else {
                WindowManager.LayoutParams params = getWindow().getAttributes();
                params.preferredRefreshRate = requested;
                getWindow().setAttributes(params);
            }
        }
    }
}
