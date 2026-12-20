// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 MEKCCK and MHRelink (Android first-run / import UI localization)
//
// Chinese text for the Android first-run and import dialogs. Before the game's settings are loaded the app's language
// is the system's; later it is the language stored in the settings (CloudLayout.language). Only Chinese is translated
// here; every other language falls back to the original English (the system file picker follows the system language).
package io.github.morerokk.mhguxxrelink;

import android.content.Context;

import java.io.File;
import java.util.HashMap;
import java.util.Locale;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

final class UiText {
    private UiText() {}

    private static final Map<String, String> EXACT = new HashMap<>();

    private static void e(String en, String zh) { EXACT.put(en, zh); }

    static {
        // ---- buttons, titles and progress lines
        e("Import game files", "导入游戏文件");
        e("Import save", "导入存档");
        e("Export save", "导出存档");
        e("Save folder", "存档文件夹");
        e("Game files folder", "游戏文件文件夹");
        e("Files folder", "文件文件夹");
        e("Import mod", "导入模组");
        e("Import failed", "导入失败");
        e("Vulkan driver", "Vulkan 驱动");
        e("All files access", "所有文件访问权限");
        e("Choose", "选择");
        e("Cancel", "取消");
        e("Copy", "复制");
        e("Stop", "停止");
        e("OK", "确定");
        e("Continue", "继续");
        e("Replace", "替换");
        e("Keep what's there", "保留现有文件");
        e("Import anyway", "仍然导入");
        e("Fix and import", "修复并导入");
        e("Import as is", "按原样导入");
        e("Quit", "退出");
        e("Use where they are", "直接使用该处");
        e("Import game files", "导入游戏文件");
        e("Use the app's folder", "使用应用文件夹");
        e("Choose it again", "重新选择");
        e("The app's own folder", "使用应用文件夹");
        e("Choose a folder", "选择文件夹");
        e("Forget it", "忽略它");
        e("System driver (default)", "系统驱动（默认）");
        e("Import driver (.zip)...", "导入驱动（.zip）…");
        e("Starting...", "正在准备…");
        e("Stopping...", "正在停止…");
        e("Finishing...", "正在收尾…");
        e("Removing the old game files...", "正在移除旧的游戏文件…");
        e("Looking at the mod...", "正在检查模组…");
        e("Looking at the app's files...", "正在检查应用文件…");
        e("Unpacking the driver...", "正在解压驱动…");

        // ---- first-start prompts (runtime/platform/android.c)
        e("Where should the app keep its files (settings, save, mods)? Its own folder is in Android/data, which file managers usually can't open. In a folder you choose you can back them up and add mods. Reinstalled? Choose the same folder again.",
          "要把应用的文件（设置、存档、模组）放在哪里？应用自己的文件夹位于 Android/data，文件管理器通常打不开它。选择一个自己的文件夹后，你可以备份这些文件并添加模组。如果是重新安装，请选择之前的同一个文件夹。");
        e("The app keeps its files (settings, save, mods) in Android/data, which file managers usually can't open. Copy them to a folder you choose, where you can back them up and add mods?",
          "应用目前把文件（设置、存档、模组）放在 Android/data，文件管理器通常打不开它。要把它们复制到你选择的文件夹吗？这样你可以备份并添加模组。");
        e("You can change this later in the settings' Android tab.", "之后可以在设置菜单的「Android」标签页里更改。");
        e("Choose it again, or use the app's own folder for now (the files in the chosen folder then aren't used).",
          "请重新选择该文件夹，或暂时使用应用自己的文件夹（那样所选文件夹里的文件不会被使用）。");
        e("Forget it and use the app's own folder from now on? Nothing is copied or deleted. The app then closes.",
          "忽略该文件夹并改用应用自己的文件夹吗？不会复制或删除任何内容，随后应用会关闭。");
        e("The app couldn't note the new files folder in its own folder: it keeps using the one it had.",
          "应用无法在自己的文件夹里记录新的文件文件夹，因此会继续使用原来的位置。");
        e("The mod is in the mods folder. Close the app and open it again to load it (turn it on in the Mods tab if it isn't).",
          "模组已在 mods 文件夹里。请关闭并重新打开应用来加载它（如果没有启用，请在「模组」标签页里打开）。");
        e("The driver is set. The app restarts now to use it.", "驱动已设置，应用现在会重启以使用它。");
        e("The game files are in.", "游戏文件已导入完成。");
        e("The save is exported.", "存档已导出。");
        e("The save is in.", "存档已导入。");
        e("The save is in.", "存档已导入。");
        e("Unpacking the driver...", "正在解压驱动…");
        e("The driver is in and set. The app closes: start it again to use it.", "驱动已导入并设置好。应用即将关闭：请重新启动以使用它。");
        e("This device's GPU driver does not support Vulkan 1.1, which the game needs. A system or GPU driver update may help.",
          "此设备的 GPU 驱动不支持游戏所需的 Vulkan 1.1。更新系统或 GPU 驱动可能会解决该问题。");
        e("The game stopped because of an error. The details are in log.txt, next to mhguxx-relink.",
          "游戏因错误而停止。详细信息在 mhguxx-relink 旁边的 log.txt 中。");
        e("Pick the folder with exefs and romfs in it. The app can copy them (13 GB free needed, 26 GB while copying) or use them where they are, such as on an SD card or USB drive.",
          "请选择包含 exefs 和 romfs 的文件夹。应用可以把它们复制进来（需要约 13 GB 可用空间，复制过程中约 26 GB），也可以直接就地使用（例如放在 SD 卡或 U 盘上）。");
        e("The app closes when the import is done: start it again to play.", "导入完成后应用会关闭：请重新启动应用开始游戏。");

        // ---- ImportActivity: the folder / file picker prompts
        e("Pick the folder that holds your dump's exefs and romfs folders (for example in Download). They are copied into the app, replacing the game files it has. This takes a few minutes.",
          "请选择包含你导出的 exefs 和 romfs 文件夹的目录（例如 Download 里）。应用会把它们复制进来，并替换现有的游戏文件。这需要几分钟。");
        e("Pick your save's system file, and its system_backup file if you have one (the files you'd use on PC, or from a Switch save manager). Your current save is kept in a save_0.before-import folder.",
          "请选择存档的 system 文件（如果有 system_backup 也一起选中）。当前存档会先备份到 save_0.before-import 文件夹。");
        e("Pick the folder to copy your save's system and system_backup files into (for example in Download). Files of those names that are already there are replaced.",
          "请选择导出存档的文件夹（例如 Download 里）。system 和 system_backup 会被复制进去，同名文件会被替换。");
        e("Pick a mod's .zip file (for example in Download). The app checks it has the layout the game loads mods from, offers to fix it if it doesn't, and puts it in the mods folder. Restart the app afterwards to load it.",
          "请选择模组的 .zip 文件（例如 Download 里）。应用会检查它的目录结构，不符合时会询问是否修复，然后放进 mods 文件夹。导入后请重启应用来加载。");
        e("Pick a mod's folder (for example in Download). The app checks it has the layout the game loads mods from, offers to fix it if it doesn't, and copies it into the mods folder. Restart the app afterwards to load it.",
          "请选择模组文件夹（例如 Download 里）。应用会检查它的目录结构，不符合时会询问是否修复，然后复制到 mods 文件夹。导入后请重启应用来加载。");
        e("Pick the folder that holds your dump's exefs and romfs folders, for example on a USB drive or SD card. Nothing is copied: the game reads them there, so the drive has to stay connected while you play. The app reads the folder itself, so Android asks you to allow \"All files access\" for it.",
          "请选择包含游戏 exefs 和 romfs 的文件夹，例如 U 盘或 SD 卡里的目录。不会复制文件：游戏会直接读取该处，因此游玩时存储设备必须保持连接。应用需要直接读取该文件夹，所以 Android 会要求授予「所有文件访问权限」。");
        e("Pick the folder the save is kept in from now on: the one that holds (or will hold) save_0, as the PC version's save folder does. Made so syncing software can keep the save the same on your devices: point it at the same folder on each. The app reads and writes it itself, so Android asks you to allow \"All files access\" for it. Your current save is not moved: use Export save first if you want it there.",
          "请选择今后保存存档的文件夹：即存放（或将要存放）save_0 的目录，和 PC 版的存档文件夹一样。这样同步软件就能让多台设备上的存档保持一致。应用需要自己读写该文件夹，所以 Android 会要求授予「所有文件访问权限」。当前存档不会被自动移过去，如需迁移请先使用「导出存档」。");
        e("To read the game files in that folder itself, the app needs \"All files access\". The next screen is Android's own: turn it on for MHGUXX-Relink, then go back.",
          "要直接读取该文件夹里的游戏文件，应用需要「所有文件访问权限」。接下来是 Android 系统设置页面：请为 MHGUXX-Relink 打开该权限，然后返回。");
        e("To keep its files in that folder, the app needs \"All files access\". The next screen is Android's own: turn it on for MHGUXX-Relink, then go back.",
          "要把文件保存在该文件夹，应用需要「所有文件访问权限」。接下来是 Android 系统设置页面：请为 MHGUXX-Relink 打开该权限，然后返回。");
        e("To read and write the save in that folder itself, the app needs \"All files access\". The next screen is Android's own: turn it on for MHGUXX-Relink, then go back.",
          "要直接读写该文件夹里的存档，应用需要「所有文件访问权限」。接下来是 Android 系统设置页面：请为 MHGUXX-Relink 打开该权限，然后返回。");
        e("Without \"All files access\" the app can't use that folder, so nothing was changed.",
          "没有「所有文件访问权限」，应用无法使用该文件夹，因此没有做任何更改。");

        // ---- errors / validation
        e("This needs Android 11 or newer.", "需要 Android 11 或更高版本。");
        e("That folder has no exefs and romfs folders in it. Pick the folder that holds both.",
          "该文件夹里没有 exefs 和 romfs 文件夹。请选择同时包含两者的文件夹。");
        e("The exefs folder has no main file in it: it isn't a complete dump.",
          "exefs 文件夹里没有 main 文件，这不是完整的游戏 dump。");
        e("Can't write to that folder: pick another one.", "无法写入该文件夹，请选择其他文件夹。");
        e("That is the folder the app's files are in already.", "应用的文件已经在这个文件夹里了。");
        e("That folder is inside the one the app's files are in now: pick another one.",
          "该文件夹位于应用当前文件文件夹的内部，请选择其他文件夹。");
        e("Android doesn't let apps use other apps' Android/data folders: pick another folder.",
          "Android 不允许应用使用其他应用的 Android/data 文件夹，请选择其他文件夹。");
        e("The developer option \"Don't keep activities\" is on, which closes the app while the file picker is open. Turn it off in Android's settings (Developer options), then try again.",
          "系统开发者选项里的「不保留活动」已开启，它会在文件选择器打开时关闭应用。请在 Android 设置（开发者选项）中关闭它，然后重试。");
        e("The app couldn't note the new files folder in its own folder: it keeps using the one it had.",
          "应用无法在自己的文件夹里记录新的文件文件夹，因此会继续使用原来的位置。");
    }

