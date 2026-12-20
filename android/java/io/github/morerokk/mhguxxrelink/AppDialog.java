// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 MEKCCK and MHRelink (Android first-run / import dialog theme)
//
// The app's own dialog: a dark bronze panel with the MHGUXX-Relink icon and wordmark, gold accents, scrollable
// message, optional indeterminate progress bar, single-choice list and gold buttons. All text goes through UiText
// (Chinese for Chinese systems/settings, otherwise the original English). Used by the first-run / import / error
// dialogs (ImportActivity and the SDL message boxes in MHGUActivity) instead of the plain system AlertDialog.
package io.github.morerokk.mhguxxrelink;

import android.app.Dialog;
import android.content.Context;
import android.content.DialogInterface;
import android.content.res.ColorStateList;
import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import android.graphics.Color;
import android.graphics.Typeface;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.StateListDrawable;
import android.os.Handler;
import android.os.Looper;
import android.util.DisplayMetrics;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.ImageView;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.InputStream;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

final class AppDialog {
    static final int BUTTON_POSITIVE = DialogInterface.BUTTON_POSITIVE;
    static final int BUTTON_NEGATIVE = DialogInterface.BUTTON_NEGATIVE;
    static final int BUTTON_NEUTRAL = DialogInterface.BUTTON_NEUTRAL;

    private static final int C_PANEL_TOP = 0xff241c16, C_PANEL_BOTTOM = 0xff120e0b;
    private static final int C_GOLD = 0xffe9be69, C_GOLD_HI = 0xffffe7b0, C_GOLD_DIM = 0xffc9a25a;
    private static final int C_CREAM = 0xffefe9da, C_CREAM_DIM = 0xffc9c0b0;
    private static final int C_BTN_BG = 0xff2a221a, C_BTN_BG_PRESS = 0xff3d301e, C_BTN_BG_FOCUS = 0xff3b2e1b;
    private static final int C_BTN_TEXT = 0xff1b1511;

    private final Context ctx;
    private final Dialog dialog;
    private final LinearLayout root;
    private TextView message;
    private final ProgressBar progress;
    private final Map<Integer, Button> buttons = new HashMap<>();
    private final int dp1;

    // ---- builder

    static final class Builder {
        private final Context ctx;
        private CharSequence title = "", message = "";
        private boolean cancelable = false, progress = false, preserveOrder = false;
        private CharSequence[] items;
        private int checked;
        private DialogInterface.OnClickListener itemListener;
        private final List<Spec> specs = new ArrayList<>();
        private int customOrder = 0, nextCustomId = -4;

        Builder(Context ctx) { this.ctx = ctx; }

        Builder setTitle(CharSequence title) { this.title = title == null ? "" : title; return this; }
        Builder setMessage(CharSequence message) { this.message = message == null ? "" : message; return this; }
        Builder setCancelable(boolean cancelable) { this.cancelable = cancelable; return this; }
        Builder setProgress(boolean progress) { this.progress = progress; return this; }

        Builder setPositiveButton(CharSequence text, DialogInterface.OnClickListener listener) {
            specs.add(new Spec(BUTTON_POSITIVE, 2, true, text, listener));
            return this;
        }

        Builder setNegativeButton(CharSequence text, DialogInterface.OnClickListener listener) {
            specs.add(new Spec(BUTTON_NEGATIVE, 0, false, text, listener));
            return this;
        }

        Builder setNeutralButton(CharSequence text, DialogInterface.OnClickListener listener) {
            specs.add(new Spec(BUTTON_NEUTRAL, 1, false, text, listener));
            return this;
        }

        // Ordered buttons for the SDL message boxes: order kept as given, primary is the main (rightmost) choice.
        Builder addButton(CharSequence text, boolean primary, DialogInterface.OnClickListener listener) {
            preserveOrder = true;
            int id = primary ? BUTTON_POSITIVE : nextCustomId--;
            specs.add(new Spec(id, customOrder++, primary, text, listener));
            return this;
        }

        Builder setSingleChoiceItems(CharSequence[] items, int checked, DialogInterface.OnClickListener listener) {
            this.items = items;
            this.checked = checked;
            this.itemListener = listener;
            return this;
        }

        AppDialog create() { return new AppDialog(this); }
        AppDialog show() { return create().show(); }
    }

