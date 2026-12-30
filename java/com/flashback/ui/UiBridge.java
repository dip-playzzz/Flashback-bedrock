// SPDX-License-Identifier: Apache-2.0
package com.flashback.ui;

import android.app.Activity;
import android.os.Handler;
import android.os.Looper;
import android.view.*;
import android.widget.*;

public final class UiBridge {
    private static final Handler main = new Handler(Looper.getMainLooper());
    private static Button fab;
    private static String action = "";

    public static synchronized String takeAction() {
        String a = action;
        action = "";
        return a;
    }

    private static synchronized void act(String a) { action = a; }

    public static void update(final boolean visible, final boolean playing) {
        main.post(new Runnable() { public void run() { apply(visible, playing); } });
    }

    private static void apply(boolean visible, boolean playing) {
        Activity a = findActivity();
        if (a == null) return;
        if (fab == null || fab.getContext() != a) {
            remove();
            fab = new Button(a);
            fab.setOnTouchListener(new Drag());
            fab.setOnClickListener(new View.OnClickListener() {
                public void onClick(View v) { act("toggle"); }
            });
            int size = Math.round(56 * a.getResources().getDisplayMetrics().density);
            FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(size, size, Gravity.TOP | Gravity.LEFT);
            p.leftMargin = size / 2;
            p.topMargin = size;
            ((ViewGroup) a.findViewById(android.R.id.content)).addView(fab, p);
        }
        fab.setText(playing ? "II" : "\u25B6");
        fab.setVisibility(visible ? View.VISIBLE : View.GONE);
    }

    private static void remove() {
        if (fab != null && fab.getParent() != null) ((ViewGroup) fab.getParent()).removeView(fab);
    }

    private static final class Drag implements View.OnTouchListener {
        float downX, downY;
        int left, top;
        boolean moved;

        public boolean onTouch(View v, MotionEvent e) {
            FrameLayout.LayoutParams p = (FrameLayout.LayoutParams) v.getLayoutParams();
            float dx = e.getRawX() - downX, dy = e.getRawY() - downY;
            switch (e.getActionMasked()) {
                case MotionEvent.ACTION_DOWN:
                    downX = e.getRawX(); downY = e.getRawY();
                    left = p.leftMargin; top = p.topMargin;
                    moved = false;
                    return true;
                case MotionEvent.ACTION_MOVE:
                    if (!moved && Math.abs(dx) + Math.abs(dy) < 8 * v.getResources().getDisplayMetrics().density) return true;
                    moved = true;
                    View host = (View) v.getParent();
                    p.leftMargin = Math.max(0, Math.min(Math.round(left + dx), host.getWidth() - v.getWidth()));
                    p.topMargin = Math.max(0, Math.min(Math.round(top + dy), host.getHeight() - v.getHeight()));
                    v.setLayoutParams(p);
                    return true;
                case MotionEvent.ACTION_UP:
                    if (!moved) v.performClick();
                    return true;
                default:
                    return true;
            }
        }
    }
    private static Activity findActivity() {
        try {
            Class<?> at = Class.forName("android.app.ActivityThread");
            Object thread = at.getMethod("currentActivityThread").invoke(null);
            java.lang.reflect.Field f = at.getDeclaredField("mActivities");
            f.setAccessible(true);
            java.util.Map<?, ?> map = (java.util.Map<?, ?>) f.get(thread);
            if (map == null) return null;
            Activity fallback = null;
            for (Object rec : map.values()) {
                java.lang.reflect.Field act = rec.getClass().getDeclaredField("activity");
                act.setAccessible(true);
                Activity a = (Activity) act.get(rec);
                if (a == null) continue;
                java.lang.reflect.Field paused = rec.getClass().getDeclaredField("paused");
                paused.setAccessible(true);
                if (!paused.getBoolean(rec)) return a;
                fallback = a;
            }
            return fallback;
        } catch (Throwable ignored) { }
        return null;
    }
}