    /** Whether the Android UI should speak Chinese: the menu language, else the system language. */
    static boolean chinese(Context c) {
        try {
            File home = FilesFolder.get(c);
            return CloudLayout.language(home) == 2;
        } catch (Throwable e) {
            try {
                String l = Locale.getDefault().getLanguage();
                return l != null && l.startsWith("zh");
            } catch (Throwable e2) {
                return false;
            }
        }
    }

    static String t(Context c, CharSequence s) {
        return translate(chinese(c), s == null ? "" : s.toString());
    }

    private static boolean hasCjk(String s) {
        for (int i = 0; i < s.length(); i++) {
            char c = s.charAt(i);
            if (c >= '\u4e00' && c <= '\u9fff') return true;
        }
        return false;
    }

    private static final String CLOSES_NOW = " The app closes now: start it again to play.";

    /** Translate an English UI string to Chinese; already-Chinese and unknown strings come back unchanged. */
    static String translate(boolean zh, String s) {
        if (!zh || s == null || s.isEmpty() || hasCjk(s)) return s;
        String whole = whole(s);
        if (whole != null) return whole;
        if (s.endsWith(CLOSES_NOW))
            return translate(true, s.substring(0, s.length() - CLOSES_NOW.length())) + "应用即将关闭：请重新启动应用开始游戏。";
        if (s.contains("\n\n")) {
            String[] ps = s.split("\n\n", -1);
            StringBuilder out = new StringBuilder(s.length());
            for (int i = 0; i < ps.length; i++) {
                if (i > 0) out.append("\n\n");
                out.append(para(ps[i]));
            }
            return out.toString();
        }
        return para(s);
    }

