package com.detip.game;

import android.content.Context;
import android.graphics.Insets;
import android.graphics.Matrix;
import android.os.Build;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.SurfaceHolder;
import android.view.View;
import android.view.WindowInsets;

import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/**
 * The surface the game draws on, which may hold fewer pixels than the screen: the display hardware then scales it, where the
 * game would spend a full screen pass of the GPU's time on it (docs/native_android.md). SDL takes a touch's place and the
 * screen's unsafe edges in the surface's own pixels, so both are scaled to them from the screen's.
 */
class DetipSurface extends SDLSurface {
    private int lines = 0;

    DetipSurface(Context context) {
        super(context);
        View.OnGenericMotionListener listener = (View.OnGenericMotionListener) SDLActivity.getMotionListener();
        setOnGenericMotionListener((view, event) -> scaled(event, (scaledEvent) -> listener.onGenericMotion(view, scaledEvent)));
    }

    /** The surface's height in pixels, its width in the screen's own shape; 0 for the screen's own size. On the UI thread. */
    void setLines(int newLines) {
        lines = newLines;
        applyLines(getWidth(), getHeight());
    }

    /** The whole of the place it is given: a SurfaceView else takes the size of its pixels, and nothing is scaled. */
    @Override
    protected void onMeasure(int widthSpec, int heightSpec) {
        setMeasuredDimension(MeasureSpec.getSize(widthSpec), MeasureSpec.getSize(heightSpec));
    }

    @Override
    protected void onSizeChanged(int width, int height, int oldWidth, int oldHeight) {
        super.onSizeChanged(width, height, oldWidth, oldHeight);
        applyLines(width, height);
    }

    @Override
    public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
        super.surfaceChanged(holder, format, width, height);
        requestApplyInsets();  // in the new size's pixels
    }

    @Override
    public WindowInsets onApplyWindowInsets(View view, WindowInsets insets) {
        WindowInsets left = super.onApplyWindowInsets(view, insets);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && isScaled()) {
            // SDL's own, over the ones it has just taken in the screen's pixels.
            Insets edges = insets.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.systemGestures() | WindowInsets.Type.mandatorySystemGestures() | WindowInsets.Type.tappableElement() | WindowInsets.Type.displayCutout());
            float x = mWidth / getWidth();
            float y = mHeight / getHeight();
            SDLActivity.onNativeInsetsChanged(Math.round(edges.left * x), Math.round(edges.right * x), Math.round(edges.top * y), Math.round(edges.bottom * y));
        }
        return left;
    }

    @Override
    public boolean onTouch(View view, MotionEvent event) {
        return scaled(event, (scaledEvent) -> super.onTouch(view, scaledEvent));
    }

    private void applyLines(int width, int height) {
        if (width == 0 || height == 0) {
            return;  // not laid out yet: onSizeChanged follows
        }
        if (lines == 0 || lines >= height) {
            getHolder().setSizeFromLayout();
        } else {
            // Even, as the game's own frame is (game/render/render_size.h), so that the two are the same size.
            getHolder().setFixedSize(Math.max(Math.round(lines * (float) width / height * 0.5f) * 2, 2), lines);
        }
    }

    private boolean isScaled() {
        return mWidth > 1 && mHeight > 1 && getWidth() > 0 && getHeight() > 0 && (mWidth != getWidth() || mHeight != getHeight());
    }

    private interface Handler {
        boolean handle(MotionEvent event);
    }

    /** Hands `event` on with its places in the surface's pixels; a controller's sticks, which have no place, as they are. */
    private boolean scaled(MotionEvent event, Handler handler) {
        if (!isScaled() || !event.isFromSource(InputDevice.SOURCE_CLASS_POINTER)) {
            return handler.handle(event);
        }
        Matrix toSurface = new Matrix();
        toSurface.setScale(mWidth / getWidth(), mHeight / getHeight());
        MotionEvent scaledEvent = MotionEvent.obtain(event);
        scaledEvent.transform(toSurface);
        boolean isHandled = handler.handle(scaledEvent);
        scaledEvent.recycle();
        return isHandled;
    }
}
