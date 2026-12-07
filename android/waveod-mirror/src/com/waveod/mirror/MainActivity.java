package com.waveod.mirror;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/**
 * Fullscreen landscape mirror of the Matribox II PRO / WaveOD LCD (480x272) over USB-C MIDI,
 * with direct touch passthrough and a sleek collapsible hardware-controls drawer.
 */
public final class MainActivity extends Activity implements WaveodLink.Listener, MirrorProtocol.StatsListener {

    private MirrorView mirrorView;
    private WaveodLink link;
    private MirrorProtocol protocol;

    // Overlays
    private LinearLayout waitingOverlay;
    private TextView waitingTitle;
    private TextView waitingSub;
    private LinearLayout pillToggle;
    private View statusDot;
    private TextView pillLabel;
    private LinearLayout drawerPanel;
    private TextView statsText;
    private boolean drawerOpen = false;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(0xFF0A0D12);

        // 1. Fullscreen 480x272 LCD mirror view
        mirrorView = new MirrorView(this);
        root.addView(mirrorView, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        // 2. Waiting-for-USB overlay (hidden automatically once connected & first frame arrives)
        waitingOverlay = buildWaitingOverlay();
        root.addView(waitingOverlay, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        // 3. Collapsible hardware controls drawer (anchored right)
        drawerPanel = buildControlDrawer();
        drawerPanel.setVisibility(View.GONE);
        FrameLayout.LayoutParams drawerLp = new FrameLayout.LayoutParams(
                dp(236), ViewGroup.LayoutParams.MATCH_PARENT, Gravity.END);
        root.addView(drawerPanel, drawerLp);

        // 4. Tiny translucent floating pill in top-right corner to toggle drawer & show status
        pillToggle = buildFloatingPill();
        FrameLayout.LayoutParams pillLp = new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT,
                Gravity.TOP | Gravity.END);
        pillLp.setMargins(0, dp(10), dp(10), 0);
        root.addView(pillToggle, pillLp);

        setContentView(root);
        applyImmersiveMode();

        link = new WaveodLink(this, this);
        protocol = new MirrorProtocol(link, mirrorView, this);
        mirrorView.setTouchListener((action, x, y) -> protocol.sendTouch(action, x, y));
    }

    @Override
    protected void onStart() {
        super.onStart();
        applyImmersiveMode();
        link.start();
        protocol.start();
    }