    private static final Pattern P_COPY_FAILED = Pattern.compile("The copy failed: (.*)", Pattern.DOTALL);
    private static final Pattern P_LOOKED_OWN = Pattern.compile("Looked in (.*), the app's own folder \\(uninstalling the app empties it\\)\\.", Pattern.DOTALL);
    private static final Pattern P_LOOKED_IN = Pattern.compile("Looked in (.*)\\. If that's a drive, is it connected\\?", Pattern.DOTALL);
    private static final Pattern P_CHOSEN_BAD = Pattern.compile("Can't use the app's files folder, (.*) \\((.*)\\)\\. Is \"All files access\" off, or was the folder moved or its SD card or drive removed\\?", Pattern.DOTALL);
    private static final Pattern P_NOT_FOUND = Pattern.compile("The game files were not found\\. Put your own dump's exefs and romfs folders in (.*) \\((.*), (.*)\\)\\.", Pattern.DOTALL);
    private static final Pattern P_BAD_VERSION = Pattern.compile("The game files in (.*) are not version 1\\.4\\.0 of Monster Hunter Generations Ultimate \\(exefs/main, build id FB08F1D20FD1204F\\)\\. Dump the game with its 1\\.4\\.0 update applied \\(exefs from the update, romfs merged\\)\\.", Pattern.DOTALL);
    private static final Pattern P_BAD_CAPS = Pattern.compile("The game files in (.*) have names with the wrong capital letters, so the game can't find them: for example (.*), which should be nativeNX(.)system\\3app_shader\\3AppShaderPackage\\.mfx\\. Extract the romfs again with a tool that keeps the names as they are, and replace (.*) with it\\.", Pattern.DOTALL);
    private static final Pattern P_INCOMPLETE = Pattern.compile("The game files in (.*) are incomplete: (\\d+) files, where Monster Hunter Generations Ultimate 1\\.4\\.0 has 35531(.*)\\. Extract the romfs again with the 1\\.4\\.0 update applied \\(the base game's files with the update's merged over them\\) and replace .* with it\\.", Pattern.DOTALL);
    private static final Pattern P_OLDER = Pattern.compile("(\\d+) files in (.*?) are older than the ones being copied \\(if the save is one of them, the progress there is older\\):([\\s\\S]*?)\\n\\nReplace them with the newer ones\\? The replaced files are kept beside them as \\.bak\\. Or keep what is there and copy only what is missing\\.", Pattern.DOTALL);
    private static final Pattern P_CANT_USE = Pattern.compile("That folder can't be used \\((.*)\\): pick one in the device's storage, on an SD card or on a USB drive\\.", Pattern.DOTALL);
    private static final Pattern P_CANT_REMEMBER = Pattern.compile("The app can't remember that folder \\((.*)\\): pick one with a shorter name, without ; or #\\.", Pattern.DOTALL);
    private static final Pattern P_CANT_REMEMBER2 = Pattern.compile("The app can't remember that folder \\((.*)\\): pick one with a shorter name\\.", Pattern.DOTALL);
    private static final Pattern P_CANT_WRITE = Pattern.compile("The app can't write to (.*)\\.", Pattern.DOTALL);
    private static final Pattern P_WILL_USE = Pattern.compile("The game files in (.*) will be used\\.( Press Save in the menu, then restart the app\\.)?", Pattern.DOTALL);
    private static final Pattern P_SAVE_KEPT = Pattern.compile("The save will be kept in (.*)\\. Press Save in the menu, then restart the app to use it\\.", Pattern.DOTALL);
    private static final Pattern P_NO_PICKER = Pattern.compile("This device has no file picker \\((.*)\\)\\.", Pattern.DOTALL);
    private static final Pattern P_CANT_SETTINGS = Pattern.compile("Can't open Android's settings \\((.*)\\)\\.", Pattern.DOTALL);
    private static final Pattern P_WITHOUT_ACCESS = Pattern.compile("Without \"All files access\" the app can't use that folder, so (the save stays where it was\\.|nothing was changed\\.)", Pattern.DOTALL);
    private static final Pattern P_COPY_FAIL_FILES = Pattern.compile("The copy failed \\((.*)\\)\\. The app keeps its files where they are\\. What was copied is left in (.*?)(, and the (\\d+) files it replaced there are kept beside them as \\.bak\\.|\\.)", Pattern.DOTALL);
    private static final Pattern P_LOOK_FILES = Pattern.compile("Looking at the files: (\\d+) so far\\.\\.\\.", Pattern.DOTALL);
    private static final Pattern P_COPYING = Pattern.compile("Copying: (.*?) of (.*?) \\((\\d+) of (\\d+) files\\)", Pattern.DOTALL);
    private static final Pattern P_NO_SPACE = Pattern.compile("Not enough free space: the game files need (.*?) and the device has (.*?)\\.", Pattern.DOTALL);
    private static final Pattern P_DAMAGED = Pattern.compile("The game's file (.*?) is damaged \\((.*?)\\), so the game can't start\\. Download the release again and unpack it over the game folder\\.", Pattern.DOTALL);
    private static final Pattern P_COPYING_APP = Pattern.compile("Copying the app's files: (\\d+)% \\((.*)\\)", Pattern.DOTALL);
    private static final Pattern P_GAME_DONE = Pattern.compile("(\\d+) files copied((?:, \\d+ older ones replaced \\(kept as \\.bak\\))?)((?:, \\d+ already there kept)?)\\. The app's files are in (.*) from now on\\.", Pattern.DOTALL);
    private static final Pattern P_GAME_OLD = Pattern.compile("The app's files from before were found in (.*?) and are used\\.", Pattern.DOTALL);

