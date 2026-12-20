// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (cloud save improvements and auto cloud save; adapted from MHGU-Xth 0.2.6)
// Copyright (c) 2026 MEKCCK and NovemLaurant (MHGUXX-Relink save layout)
package io.github.morerokk.mhguxxrelink;

import android.content.Context;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;
import java.util.Locale;

/**
 * The save slot the cloud transaction and the Android runtime (runtime/services/fs.c) use:
 * {@code <save folder>/save_0}. The save folder is, in the runtime's order:
 * <ol>
 *   <li>{@code MHGU_SAVE_DIR} from {@code env.txt}, when non-empty (fs.c open_host_fs overrides
 *       g_save_dir with it; runtime/settings_panel.cpp open_cloud prefers it too);</li>
 *   <li>{@code [Android] SaveFolder} from {@code mhguxx-relink.ini}, when non-empty (runtime/ui.c);</li>
 *   <li>{@code <files folder>/save} (runtime/main.c).</li>
 * </ol>
 * A relative path is relative to the files folder (the runtime's working directory).
 *
 * <p>XTH's SaveLayout also handled its {@code Saves/} layout and the migration from
 * {@code MHGUXX-Relink/save/save_0}; MHGUXX-Relink has always used {@code save/save_0}, so no migration
 * is needed here.</p>
 */
final class CloudLayout {
    private CloudLayout() {}

    /** The files folder ({@code FilesFolder.get(c)}), or null. */
    static File home(Context c) {
        return FilesFolder.get(c);
    }

    /** The folder holding system and system_backup, or null when the files folder is unavailable. */
    static File slot(Context c) {
        File home = home(c);
        return home == null ? null : slot(home);
    }

    /** The slot for a files folder; see the class comment. */
    static File slot(File home) {
        String root = envSaveDir(home);
        if (root == null || root.isEmpty()) root = iniValue(home, "SaveFolder");
        if (root == null || root.isEmpty()) root = "save";
        File dir = new File(root);
        if (!dir.isAbsolute()) dir = new File(home, root);
        return new File(dir, "save_0");
    }

    /**
     * {@code MHGU_SAVE_DIR} from {@code env.txt}, read as runtime/platform/android.c
     * android_load_env reads the file: one NAME=value per line, '#' comments, last value wins.
     */
    private static String envSaveDir(File home) {
        String found = null;
        try (BufferedReader r = new BufferedReader(new FileReader(new File(home, "env.txt")))) {
            for (String line; (line = r.readLine()) != null; ) {
                if (line.isEmpty() || line.charAt(0) == '#') continue;
                int eq = line.indexOf('=');
                if (eq <= 0 || !line.substring(0, eq).equals("MHGU_SAVE_DIR")) continue;
                found = line.substring(eq + 1);
            }
        } catch (IOException e) {
            // (no env.txt)
        }
        return found;
    }

    /**
     * A value from {@code mhguxx-relink.ini}, read as runtime/config.c config_load reads it: lines
     * trimmed, empty lines and lines starting with ';', '#' or '[' skipped, comments after ';' or '#'
     * cut, names and values trimmed, keys global, the last occurrence wins. Null when absent.
     */
    static String iniValue(File home, String key) {
        String found = null;
        boolean actions = false;  // ([Actions*] sections belong to runtime/actions.c; config_load skips them)
        try (BufferedReader r = new BufferedReader(new FileReader(new File(home, "mhguxx-relink.ini")))) {
            for (String raw; (raw = r.readLine()) != null; ) {
                String line = raw.trim();
                if (line.startsWith("[")) {
                    actions = line.length() > 8 && line.regionMatches(true, 1, "Actions", 0, 7)
                            && (line.charAt(8) == ']' || line.charAt(8) == '.');
                    continue;
                }
                if (actions || line.isEmpty() || line.charAt(0) == ';' || line.charAt(0) == '#') continue;
                int eq = line.indexOf('=');
                if (eq < 0 || !line.substring(0, eq).trim().equalsIgnoreCase(key)) continue;
                String value = line.substring(eq + 1).trim();
                int cut = value.length();
                int semi = value.indexOf(';'), hash = value.indexOf('#');
                if (semi >= 0) cut = Math.min(cut, semi);
                if (hash >= 0) cut = Math.min(cut, hash);
                found = value.substring(0, cut).trim();
            }
        } catch (IOException e) {
            // (no settings yet)
        }
        return found;
    }

    /**
     * The menu language stored by the runtime: 0 English, 1 Spanish, 2 Simplified Chinese,
     * 3 Korean. Falls back to the device language, then English.
     */
    static int language(File home) {
        String value = home == null ? null : iniValue(home, "Language");
        if (value != null) {
            String v = value.replaceAll("[\\s_-]", "").toLowerCase(Locale.ROOT);
            if ("english".equals(v) || "en".equals(v)) return 0;
            if ("spanish".equals(v) || "es".equals(v)) return 1;
            if ("simplifiedchinese".equals(v) || "chinese".equals(v) || "中文".equals(v)
                    || "zhcn".equals(v) || "zhhans".equals(v) || "zh".equals(v)) return 2;
            if ("korean".equals(v) || "ko".equals(v) || "한국어".equals(v)) return 3;
        }
        String system = Locale.getDefault().getLanguage();
        if ("es".equals(system)) return 1;
        if ("zh".equals(system)) return 2;
        if ("ko".equals(system)) return 3;
        return 0;
    }
}