    @Override
    protected void onStop() {
        super.onStop();
        protocol.stop();
        link.stop();
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) applyImmersiveMode();
    }

    @SuppressWarnings("deprecation")
    private void applyImmersiveMode() {
        View decor = getWindow().getDecorView();
        decor.setSystemUiVisibility(
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                        | View.SYSTEM_UI_FLAG_FULLSCREEN
                        | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                        | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                        | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN);
    }

    @Override
    public void onConnectionChanged(boolean connected, String deviceName) {
        if (connected) {
            setDotColor(0xFF34D399);
            pillLabel.setText("CONTROLES");
            waitingTitle.setText("Conectado: " + deviceName);
            waitingSub.setText("Sincronizando tela 480×272 da pedaleira...");
            protocol.onConnected();
            // Hide overlay smoothly once first frame draws (poll check)
            mirrorView.postDelayed(this::checkHideOverlay, 120);
        } else {
            setDotColor(0xFFF5A623);
            pillLabel.setText("AGUARDANDO");
            mirrorView.clearFrame();
            waitingTitle.setText("Conecte a Matribox II Pro via USB-C");
            waitingSub.setText("Use um cabo USB-C / OTG direto no Android.\n"
                    + "Certifique-se de que o firmware QME-200_WaveOD_MOD.bin está instalado\n"
                    + "e o modo USB da pedaleira está em 6-In / 4-Out (MIDI ativo).");
            waitingOverlay.setVisibility(View.VISIBLE);
            statsText.setText("Desconectado");
        }
    }

    private void checkHideOverlay() {
        if (!link.isConnected()) return;
        if (mirrorView.hasFrame()) {
            waitingOverlay.setVisibility(View.GONE);
        } else {
            mirrorView.postDelayed(this::checkHideOverlay, 150);
        }
    }

    @Override
    public void onMessage(int cmd, byte[] payload) {
        // Handled synchronously by MirrorProtocol
    }

    @Override
    public void onStats(float fps, float kbps, boolean fastDeltaMode, String fwVersion) {
        runOnUiThread(() -> {
            if (mirrorView.hasFrame() && waitingOverlay.getVisibility() == View.VISIBLE) {
                waitingOverlay.setVisibility(View.GONE);
            }
            String mode = fastDeltaMode ? "MOD Delta RLE" : "Compatível (lento)";
            statsText.setText(String.format("%s · %.1f FPS · %.0f KB/s\nFW: %s",
                    mode, fps, kbps, fwVersion.isEmpty() ? "WaveOD" : fwVersion));
        });
    }

    // ========================================================================= UI Builders

    private LinearLayout buildWaitingOverlay() {
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setGravity(Gravity.CENTER);
        box.setBackgroundColor(0xF20A0D12);
        box.setPadding(dp(28), dp(20), dp(28), dp(20));

        LinearLayout card = new LinearLayout(this);
        card.setOrientation(LinearLayout.VERTICAL);
        card.setGravity(Gravity.CENTER);
        card.setPadding(dp(28), dp(22), dp(28), dp(22));
        card.setBackground(roundedBg(0xFF11161F, 0xFF232E40, dp(14)));
        box.addView(card, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        TextView badge = new TextView(this);
        badge.setText("WAVEOD MIRROR · MOD v1.0");
        badge.setTextColor(0xFF38BDF8);
        badge.setTextSize(12f);
        badge.setTypeface(Typeface.DEFAULT_BOLD);
        badge.setLetterSpacing(0.14f);
        badge.setPadding(dp(12), dp(5), dp(12), dp(5));
        badge.setBackground(roundedBg(0x1F38BDF8, 0x6638BDF8, dp(8)));
        card.addView(badge);

        waitingTitle = new TextView(this);
        waitingTitle.setText("Conecte a Matribox II Pro via USB-C");
        waitingTitle.setTextColor(0xFFF1F5F9);
        waitingTitle.setTextSize(20f);
        waitingTitle.setTypeface(Typeface.DEFAULT_BOLD);
        waitingTitle.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams tLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        tLp.topMargin = dp(14);
        card.addView(waitingTitle, tLp);

        waitingSub = new TextView(this);
        waitingSub.setText("Use um cabo USB-C / OTG direto no Android.\n"
                + "A tela 480×272 da pedaleira será espelhada automaticamente com touch funcional.");
        waitingSub.setTextColor(0xFF8B9AB0);
        waitingSub.setTextSize(13f);
        waitingSub.setGravity(Gravity.CENTER);
        LinearLayout.LayoutParams sLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        sLp.topMargin = dp(8);
        card.addView(waitingSub, sLp);

        TextView retryBtn = makeActionButton("Reconectar USB", 0xFF38BDF8, 0xFF07131E, 0xFF38BDF8);
        retryBtn.setOnClickListener(v -> link.reconnect());
        LinearLayout.LayoutParams bLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        bLp.topMargin = dp(18);
        card.addView(retryBtn, bLp);

        return box;
    }

    private LinearLayout buildFloatingPill() {
        LinearLayout pill = new LinearLayout(this);
        pill.setOrientation(LinearLayout.HORIZONTAL);
        pill.setGravity(Gravity.CENTER_VERTICAL);
        pill.setPadding(dp(11), dp(6), dp(13), dp(6));
        pill.setBackground(roundedBg(0xDD11161F, 0xCC263347, dp(20)));

        statusDot = new View(this);
        LinearLayout.LayoutParams dotLp = new LinearLayout.LayoutParams(dp(8), dp(8));
        dotLp.rightMargin = dp(7);
        pill.addView(statusDot, dotLp);
        setDotColor(0xFFF5A623);

        pillLabel = new TextView(this);
        pillLabel.setText("AGUARDANDO");
        pillLabel.setTextColor(0xFFF1F5F9);
        pillLabel.setTextSize(11f);
        pillLabel.setTypeface(Typeface.DEFAULT_BOLD);
        pillLabel.setLetterSpacing(0.08f);
        pill.addView(pillLabel);

        pill.setOnClickListener(v -> toggleDrawer());
        return pill;
    }

    private void setDotColor(int argb) {
        GradientDrawable gd = new GradientDrawable();
        gd.setShape(GradientDrawable.OVAL);
        gd.setColor(argb);
        statusDot.setBackground(gd);
    }

    private void toggleDrawer() {
        drawerOpen = !drawerOpen;
        drawerPanel.setVisibility(drawerOpen ? View.VISIBLE : View.GONE);
        pillToggle.setBackground(roundedBg(
                drawerOpen ? 0xEE18202C : 0xDD11161F,
                drawerOpen ? 0xFF38BDF8 : 0xCC263347,
                dp(20)));
    }

    private LinearLayout buildControlDrawer() {
        LinearLayout outer = new LinearLayout(this);
        outer.setOrientation(LinearLayout.VERTICAL);
        outer.setBackgroundColor(0xF50D1119);
        outer.setPadding(dp(10), dp(46), dp(10), dp(10));
        outer.setClickable(true);

        ScrollView scroll = new ScrollView(this);
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(col, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        outer.addView(scroll, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 1f));

        // Status / FPS telemetry card
        statsText = new TextView(this);
        statsText.setText("Aguardando conexão USB...");
        statsText.setTextColor(0xFF94A3B8);
        statsText.setTextSize(10.5f);
        statsText.setTypeface(Typeface.MONOSPACE);
        statsText.setPadding(dp(8), dp(7), dp(8), dp(7));
        statsText.setBackground(roundedBg(0xFF11161F, 0xFF1E293B, dp(8)));
        LinearLayout.LayoutParams stLp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        stLp.bottomMargin = dp(4);
        col.addView(statsText, stLp);

        // Quick navigation buttons
        col.addView(sectionLabel("BOTÕES DO PAINEL"));
        col.addView(buttonRow(
                holdButton("BACK", MirrorProtocol.BTN_EXIT, 0xFF18202C, 0xFF2B384D),
                holdButton("SAVE", MirrorProtocol.BTN_SAVE, 0xFF2B2112, 0xFF8A5D1E),
                holdButton("EFX",  MirrorProtocol.BTN_EFX,  0xFF18202C, 0xFF2B384D)));
        col.addView(buttonRow(
                holdButton("DRUM",   MirrorProtocol.BTN_DRUM,   0xFF141B26, 0xFF232E40),
                holdButton("GLOBAL", MirrorProtocol.BTN_GLOBAL, 0xFF141B26, 0xFF232E40),
                holdButton("CTRL",   MirrorProtocol.BTN_CTRL,   0xFF141B26, 0xFF232E40)));

        // Footswitches & Bank
        col.addView(sectionLabel("FOOTSWITCHES"));
        col.addView(buttonRow(
                holdButton("FS A", MirrorProtocol.BTN_FS_A, 0xFF132229, 0xFF1F4252),
                holdButton("FS B", MirrorProtocol.BTN_FS_B, 0xFF132229, 0xFF1F4252),
                holdButton("FS C", MirrorProtocol.BTN_FS_C, 0xFF132229, 0xFF1F4252),
                holdButton("FS D", MirrorProtocol.BTN_FS_D, 0xFF132229, 0xFF1F4252)));
        col.addView(buttonRow(
                holdButton("BANK -", MirrorProtocol.BTN_BANK_DOWN, 0xFF141B26, 0xFF232E40),
                holdButton("BANK +", MirrorProtocol.BTN_BANK_UP,   0xFF141B26, 0xFF232E40)));

        // Encoders (MENU + K1..K3)
        col.addView(sectionLabel("KNOBS / ENCODERS"));
        col.addView(encoderRow("MENU", MirrorProtocol.ENC_MENU, true));
        col.addView(encoderRow("K1",   MirrorProtocol.ENC_KNOB1, false));
        col.addView(encoderRow("K2",   MirrorProtocol.ENC_KNOB2, false));
        col.addView(encoderRow("K3",   MirrorProtocol.ENC_KNOB3, false));

        // Utility actions
        col.addView(sectionLabel("ESPELHAMENTO"));
        LinearLayout utilRow = new LinearLayout(this);
        utilRow.setOrientation(LinearLayout.HORIZONTAL);
        TextView refBtn = makeActionButton("Atualizar", 0xFF18202C, 0xFFF1F5F9, 0xFF2B384D);
        refBtn.setOnClickListener(v -> protocol.requestFullRefresh());
        LinearLayout.LayoutParams lp1 = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        lp1.rightMargin = dp(4);
        utilRow.addView(refBtn, lp1);

        TextView reconBtn = makeActionButton("Reconectar", 0xFF122331, 0xFF38BDF8, 0xFF1F4E6B);
        reconBtn.setOnClickListener(v -> link.reconnect());
        LinearLayout.LayoutParams lp2 = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f);
        lp2.leftMargin = dp(4);
        utilRow.addView(reconBtn, lp2);
        col.addView(utilRow);

        return outer;
    }

    private TextView sectionLabel(String text) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setTextColor(0xFF64748B);
        tv.setTextSize(10f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setLetterSpacing(0.10f);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(9);
        lp.bottomMargin = dp(4);
        tv.setLayoutParams(lp);
        return tv;
    }

    private LinearLayout buttonRow(View... views) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        rlp.bottomMargin = dp(5);
        row.setLayoutParams(rlp);
        for (int i = 0; i < views.length; i++) {
            LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(0, dp(34), 1f);
            if (i > 0) lp.leftMargin = dp(4);
            row.addView(views[i], lp);
        }
        return row;
    }

    private TextView holdButton(String label, final int btnMask, final int bgColor, final int strokeColor) {
        TextView tv = new TextView(this);
        tv.setText(label);
        tv.setGravity(Gravity.CENTER);
        tv.setTextColor(0xFFF1F5F9);
        tv.setTextSize(11.5f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setBackground(roundedBg(bgColor, strokeColor, dp(7)));
        tv.setOnTouchListener((v, ev) -> {
            int a = ev.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN) {
                v.setBackground(roundedBg(0xFF38BDF8, 0xFF38BDF8, dp(7)));
                ((TextView) v).setTextColor(0xFF07131E);
                protocol.setButtonHeld(btnMask, true);
                return true;
            } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) {
                v.setBackground(roundedBg(bgColor, strokeColor, dp(7)));
                ((TextView) v).setTextColor(0xFFF1F5F9);
                protocol.setButtonHeld(btnMask, false);
                return true;
            }
            return false;
        });
        return tv;
    }

    private LinearLayout encoderRow(String name, final int encIdx, boolean hasPush) {
        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        row.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams rlp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, dp(32));
        rlp.bottomMargin = dp(4);
        row.setLayoutParams(rlp);

        TextView lbl = new TextView(this);
        lbl.setText(name);
        lbl.setTextColor(0xFF94A3B8);
        lbl.setTextSize(11.5f);
        lbl.setTypeface(Typeface.DEFAULT_BOLD);
        row.addView(lbl, new LinearLayout.LayoutParams(dp(44), ViewGroup.LayoutParams.WRAP_CONTENT));

        TextView minus = makeTinyStepBtn("−", () -> protocol.turnEncoder(encIdx, -1));
        TextView plus  = makeTinyStepBtn("+", () -> protocol.turnEncoder(encIdx, +1));
        LinearLayout.LayoutParams slp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f);
        row.addView(minus, slp);

        if (hasPush) {
            TextView push = holdButton("OK", MirrorProtocol.BTN_MENU, 0xFF122331, 0xFF1F4E6B);
            LinearLayout.LayoutParams plp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f);
            plp.leftMargin = dp(4);
            row.addView(push, plp);
        }

        LinearLayout.LayoutParams plp2 = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.MATCH_PARENT, 1f);
        plp2.leftMargin = dp(4);
        row.addView(plus, plp2);
        return row;
    }

    private TextView makeTinyStepBtn(String text, Runnable action) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setGravity(Gravity.CENTER);
        tv.setTextColor(0xFFF1F5F9);
        tv.setTextSize(16f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setBackground(roundedBg(0xFF141B26, 0xFF232E40, dp(7)));
        tv.setOnTouchListener((v, ev) -> {
            int a = ev.getActionMasked();
            if (a == MotionEvent.ACTION_DOWN) {
                v.setBackground(roundedBg(0xFF38BDF8, 0xFF38BDF8, dp(7)));
                ((TextView) v).setTextColor(0xFF07131E);
            } else if (a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL) {
                v.setBackground(roundedBg(0xFF141B26, 0xFF232E40, dp(7)));
                ((TextView) v).setTextColor(0xFFF1F5F9);
                if (a == MotionEvent.ACTION_UP) action.run();
            }
            return true;
        });
        return tv;
    }

    private TextView makeActionButton(String text, int bg, int fg, int stroke) {
        TextView tv = new TextView(this);
        tv.setText(text);
        tv.setGravity(Gravity.CENTER);
        tv.setTextColor(fg);
        tv.setTextSize(12f);
        tv.setTypeface(Typeface.DEFAULT_BOLD);
        tv.setPadding(dp(12), dp(9), dp(12), dp(9));
        tv.setBackground(roundedBg(bg, stroke, dp(8)));
        return tv;
    }

    private GradientDrawable roundedBg(int fillColor, int strokeColor, int radiusPx) {
        GradientDrawable gd = new GradientDrawable();
        gd.setColor(fillColor);
        gd.setStroke(dp(1), strokeColor);
        gd.setCornerRadius(radiusPx);
        return gd;
    }

    private int dp(int v) {
        return Math.round(v * getResources().getDisplayMetrics().density);
    }
}