    // Messages with dynamic pieces that include blank lines / several sentences.
    private static String whole(String s) {
        Matcher m;
        if ((m = P_FILES_FOLDER.matcher(s)).matches())
            return "请选择存放应用文件的文件夹：设置（" + m.group(1) + "）、存档、模组、金手指、截图和 log.txt 都会放在这里，方便你用本机的文件管理器打开查看"
                 + "（应用自己的文件夹在 Android/data 里，文件管理器通常打不开）。例如可以在设备存储里新建一个 MHGUXX-Relink 文件夹；"
                 + "如果之前用过并重新安装了应用，请再次选择它。应用会把文件复制过去（覆盖已有旧文件前会询问），之后都使用该文件夹"
                 + (m.group(2).contains("then closes") ? "，随后应用会关闭：请重新启动应用开始游戏。" : "。")
                 + "游戏文件不会被复制：它们仍从原位置读取。应用需要自己读写该文件夹，因此 Android 会要求授予「所有文件访问权限」。";
        if ((m = P_FILES_DONE.matcher(s)).matches()) {
            StringBuilder out = new StringBuilder();
            if (m.group(1) != null) out.append("找到了之前位于 ").append(m.group(1)).append(" 的应用文件，将继续使用。");
            out.append(m.group(2)).append(" 个文件已复制");
            Matcher q;
            if (m.group(3) != null && (q = Pattern.compile(", (\\d+) older ones replaced.*").matcher(m.group(3))).matches())
                out.append("，替换了 ").append(q.group(1)).append(" 个较旧文件（保留为 .bak）");
            if (m.group(4) != null && (q = Pattern.compile(", (\\d+) already there kept").matcher(m.group(4))).matches())
                out.append("，保留了 ").append(q.group(1)).append(" 个已有文件");
            out.append("。应用的文件今后位于 ").append(m.group(5)).append("。");
            return out.toString();
        }
        if ((m = P_FILES_BACK.matcher(s)).matches())
            return "应用的文件将回到它自己的文件夹（Android/data）：" + m.group(1) + " 里的设置、存档、模组、金手指和截图会被复制过去"
                 + "（覆盖已有旧文件前会询问），随后应用会关闭：请重新启动应用开始游戏。原文件夹 " + m.group(1) + " 里的文件保持不变。";
        if ((m = P_OLDER.matcher(s)).matches())
            return m.group(2) + " 里有 " + m.group(1) + " 个文件比正在复制的文件更旧（如果其中有存档，说明那边的进度更旧）：" + m.group(3)
                 + "\n\n要用较新的文件替换它们吗？被替换的文件会留在旁边作为 .bak。也可以保留现有文件，只复制缺少的部分。";
        if ((m = P_COPY_FAIL_FILES.matcher(s)).matches()) {
            String tail = m.group(3) != null && m.group(3).startsWith(", and")
                ? "，被替换的 " + m.group(4) + " 个文件保留在旁边作为 .bak。" : "。";
            return "复制失败（" + m.group(1) + "）。应用会继续使用原来的文件位置。已复制的文件留在 " + m.group(2) + tail;
        }
        return null;
    }

