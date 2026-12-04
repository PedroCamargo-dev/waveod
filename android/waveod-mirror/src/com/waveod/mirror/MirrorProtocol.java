package com.waveod.mirror;

import android.view.MotionEvent;

import java.util.Arrays;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * WaveOD LCD mirror client for waveod 0.3.0 + this fork (protocol 17):
 * screen via CMD_WV_SCREEN 0x1F000021, controls via CMD_WV_CONTROLS 0x1F000020.
 * The MOD's fast delta stream (CMD_WV_SCREEN_DELTA 0x1F000030) is opt-in.
 */
public final class MirrorProtocol {
    public static final int CMD_WV_INFO         = 0x1F000001;
    public static final int CMD_WV_CONTROLS     = 0x1F000020;
    public static final int CMD_WV_SCREEN       = 0x1F000021;
    public static final int CMD_WV_SCREEN_DELTA = 0x1F000030;

    // The fast dirty-tile delta stream, ported to this fork (CMD_WV_SCREEN_DELTA 0x1F000030).
    // It falls back to CMD_WV_SCREEN 0x1F000021 if the firmware does not answer.
    public static final boolean ENABLE_DELTA = true;

    // Hardware buttons (src/platform/controls.h)
    public static final int BTN_MENU      = 1 << 0;
    public static final int BTN_EXIT      = 1 << 1;
    public static final int BTN_EFX       = 1 << 2;
    public static final int BTN_SAVE      = 1 << 3;
    public static final int BTN_DRUM      = 1 << 4;
    public static final int BTN_GLOBAL    = 1 << 5;
    public static final int BTN_CTRL      = 1 << 6;
    public static final int BTN_EXP       = 1 << 7;
    public static final int BTN_FS_A      = 1 << 8;
    public static final int BTN_FS_B      = 1 << 9;
    public static final int BTN_FS_C      = 1 << 10;
    public static final int BTN_FS_D      = 1 << 11;
    public static final int BTN_BANK_UP   = 1 << 12;
    public static final int BTN_BANK_DOWN = 1 << 13;

    // Encoders
    public static final int ENC_MENU  = 0;
    public static final int ENC_KNOB1 = 1;
    public static final int ENC_KNOB2 = 2;
    public static final int ENC_KNOB3 = 3;

    private static final int LCD_W = MirrorView.LCD_W;
    private static final int LCD_H = MirrorView.LCD_H;
    private static final int TILE_W = 16;
    private static final int TILE_H = 16;
    private static final int TILE_COLS = LCD_W / TILE_W; // 30

    public interface StatsListener {
        void onStats(float fps, float kbps, boolean fastDeltaMode, String fwVersion);
    }

    private final WaveodLink link;
    private final MirrorView view;
    private final StatsListener statsListener;

    private final short[] screen565 = new short[LCD_W * LCD_H];
    private final AtomicBoolean running = new AtomicBoolean(false);
    private final AtomicBoolean forceFull = new AtomicBoolean(true);
    private final Object wakeLock = new Object();

    private Thread workerThread;
    private ScheduledExecutorService ctlExec;
    private volatile boolean fastDeltaSupported = true;
    private volatile String fwVersion = "";

    // Current virtual hardware state
    private final Object ctlLock = new Object();
    private int heldButtons = 0;
    private int touchState = -1; // -1=none, 0=up, 1=down
    private int touchX = 0;
    private int touchY = 0;
    private int touchGen = 0;
    private long lastMoveSendMs = 0;
    private long lastTouchKeepaliveMs = 0;

    public MirrorProtocol(WaveodLink link, MirrorView view, StatsListener statsListener) {
        this.link = link;
        this.view = view;
        this.statsListener = statsListener;
        Arrays.fill(screen565, (short) 0x0841);
    }

