// The app's single entry: choose MHGU or MHXX. Each game keeps its own files, mods, saves and settings.
package io.github.morerokk.mhguxxrelink;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.IOException;
import java.io.InputStream;

public final class GameSelectActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        boolean hasMhxx = false;
        try (InputStream marker = getAssets().open("mhxx_present")) {
            hasMhxx = true;
        } catch (IOException e) {
            // (MHXX was not built into this APK)
        }
        final boolean mhxx = hasMhxx;
        float density = getResources().getDisplayMetrics().density;
        int gap = (int)(16 * density);

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setBackgroundColor(0xFF17120E);
        LinearLayout page = new LinearLayout(this);
        page.setOrientation(LinearLayout.VERTICAL);
        page.setGravity(Gravity.CENTER);
        page.setPadding(gap, gap, gap, gap);

        TextView title = new TextView(this);
        title.setText("MHGUXX-Relink");
        title.setTextColor(0xFFE8D6A8);
        title.setTextSize(28);
        title.setGravity(Gravity.CENTER);
        page.addView(title);

        TextView note = new TextView(this);
        note.setText(mhxx
                ? "Choose a game\nEach game keeps its own files, mods, saves and settings."
                : "Monster Hunter Generations Ultimate");
        note.setTextColor(0xFFF4E8C8);
        note.setTextSize(16);
        note.setGravity(Gravity.CENTER);
        note.setPadding(0, gap, 0, gap);
        page.addView(note);

        LinearLayout row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        Button mhgu = choice("MHGU\nGenerations Ultimate", 0xFF2A2118);
        mhgu.setOnClickListener(v -> open(MHGUActivity.class));
        row.addView(mhgu);
        if (mhxx) {
            Button xx = choice("MHXX\nDouble Cross", 0xFF2A2118);
            xx.setOnClickListener(v -> open(MHXXActivity.class));
            row.addView(xx);
        }
        page.addView(row);
        scroll.addView(page);
        setContentView(scroll);
        mhgu.requestFocus();
    }

    private Button choice(String text, int color) {
        Button button = new Button(this);
        button.setText(text);
        button.setTextColor(0xFFF4E8C8);
        button.setTextSize(18);
        button.setAllCaps(false);
        button.setBackgroundColor(color);
        int gap = (int)(12 * getResources().getDisplayMetrics().density);
        button.setPadding(gap, gap, gap, gap);
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1);
        params.setMargins(gap / 2, 0, gap / 2, 0);
        button.setLayoutParams(params);
        button.setFocusable(true);
        return button;
    }

    private void open(Class<?> activity) {
        startActivity(new Intent(this, activity));
        finish();
    }
}