    private static final Pattern P_FILES_FOLDER = Pattern.compile("Pick a folder for the app's files: the settings \\((.*)\\), the save, mods, cheats, screenshots and log\\.txt, so you can open them with the file managers on this device \\(the app's own folder, in Android/data, can't be opened by them\\)\\. For example a new .*? folder in the device's storage; if you used one before \\(and reinstalled the app\\), pick it again\\. The app copies its files there \\(it asks before replacing older files already there\\) and uses that folder from now on(\\.|, then closes: start it again to play\\.) The game files are not copied: they are used where they are\\. The app reads and writes the folder itself, so Android asks you to allow \"All files access\" for it\\.", Pattern.DOTALL);
    private static final Pattern P_FILES_BACK = Pattern.compile("The app's files go back into its own folder \\(in Android/data\\): the settings, the save, mods, cheats and screenshots in (.*?) are copied there \\(it asks before replacing older files already there\\), and the app closes: start it again to play\\. The files in .*? are left where they are\\.", Pattern.DOTALL);
    private static final Pattern P_FILES_DONE = Pattern.compile("(?:The app's files from before were found in (.*?) and are used\\. )?(\\d+) files copied((?:, \\d+ older ones replaced \\(kept as \\.bak\\))?)((?:, \\d+ already there kept)?)\\. The app's files are in (.*?) from now on\\.", Pattern.DOTALL);

