package com.waveod.mirror;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Rect;
import android.graphics.RectF;
import android.view.MotionEvent;
import android.view.View;

/**
 * Fullscreen 480x272 pedal LCD mirror surface with exact touch-to-LCD coordinate mapping
 * and subtle visual touch feedback.
 */
public final class MirrorView extends View {
    public static final int LCD_W = 480;
    public static final int LCD_H = 272;

    public interface TouchListener {
        void onLcdTouch(int action, int x, int y);
    }

    private final Bitmap framebuffer;
    private final Object fbLock = new Object();
    private final Rect srcRect = new Rect(0, 0, LCD_W, LCD_H);
    private final RectF dstRect = new RectF();
    private final Paint bmpPaint = new Paint(Paint.FILTER_BITMAP_FLAG);
    private final Paint borderPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint touchRingPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Paint touchFillPaint = new Paint(Paint.ANTI_ALIAS_FLAG);

    private TouchListener touchListener;
    private boolean touchActive = false;
    private int touchLcdX = 0;
    private int touchLcdY = 0;
    private boolean hasFrame = false;

    public MirrorView(Context context) {
        super(context);
        framebuffer = Bitmap.createBitmap(LCD_W, LCD_H, Bitmap.Config.RGB_565);
        framebuffer.eraseColor(0xFF0A0D12);

        borderPaint.setStyle(Paint.Style.STROKE);
        borderPaint.setColor(0xFF1E293B);
        borderPaint.setStrokeWidth(2f);

        touchRingPaint.setStyle(Paint.Style.STROKE);
        touchRingPaint.setColor(0xCC38BDF8);
        touchRingPaint.setStrokeWidth(3f);

        touchFillPaint.setStyle(Paint.Style.FILL);
        touchFillPaint.setColor(0x2E38BDF8);

        setBackgroundColor(0xFF0A0D12);
        setKeepScreenOn(true);
    }

    public void setTouchListener(TouchListener listener) {
        this.touchListener = listener;
    }

    public boolean hasFrame() {
        return hasFrame;
    }

    public void clearFrame() {
        synchronized (fbLock) {
            framebuffer.eraseColor(0xFF0A0D12);
            hasFrame = false;
        }
        postInvalidate();
    }

    /** Copy a full 480x272 RGB565 short buffer into the display bitmap safely from any thread. */
    public void updateFromRgb565(short[] rgb565) {
        synchronized (fbLock) {
            java.nio.ShortBuffer buf = java.nio.ShortBuffer.wrap(rgb565);
            framebuffer.copyPixelsFromBuffer(buf);
            hasFrame = true;
        }
        postInvalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int oldw, int oldh) {
        super.onSizeChanged(w, h, oldw, oldh);
        computeDstRect(w, h);
    }

    private void computeDstRect(int vw, int vh) {
        if (vw <= 0 || vh <= 0) return;
        float scaleX = (float) vw / LCD_W;
        float scaleY = (float) vh / LCD_H;
        float scale = Math.min(scaleX, scaleY);
        float rw = LCD_W * scale;
        float rh = LCD_H * scale;
        float left = (vw - rw) * 0.5f;
        float top = (vh - rh) * 0.5f;
        dstRect.set(left, top, left + rw, top + rh);
    }

    @Override
    protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        if (dstRect.isEmpty()) {
            computeDstRect(getWidth(), getHeight());
        }
        synchronized (fbLock) {
            canvas.drawBitmap(framebuffer, srcRect, dstRect, bmpPaint);
        }
        canvas.drawRect(dstRect, borderPaint);

        if (touchActive) {
            float sx = dstRect.left + (touchLcdX + 0.5f) * (dstRect.width() / LCD_W);
            float sy = dstRect.top + (touchLcdY + 0.5f) * (dstRect.height() / LCD_H);
            float r = Math.max(14f, dstRect.width() / 42f);
            canvas.drawCircle(sx, sy, r, touchFillPaint);
            canvas.drawCircle(sx, sy, r, touchRingPaint);
        }
    }

    @Override
    public boolean onTouchEvent(MotionEvent event) {
        if (dstRect.width() <= 1f || dstRect.height() <= 1f) return false;
        int action = event.getActionMasked();
        float fx = (event.getX() - dstRect.left) / dstRect.width();
        float fy = (event.getY() - dstRect.top) / dstRect.height();

        // Ignore touches starting outside the mirrored screen bezel
        if (action == MotionEvent.ACTION_DOWN && (fx < -0.02f || fx > 1.02f || fy < -0.02f || fy > 1.02f)) {
            return false;
        }

        int lx = Math.max(0, Math.min(LCD_W - 1, Math.round(fx * (LCD_W - 1))));
        int ly = Math.max(0, Math.min(LCD_H - 1, Math.round(fy * (LCD_H - 1))));

        switch (action) {
            case MotionEvent.ACTION_DOWN:
                touchActive = true;
                touchLcdX = lx;
                touchLcdY = ly;
                invalidate();
                if (touchListener != null) touchListener.onLcdTouch(MotionEvent.ACTION_DOWN, lx, ly);
                return true;
            case MotionEvent.ACTION_MOVE:
                if (!touchActive) return false;
                touchLcdX = lx;
                touchLcdY = ly;
                invalidate();
                if (touchListener != null) touchListener.onLcdTouch(MotionEvent.ACTION_MOVE, lx, ly);
                return true;
            case MotionEvent.ACTION_UP:
            case MotionEvent.ACTION_CANCEL:
                if (!touchActive) return false;
                touchActive = false;
                touchLcdX = lx;
                touchLcdY = ly;
                invalidate();
                if (touchListener != null) touchListener.onLcdTouch(MotionEvent.ACTION_UP, lx, ly);
                return true;
            default:
                return super.onTouchEvent(event);
        }
    }
}