    private static final class Spec {
        final int id, order;
        boolean primary;
        final CharSequence text;
        final DialogInterface.OnClickListener listener;
        Spec(int id, int order, boolean primary, CharSequence text, DialogInterface.OnClickListener listener) {
            this.id = id; this.order = order; this.primary = primary; this.text = text; this.listener = listener;
        }
    }

    // ---- construction

    private AppDialog(Builder b) {
        ctx = b.ctx;
        dp1 = dp(1);
        root = new LinearLayout(ctx);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(22), dp(18), dp(22), dp(16));
        root.setBackground(panelBackground());
        root.setElevation(dp(14));
        root.setFocusableInTouchMode(true);

        buildHeader(b.title);
        buildBody(b.message);
        if (b.items != null) buildItems(b.items, b.checked, b.itemListener);

        progress = new ProgressBar(ctx, null, android.R.attr.progressBarStyleHorizontal);
        progress.setIndeterminate(true);
        progress.setIndeterminateTintList(ColorStateList.valueOf(C_GOLD));
        progress.setLayoutParams(new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(4)));
        ((LinearLayout.LayoutParams) progress.getLayoutParams()).topMargin = dp(10);
        progress.setVisibility(b.progress ? View.VISIBLE : View.GONE);
        root.addView(progress);

        buildButtons(b);

        dialog = new Dialog(ctx, android.R.style.Theme_DeviceDefault_Dialog_NoActionBar);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setContentView(root);
        dialog.setCancelable(b.cancelable);
        dialog.setCanceledOnTouchOutside(b.cancelable);
    }

    private void buildHeader(CharSequence rawTitle) {
        LinearLayout head = new LinearLayout(ctx);
        head.setOrientation(LinearLayout.HORIZONTAL);
        head.setGravity(Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams hp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        hp.bottomMargin = dp(14);
        head.setLayoutParams(hp);

        Bitmap icon = loadIcon();
        if (icon != null) {
            ImageView iv = new ImageView(ctx);
            iv.setImageBitmap(icon);
            LinearLayout.LayoutParams ip = new LinearLayout.LayoutParams(dp(54), dp(54));
            iv.setLayoutParams(ip);
            head.addView(iv);
        }

        LinearLayout col = new LinearLayout(ctx);
        col.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams cp = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
        cp.leftMargin = icon != null ? dp(13) : 0;
        col.setLayoutParams(cp);

        String brand = "MHGUXX-Relink";
        String title = UiText.t(ctx, rawTitle == null ? "" : rawTitle.toString()).trim();
        TextView t1 = new TextView(ctx);
        t1.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        t1.setTextColor(C_GOLD);
        t1.setIncludeFontPadding(false);
        if (title.isEmpty() || brand.equalsIgnoreCase(title)) {
            t1.setText(brand);
            t1.setTextSize(TypedValue.COMPLEX_UNIT_SP, 22);
            t1.setLetterSpacing(0.01f);
            col.addView(t1);
        } else {
            TextView tag = new TextView(ctx);
            tag.setText(brand);
            tag.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
            tag.setTextColor(C_GOLD_DIM);
            tag.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
            tag.setLetterSpacing(0.08f);
            tag.setIncludeFontPadding(false);
            col.addView(tag);
            LinearLayout.LayoutParams tp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            tp.topMargin = dp(3);
            t1.setLayoutParams(tp);
            t1.setText(title);
            t1.setTextSize(TypedValue.COMPLEX_UNIT_SP, 21);
            col.addView(t1);
        }
        head.addView(col);
        root.addView(head);
    }

    private void buildBody(CharSequence raw) {
        message = new TextView(ctx);
        message.setText(UiText.t(ctx, raw == null ? "" : raw));
        message.setTextColor(C_CREAM);
        message.setTextSize(TypedValue.COMPLEX_UNIT_SP, 15);
        message.setLineSpacing(dp(3), 1f);
        message.setIncludeFontPadding(false);
        message.setTextIsSelectable(false);

        MaxScrollView scroll = new MaxScrollView(ctx, maxBodyHeight());
        scroll.addView(message, new ScrollView.LayoutParams(ScrollView.LayoutParams.MATCH_PARENT, ScrollView.LayoutParams.WRAP_CONTENT));
        LinearLayout.LayoutParams sp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        scroll.setLayoutParams(sp);
        root.addView(scroll);
    }

    private void buildItems(CharSequence[] rawItems, int checked, final DialogInterface.OnClickListener listener) {
        LinearLayout list = new LinearLayout(ctx);
        list.setOrientation(LinearLayout.VERTICAL);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        lp.topMargin = dp(6);
        list.setLayoutParams(lp);
        for (int i = 0; i < rawItems.length; i++) {
            final int idx = i;
            final String label = UiText.t(ctx, rawItems[i] == null ? "" : rawItems[i].toString());
            boolean on = i == checked;
            TextView row = new TextView(ctx);
            row.setText((on ? "●  " : "○  ") + label);
            row.setTextColor(on ? C_GOLD : C_CREAM);
            row.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
            row.setTypeface(Typeface.create("sans-serif", on ? Typeface.BOLD : Typeface.NORMAL));
            row.setIncludeFontPadding(false);
            row.setGravity(Gravity.CENTER_VERTICAL);
            row.setPadding(dp(12), dp(11), dp(12), dp(11));
            row.setFocusable(true);
            row.setClickable(true);
            GradientDrawable bg = new GradientDrawable();
            bg.setCornerRadius(dp(10));
            bg.setColor(on ? 0xff3b2e1b : 0x00000000);
            if (on) bg.setStroke(dp(1), C_GOLD_DIM);
            row.setBackground(bg);
            row.setOnClickListener(new View.OnClickListener() {
                @Override public void onClick(View v) {
                    if (listener != null) listener.onClick(dialog, idx);
                }
            });
            LinearLayout.LayoutParams rp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
            rp.topMargin = i == 0 ? 0 : dp(4);
            list.addView(row, rp);
        }
        root.addView(list);
    }

    private void buildButtons(Builder b) {
        List<Spec> specs = new ArrayList<>(b.specs);
        if (specs.isEmpty()) return;
        if (!b.preserveOrder) {
            Collections.sort(specs, new Comparator<Spec>() {
                @Override public int compare(Spec x, Spec y) { return Integer.compare(x.order, y.order); }
            });
        }
        boolean anyPrimary = false;
        for (Spec s : specs) if (s.primary) anyPrimary = true;
        if (!anyPrimary) specs.get(specs.size() - 1).primary = true;

        LinearLayout bar = new LinearLayout(ctx);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setGravity(Gravity.END | Gravity.CENTER_VERTICAL);
        LinearLayout.LayoutParams bp = new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        bp.topMargin = dp(18);
        bar.setLayoutParams(bp);

        for (int i = 0; i < specs.size(); i++) {
            final Spec s = specs.get(i);
            final Button btn = new Button(ctx);
            btn.setText(UiText.t(ctx, s.text == null ? "" : s.text));
            btn.setAllCaps(false);
            btn.setTextSize(TypedValue.COMPLEX_UNIT_SP, specs.size() >= 3 ? 14 : 15);
            btn.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
            btn.setTextColor(s.primary ? C_BTN_TEXT : C_GOLD);
            btn.setBackground(buttonBackground(s.primary));
            btn.setGravity(Gravity.CENTER);
            btn.setSingleLine(false);
            btn.setMaxLines(2);
            btn.setIncludeFontPadding(false);
            btn.setMinWidth(0);
            btn.setMinimumWidth(0);
            btn.setMinHeight(0);
            btn.setMinimumHeight(0);
            btn.setPadding(dp(8), dp(11), dp(8), dp(11));
            btn.setElevation(0);
            btn.setStateListAnimator(null);
            btn.setFocusable(true);
            btn.setClickable(true);
            LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1f);
            if (i > 0) p.leftMargin = dp(8);
            btn.setLayoutParams(p);
            btn.setOnClickListener(new View.OnClickListener() {
                @Override public void onClick(View v) {
                    if (s.listener != null) s.listener.onClick(dialog, s.id);
                    dismiss();
                }
            });
            buttons.put(s.id, btn);
            bar.addView(btn);
        }
        root.addView(bar);
    }

    // ---- API used by ImportActivity / MHGUActivity

    AppDialog show() {
        try {
            if (!dialog.isShowing()) dialog.show();
            Window w = dialog.getWindow();
            if (w != null) {
                w.setBackgroundDrawable(new ColorDrawable(Color.TRANSPARENT));
                w.addFlags(WindowManager.LayoutParams.FLAG_DIM_BEHIND);
                DisplayMetrics dm = ctx.getResources().getDisplayMetrics();
                int width = Math.min((int) (dm.widthPixels * 0.92f), dp(580));
                WindowManager.LayoutParams lp = w.getAttributes();
                lp.width = width;
                lp.height = WindowManager.LayoutParams.WRAP_CONTENT;
                lp.dimAmount = 0.72f;
                w.setAttributes(lp);
                w.setLayout(width, WindowManager.LayoutParams.WRAP_CONTENT);
            }
            root.requestFocus();
        } catch (RuntimeException e) {
            // (the activity/window went away; the caller handles the missing answer)
        }
        return this;
    }

    void hide() {
        try { dialog.hide(); } catch (RuntimeException e) { /* gone */ }
    }

    void dismiss() {
        try { if (dialog.isShowing()) dialog.dismiss(); } catch (RuntimeException e) { /* gone */ }
    }

    void setMessage(CharSequence text) {
        final String out = UiText.t(ctx, text == null ? "" : text);
        if (Looper.myLooper() == Looper.getMainLooper()) {
            message.setText(out);
        } else {
            new Handler(Looper.getMainLooper()).post(new Runnable() {
                @Override public void run() { message.setText(out); }
            });
        }
    }

    Button getButton(int which) { return buttons.get(which); }

    void setOnDismissListener(DialogInterface.OnDismissListener l) { dialog.setOnDismissListener(l); }

    void setOnKeyListener(DialogInterface.OnKeyListener l) { dialog.setOnKeyListener(l); }

    View getCurrentFocus() { return dialog.getCurrentFocus(); }

    // ---- styling helpers

    private GradientDrawable panelBackground() {
        GradientDrawable g = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM,
                new int[] {C_PANEL_TOP, C_PANEL_BOTTOM});
        g.setCornerRadius(dp(20));
        g.setStroke(dp(2), C_GOLD_DIM);
        return g;
    }

    private StateListDrawable buttonBackground(boolean primary) {
        GradientDrawable normal, pressed, focused;
        if (primary) {
            normal = rounded(C_GOLD, 0, 0);
            pressed = rounded(0xfff6d794, 0, 0);
            focused = rounded(C_GOLD_HI, dp(2), 0xfffff6dc);
        } else {
            normal = rounded(C_BTN_BG, dp(1), C_GOLD_DIM);
            pressed = rounded(C_BTN_BG_PRESS, dp(1), C_GOLD);
            focused = rounded(C_BTN_BG_FOCUS, dp(2), C_GOLD_HI);
        }
        StateListDrawable s = new StateListDrawable();
        s.addState(new int[] {android.R.attr.state_pressed}, pressed);
        s.addState(new int[] {android.R.attr.state_focused}, focused);
        s.addState(new int[] {}, normal);
        return s;
    }

    private GradientDrawable rounded(int fill, int strokeW, int strokeC) {
        GradientDrawable g = new GradientDrawable();
        g.setColor(fill);
        g.setCornerRadius(dp(12));
        if (strokeW > 0) g.setStroke(strokeW, strokeC);
        return g;
    }

    private Bitmap loadIcon() {
        try (InputStream in = ctx.getAssets().open("icon/mhguxx-relink-128.png")) {
            return BitmapFactory.decodeStream(in);
        } catch (Exception e) {
            return null;
        }
    }

    private int maxBodyHeight() {
        DisplayMetrics dm = ctx.getResources().getDisplayMetrics();
        return Math.max(dp(110), Math.min(dp(340), (int) (dm.heightPixels * 0.44f)));
    }

    private int dp(float v) {
        return (int) (v * ctx.getResources().getDisplayMetrics().density + 0.5f);
    }

    private static final class MaxScrollView extends ScrollView {
        private final int maxH;
        MaxScrollView(Context c, int maxH) {
            super(c);
            this.maxH = maxH;
            setFillViewport(false);
            setVerticalScrollBarEnabled(false);
            setOverScrollMode(View.OVER_SCROLL_IF_CONTENT_SCROLLS);
        }
        @Override protected void onMeasure(int widthSpec, int heightSpec) {
            super.onMeasure(widthSpec, MeasureSpec.makeMeasureSpec(maxH, MeasureSpec.AT_MOST));
        }
    }
}