    private static String path(String p) {
        return p == null ? "" : p.replace(" on this device", "");
    }

    private static String para(String s) {
        String x = EXACT.get(s);
        if (x != null) return x;
        Matcher m;
        if ((m = P_LOOKED_OWN.matcher(s)).matches())
            return "已在 " + m.group(1) + "（应用自己的文件夹；卸载应用会清空它）中查找。";
        if ((m = P_LOOKED_IN.matcher(s)).matches())
            return "已在 " + m.group(1) + " 中查找。如果那是存储设备，请确认它仍然连接着。";
        if ((m = P_CHOSEN_BAD.matcher(s)).matches())
            return "无法使用应用的文件文件夹 " + m.group(1) + "（" + m.group(2) + "）。是「所有文件访问权限」关着，还是文件夹/SD 卡/U 盘被移动或移除了？";
        if ((m = P_NOT_FOUND.matcher(s)).matches())
            return "未找到游戏文件。请把你自己的游戏 dump 的 exefs 和 romfs 文件夹放到本机的 " + path(m.group(1)) + "（即 " + m.group(2) + " 和 " + m.group(3) + "）。";
        if ((m = P_BAD_VERSION.matcher(s)).matches())
            return "本机的 " + path(m.group(1)) + " 中的游戏文件不是《Monster Hunter Generations Ultimate》1.4.0 版（exefs/main，build id FB08F1D20FD1204F）。请使用已安装 1.4.0 更新的游戏 dump（exefs 来自更新，romfs 已合并）。";
        if ((m = P_BAD_CAPS.matcher(s)).matches())
            return "本机的 " + path(m.group(1)) + " 中的游戏文件大小写不正确，游戏找不到它们：例如 " + m.group(2) + " 应为 nativeNX" + m.group(3) + "system" + m.group(3) + "app_shader" + m.group(3) + "AppShaderPackage.mfx。请用保留原大小写的工具重新解压 romfs，并用它替换 " + m.group(4) + "。";
        if ((m = P_INCOMPLETE.matcher(s)).matches())
            return "本机的 " + path(m.group(1)) + " 中的游戏文件不完整：只有 " + m.group(2) + " 个文件，而《Monster Hunter Generations Ultimate》1.4.0 有 35531 个"
                 + (m.group(3) != null && m.group(3).contains("missing") ? "，并且缺少 nativeNX\\system\\app_shader\\AppShaderPackage.mfx" : "")
                 + "。请用已合并 1.4.0 更新的 romfs 重新解压，并用它替换 data/romfs。";
        if ((m = P_CANT_USE.matcher(s)).matches())
            return "无法使用该文件夹（" + m.group(1) + "）：请选择设备存储、SD 卡或 U 盘里的文件夹。";
        if ((m = P_CANT_REMEMBER.matcher(s)).matches())
            return "应用无法记住该文件夹（" + m.group(1) + "）：请换一个更短的路径，且不要包含 ; 或 #。";
        if ((m = P_CANT_REMEMBER2.matcher(s)).matches())
            return "应用无法记住该文件夹（" + m.group(1) + "）：请换一个更短的路径。";
        if ((m = P_CANT_WRITE.matcher(s)).matches())
            return "应用无法写入 " + m.group(1) + "。";
        if ((m = P_WILL_USE.matcher(s)).matches())
            return "将直接使用 " + m.group(1) + " 里的游戏文件。" + (m.group(2) != null ? "请在菜单中保存后重启应用。" : "");
        if ((m = P_SAVE_KEPT.matcher(s)).matches())
            return "存档将保存在 " + m.group(1) + "。请在菜单中保存，然后重启应用以使用该位置。";
        if ((m = P_NO_PICKER.matcher(s)).matches())
            return "此设备没有文件选择器（" + m.group(1) + "）。";
        if ((m = P_CANT_SETTINGS.matcher(s)).matches())
            return "无法打开 Android 设置（" + m.group(1) + "）。";
        if ((m = P_WITHOUT_ACCESS.matcher(s)).matches())
            return "没有「所有文件访问权限」，应用无法使用该文件夹，因此" + ("the save stays where it was.".equals(m.group(1)) ? "存档仍留在原处。" : "没有做任何更改。");
        if ((m = P_COPY_FAILED.matcher(s)).matches())
            return "复制失败：" + m.group(1);
        if ((m = P_LOOK_FILES.matcher(s)).matches())
            return "正在检查文件：已发现 " + m.group(1) + " 个…";
        if ((m = P_COPYING.matcher(s)).matches())
            return "正在复制：" + m.group(1) + " / " + m.group(2) + "（" + m.group(3) + " / " + m.group(4) + " 个文件）";
        if ((m = P_NO_SPACE.matcher(s)).matches())
            return "可用空间不足：游戏文件需要 " + m.group(1) + "，而设备只剩 " + m.group(2) + "。";
        if ((m = P_DAMAGED.matcher(s)).matches())
            return "游戏文件 " + m.group(1) + " 已损坏（" + m.group(2) + "），游戏无法启动。请重新下载发行包并解压覆盖游戏文件夹。";
        if ((m = P_COPYING_APP.matcher(s)).matches())
            return "正在复制应用文件：" + m.group(1) + "%（" + m.group(2) + "）";
        if ((m = P_GAME_DONE.matcher(s)).matches())
            return m.group(1) + " 个文件已复制" + m.group(2) + m.group(3) + "。应用的文件今后位于 " + m.group(4) + "。";
        if ((m = P_GAME_OLD.matcher(s)).matches())
            return "找到了之前位于 " + m.group(1) + " 的应用文件，将继续使用这些文件。";
        return s;
    }
}