    public void start() {
        if (running.getAndSet(true)) return;
        forceFull.set(true);
        fastDeltaSupported = ENABLE_DELTA;
        ctlExec = Executors.newSingleThreadScheduledExecutor(r -> {
            Thread t = new Thread(r, "WaveOD-Ctl");
            t.setPriority(Thread.NORM_PRIORITY + 2);
            return t;
        });
        workerThread = new Thread(this::pollLoop, "WaveOD-Mirror");
        workerThread.setPriority(Thread.NORM_PRIORITY + 1);
        workerThread.start();
    }

    public void stop() {
        running.set(false);
        wakePoller();
        if (ctlExec != null) {
            ctlExec.shutdownNow();
            ctlExec = null;
        }
        if (workerThread != null) {
            workerThread.interrupt();
            try { workerThread.join(400); } catch (InterruptedException ignored) {}
            workerThread = null;
        }
    }

    public void requestFullRefresh() {
        forceFull.set(true);
        wakePoller();
    }

    /** The MOD firmware's fast delta stream; off by default for this fork's protocol 17. */
    public void setFastDeltaEnabled(boolean on) {
        fastDeltaSupported = on;
        wakePoller();
    }

    public void onConnected() {
        forceFull.set(true);
        fastDeltaSupported = ENABLE_DELTA;
        fwVersion = "";
        wakePoller();
    }

    private void wakePoller() {
        synchronized (wakeLock) {
            wakeLock.notifyAll();
        }
    }

    private void postCtl(Runnable r) {
        ScheduledExecutorService ex = ctlExec;
        if (ex != null && !ex.isShutdown()) {
            ex.execute(r);
        }
    }

