package dev.swingwand;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.net.wifi.WifiManager;
import android.os.BatteryManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.os.Process;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.TextView;


public final class MainActivity extends Activity implements SensorEventListener {
    private static final int PANEL = Color.rgb(38, 42, 51);
    private static final int PRESSED = Color.rgb(45, 108, 223);

    private final Handler main = new Handler(Looper.getMainLooper());
    private SharedPreferences prefs;
    private SensorManager sensors;
    private Sensor gyro;
    private Sensor accel;
    private WifiManager.WifiLock wifiLock;
    private WifiManager.MulticastLock multicastLock;
    private Vibrator vibrator;
    private TextView status;
    private TextView handButton;

    private Link link;
    private HandlerThread sensorThread;
    private Fusion fusion;
    private int seq;
    private volatile int buttons;
    private volatile int trigger;
    private volatile int recenter;
    private volatile int battery;
    private volatile boolean resting;
    private int hand;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        prefs = getPreferences(MODE_PRIVATE);
        hand = prefs.getInt("hand", 1);
        sensors = getSystemService(SensorManager.class);
        gyro = sensors.getDefaultSensor(Sensor.TYPE_GYROSCOPE_UNCALIBRATED);
        accel = sensors.getDefaultSensor(Sensor.TYPE_ACCELEROMETER_UNCALIBRATED);
        vibrator = getSystemService(Vibrator.class);
        WifiManager wifi = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        wifiLock = wifi.createWifiLock(WifiManager.WIFI_MODE_FULL_LOW_LATENCY, "swingwand");
        wifiLock.setReferenceCounted(false);
        multicastLock = wifi.createMulticastLock("swingwand"); // Lets the PC's broadcast through.
        multicastLock.setReferenceCounted(false);
        buildUi();
    }

    // ---- Screen ----

    @SuppressLint("ClickableViewAccessibility")
    private void buildUi() {
        int gap = dp(8);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(Color.BLACK);
        root.setPadding(gap, dp(28), gap, gap);

        status = panel("", 16);
        status.setBackground(null);
        root.addView(status, new LinearLayout.LayoutParams(-1, 0, 20));

        handButton = panel("", 18);
        handButton.setOnClickListener(v -> setHand(1 - hand));
        LinearLayout.LayoutParams small = new LinearLayout.LayoutParams(-1, 0, 9);
        small.bottomMargin = gap;
        root.addView(handButton, small);

        LinearLayout row = new LinearLayout(this);
        row.addView(hold(R.string.system, Packets.BUTTON_SYSTEM), cell(gap));
        row.addView(hold(R.string.grip, Packets.BUTTON_GRIP), cell(gap));
        row.addView(hold(R.string.menu, Packets.BUTTON_MENU), cell(0));
        LinearLayout.LayoutParams rowSize = new LinearLayout.LayoutParams(-1, 0, 14);
        rowSize.bottomMargin = gap;
        root.addView(row, rowSize);

        TextView fire = panel(getString(R.string.trigger), 24);
        fire.setOnTouchListener((v, e) -> {
            Boolean down = pressed(e);
            if (down != null) {
                trigger = down ? 255 : 0;
                paint(v, down);
            }
            return true;
        });
        root.addView(fire, new LinearLayout.LayoutParams(-1, 0, 57));
        setContentView(root);
        setHand(hand);
    }

    private static LinearLayout.LayoutParams cell(int rightMargin) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, -1, 1);
        p.rightMargin = rightMargin;
        return p;
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }

    private TextView panel(String label, int sp) {
        TextView t = new TextView(this);
        t.setText(label);
        t.setTextSize(sp);
        t.setTextColor(Color.WHITE);
        t.setGravity(Gravity.CENTER);
        GradientDrawable shape = new GradientDrawable();
        shape.setCornerRadius(dp(14));
        shape.setColor(PANEL);
        t.setBackground(shape);
        return t;
    }

    @SuppressLint("ClickableViewAccessibility")
    private TextView hold(int label, int bit) {
        TextView t = panel(getString(label), 17);
        t.setOnTouchListener((v, e) -> {
            Boolean down = pressed(e);
            if (down != null) {
                buttons = down ? buttons | bit : buttons & ~bit;
                paint(v, down);
            }
            return true;
        });
        return t;
    }

    /** True or false when the press state changes, null for other events. */
    private static Boolean pressed(MotionEvent e) {
        switch (e.getActionMasked()) {
            case MotionEvent.ACTION_DOWN:
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                return false;
            default:
                return null;
        }
    }

    private static void paint(View v, boolean down) {
        ((GradientDrawable) v.getBackground()).setColor(down ? PRESSED : PANEL);
        v.invalidate();
    }

    private void setHand(int value) {
        hand = value;
        prefs.edit().putInt("hand", value).apply();
        if (link != null) link.hand = value;
        handButton.setText(value == 1 ? R.string.right_hand : R.string.left_hand);
    }

    private final Runnable refresh = new Runnable() {
        @Override
        public void run() {
            battery = getSystemService(BatteryManager.class)
                    .getIntProperty(BatteryManager.BATTERY_PROPERTY_CAPACITY);
            Link l = link;
            String pc = l == null ? null : l.peerName();
            String text;
            if (gyro == null || accel == null) {
                text = getString(R.string.no_sensors);
            } else if (pc != null) {
                text = getString(R.string.connected, pc);
            } else if (l != null && l.error != null) {
                text = getString(R.string.network_error, l.error);
            } else {
                text = getString(R.string.waiting);
            }
            status.setText(String.join("\n", text,
                    getString(resting ? R.string.calibrating : R.string.drift_hint)));
            main.postDelayed(this, 500);
        }
    };

    @Override
    public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (focused) hideBars();
    }

    @SuppressWarnings("deprecation")
    private void hideBars() {
        if (Build.VERSION.SDK_INT >= 30) {
            WindowInsetsController c = getWindow().getInsetsController();
            if (c == null) return;
            c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            c.hide(WindowInsets.Type.systemBars());
        } else {
            getWindow().getDecorView().setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION);
        }
    }

    @Override
    public boolean onKeyDown(int code, KeyEvent e) {
        if (code != KeyEvent.KEYCODE_VOLUME_UP && code != KeyEvent.KEYCODE_VOLUME_DOWN) {
            return super.onKeyDown(code, e);
        }
        if (e.getRepeatCount() == 0) {
            recenter++;
            vibrator.vibrate(VibrationEffect.createOneShot(30, 160));
        }
        return true;
    }

    @Override
    public boolean onKeyUp(int code, KeyEvent e) {
        return code == KeyEvent.KEYCODE_VOLUME_UP || code == KeyEvent.KEYCODE_VOLUME_DOWN
                || super.onKeyUp(code, e);
    }

    // ---- Tracking ----

    @Override
    protected void onStart() {
        super.onStart();
        wifiLock.acquire();
        multicastLock.acquire();
        buttons = 0;
        trigger = 0;
        link = new Link(hand, this::vibrate);
        link.start();
        fusion = new Fusion();
        fusion.setBias(prefs.getFloat("bx", 0), prefs.getFloat("by", 0), prefs.getFloat("bz", 0));
        if (gyro != null && accel != null) {
            sensorThread = new HandlerThread("imu", Process.THREAD_PRIORITY_URGENT_AUDIO);
            sensorThread.start();
            Handler h = new Handler(sensorThread.getLooper());
            sensors.registerListener(this, accel, SensorManager.SENSOR_DELAY_FASTEST, 0, h);
            sensors.registerListener(this, gyro, SensorManager.SENSOR_DELAY_FASTEST, 0, h);
        }
        main.post(refresh);
    }

    @Override
    protected void onStop() {
        super.onStop();
        main.removeCallbacks(refresh);
        sensors.unregisterListener(this);
        if (sensorThread != null) {
            sensorThread.quit();
            try {
                sensorThread.join(500);
            } catch (InterruptedException e) {
                Thread.currentThread().interrupt();
            }
            sensorThread = null;
        }
        double[] b = fusion.bias();
        prefs.edit().putFloat("bx", (float) b[0]).putFloat("by", (float) b[1]).putFloat("bz", (float) b[2]).apply();
        Link old = link;
        link = null;
        new Thread(old::shutdown, "link-close").start();
        wifiLock.release();
        multicastLock.release();
    }

    @Override
    public void onSensorChanged(SensorEvent e) {
        if (e.sensor == accel) {
            fusion.accel(e.timestamp, e.values[0], e.values[1], e.values[2]);
            return;
        }
        fusion.gyro(e.timestamp, e.values[0], e.values[1], e.values[2]);
        resting = fusion.resting();
        Link l = link;
        if (l == null || !fusion.ready()) return;
        l.sendState(buttons, seq++, recenter, trigger, battery, e.timestamp, fusion.orientation(), fusion.rate());
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {}

    private void vibrate(int millis, int amplitude) {
        if (millis <= 0 || amplitude <= 0) return;
        vibrator.vibrate(VibrationEffect.createOneShot(Math.min(millis, 500), Math.min(amplitude, 255)));
    }
}