    /** Send LCD touch event from Android MirrorView directly to pedal LVGL (never blocks UI thread). */
    public void sendTouch(int action, int x, int y) {
        if (!link.isConnected()) return;
        long now = System.currentTimeMillis();
        if (action == MotionEvent.ACTION_MOVE) {
            if (now - lastMoveSendMs < 20) return; // ~50 Hz smooth drag without flooding MIDI
            lastMoveSendMs = now;
        }
        postCtl(() -> {
            final int releaseGen;
            synchronized (ctlLock) {
                touchX = x;
                touchY = y;
                if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_MOVE) {
                    touchGen++;
                    touchState = 1;
                    lastTouchKeepaliveMs = System.currentTimeMillis();
                    sendControlsLocked(0, 0, 0, 0);
                    releaseGen = -1;
                } else {
                    // Hold REMOTE_TOUCH_UP at the exact drop (x, y) for 80 ms (> 5x LVGL's 15 ms
                    // indev read period) so GESTURE_DRAG_END receives the true drop coordinates
                    // before handing touch back to the physical GT911 panel (REMOTE_TOUCH_NONE).
                    releaseGen = ++touchGen;
                    touchState = 0;
                    sendControlsLocked(0, 0, 0, 0);
                }
            }
            if (releaseGen >= 0) {
                ScheduledExecutorService ex = ctlExec;
                if (ex != null && !ex.isShutdown()) {
                    ex.schedule(() -> {
                        synchronized (ctlLock) {
                            if (touchGen == releaseGen && touchState == 0) {
                                touchState = -1;
                                sendControlsLocked(0, 0, 0, 0);
                            }
                        }
                    }, 80, TimeUnit.MILLISECONDS);
                }
            }
            wakePoller();
        });
    }

    public void setButtonHeld(int btnMask, boolean down) {
        if (!link.isConnected()) return;
        postCtl(() -> {
            synchronized (ctlLock) {
                if (down) heldButtons |= btnMask;
                else heldButtons &= ~btnMask;
                sendControlsLocked(0, 0, 0, 0);
            }
            wakePoller();
        });
    }

    public void turnEncoder(int encIndex, int detents) {
        if (!link.isConnected() || detents == 0) return;
        postCtl(() -> {
            synchronized (ctlLock) {
                int t0 = encIndex == ENC_MENU ? detents : 0;
                int t1 = encIndex == ENC_KNOB1 ? detents : 0;
                int t2 = encIndex == ENC_KNOB2 ? detents : 0;
                int t3 = encIndex == ENC_KNOB3 ? detents : 0;
                sendControlsLocked(t0, t1, t2, t3);
            }
            wakePoller();
        });
    }

    private void sendControlsLocked(int t0, int t1, int t2, int t3) {
        // {u32 buttons, i32 turn[4], i32 touch, i32 x, i32 y, u16 pot[3]=0xFFFF, u16 0} = 40 bytes
        byte[] p = new byte[40];
        WaveodLink.putU32LE(p, 0, heldButtons);
        WaveodLink.putU32LE(p, 4, t0);
        WaveodLink.putU32LE(p, 8, t1);
        WaveodLink.putU32LE(p, 12, t2);
        WaveodLink.putU32LE(p, 16, t3);
        WaveodLink.putU32LE(p, 20, touchState);
        WaveodLink.putU32LE(p, 24, touchX);
        WaveodLink.putU32LE(p, 28, touchY);
        WaveodLink.putU16LE(p, 32, 0xFFFF);
        WaveodLink.putU16LE(p, 34, 0xFFFF);
        WaveodLink.putU16LE(p, 36, 0xFFFF);
        WaveodLink.putU16LE(p, 38, 0);
        link.sendCommand(CMD_WV_CONTROLS, p);
    }

    private void pollLoop() {
        int framesThisSec = 0;
        long lastStatMs = System.currentTimeMillis();
        int deltaTimeouts = 0;

        while (running.get()) {
            if (!link.isConnected()) {
                sleepWait(150);
                continue;
            }

            // Keep an active press/hold/drag alive past the firmware's 2 s REMOTE_TIMEOUT_MS
            long nowKa = System.currentTimeMillis();
            if (touchState == 1 && nowKa - lastTouchKeepaliveMs >= 500) {
                postCtl(() -> {
                    synchronized (ctlLock) {
                        if (touchState == 1) {
                            lastTouchKeepaliveMs = System.currentTimeMillis();
                            sendControlsLocked(0, 0, 0, 0);
                        }
                    }
                });
            }

            // Query firmware info once after connect
            if (fwVersion.isEmpty()) {
                WaveodLink.Reply info = link.request(CMD_WV_INFO, new byte[0], 600);
                if (info != null && info.payload.length >= 36) {
                    int end = 28;
                    while (end < info.payload.length && info.payload[end] != 0) end++;
                    fwVersion = new String(info.payload, 28, Math.max(0, end - 28)).trim();
                } else {
                    fwVersion = "WaveOD";
                }
            }

            if (fastDeltaSupported) {
                boolean full = forceFull.getAndSet(false);
                int flags = 2 | (full ? 1 : 0); // bit 1 = fast USB burst, bit 0 = force full sync
                byte[] req = new byte[8];
                WaveodLink.putU32LE(req, 0, flags);
                WaveodLink.putU32LE(req, 4, 0);

                WaveodLink.Reply rep = link.request(CMD_WV_SCREEN_DELTA, req, full ? 900 : 450);
                if (rep == null || rep.payload.length < 8) {
                    deltaTimeouts++;
                    if (full) forceFull.set(true);
                    if (deltaTimeouts >= 3 && !view.hasFrame()) {
                        // The pedal does not implement 0x1F000030 -> use CMD_WV_SCREEN (0x1F000021)
                        fastDeltaSupported = false;
                        deltaTimeouts = 0;
                    } else {
                        sleepWait(50);
                    }
                    continue;
                }
                deltaTimeouts = 0;
                int tileCount = WaveodLink.getU16LE(rep.payload, 0);
                int remaining = WaveodLink.getU16LE(rep.payload, 2);

                if (tileCount > 0) {
                    applyDeltaTiles(rep.payload, tileCount);
                    if (remaining == 0 || full) {
                        view.updateFromRgb565(screen565);
                    }
                }
                if (remaining == 0) {
                    framesThisSec++;
                    sleepWait(18); // ~25-35 FPS target when idle/updating
                }
            } else {
                // This fork's path: CMD_WV_SCREEN 0x1F000021 (4 rows per request)
                boolean ok = fetchFullFallback();
                if (ok) {
                    view.updateFromRgb565(screen565);
                    framesThisSec++;
                }
                sleepWait(100);
            }

            long now = System.currentTimeMillis();
            if (now - lastStatMs >= 1000) {
                float secs = (now - lastStatMs) / 1000f;
                float fps = framesThisSec / secs;
                float kbps = (link.getAndResetRxBytes() / 1024f) / secs;
                framesThisSec = 0;
                lastStatMs = now;
                if (statsListener != null) {
                    statsListener.onStats(fps, kbps, fastDeltaSupported, fwVersion);
                }
            }
        }
    }

    private void applyDeltaTiles(byte[] p, int tileCount) {
        int pos = 8;
        int len = p.length;
        for (int t = 0; t < tileCount && pos + 4 <= len; t++) {
            int tid = WaveodLink.getU16LE(p, pos);
            int encRaw = WaveodLink.getU16LE(p, pos + 2);
            pos += 4;
            boolean solid = (encRaw & 0x8000) != 0;
            int encLen = encRaw & 0x7FFF;
            if (pos + encLen > len || tid >= 510) break;

            int tx = (tid % TILE_COLS) * TILE_W;
            int ty = (tid / TILE_COLS) * TILE_H;

            if (solid && encLen >= 2) {
                short c = (short) WaveodLink.getU16LE(p, pos);
                for (int r = 0; r < TILE_H; r++) {
                    int rowOff = (ty + r) * LCD_W + tx;
                    Arrays.fill(screen565, rowOff, rowOff + TILE_W, c);
                }
            } else {
                int end = pos + encLen;
                int ip = pos;
                int pixIdx = 0;
                while (ip < end && pixIdx < 256) {
                    int ctrl = p[ip++] & 0xFF;
                    if ((ctrl & 0x80) != 0) {
                        int run = (ctrl & 0x7F) + 1;
                        if (ip + 2 > end) break;
                        short c = (short) WaveodLink.getU16LE(p, ip);
                        ip += 2;
                        for (int k = 0; k < run && pixIdx < 256; k++, pixIdx++) {
                            screen565[(ty + (pixIdx >>> 4)) * LCD_W + tx + (pixIdx & 15)] = c;
                        }
                    } else {
                        int lit = ctrl + 1;
                        for (int k = 0; k < lit && pixIdx < 256 && ip + 2 <= end; k++, pixIdx++) {
                            short c = (short) WaveodLink.getU16LE(p, ip);
                            ip += 2;
                            screen565[(ty + (pixIdx >>> 4)) * LCD_W + tx + (pixIdx & 15)] = c;
                        }
                    }
                }
            }
            pos += encLen;
        }
    }

    private boolean fetchFullFallback() {
        byte[] req = new byte[8];
        for (int y = 0; y < LCD_H && running.get() && link.isConnected(); y += 4) {
            WaveodLink.putU32LE(req, 0, y);
            WaveodLink.putU32LE(req, 4, 4);
            WaveodLink.Reply r = link.request(CMD_WV_SCREEN, req, 1000);
            if (r == null || r.payload.length < 8) return false;
            int at = WaveodLink.getU32LE(r.payload, 0);
            int rows = WaveodLink.getU32LE(r.payload, 4);
            if (at != y || rows <= 0) return false;
            int need = 8 + rows * LCD_W * 4;
            if (r.payload.length < need) return false;
            int sp = 8;
            for (int row = 0; row < rows; row++) {
                int dst = (y + row) * LCD_W;
                for (int x = 0; x < LCD_W; x++) {
                    int b = r.payload[sp] & 0xFF;
                    int g = r.payload[sp + 1] & 0xFF;
                    int rr = r.payload[sp + 2] & 0xFF;
                    sp += 4;
                    screen565[dst + x] = (short) (((rr & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >>> 3));
                }
            }
            if ((y & 15) == 0) view.updateFromRgb565(screen565);
        }
        return true;
    }

    private void sleepWait(long ms) {
        synchronized (wakeLock) {
            try {
                wakeLock.wait(ms);
            } catch (InterruptedException ignored) {}
        }
    }
}
