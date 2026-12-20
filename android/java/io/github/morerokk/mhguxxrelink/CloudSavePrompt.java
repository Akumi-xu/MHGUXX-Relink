// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (cloud save improvements and auto cloud save; adapted from MHGU-Xth 0.2.6)
// Copyright (c) 2026 MEKCCK and NovemLaurant (MHGUXX-Relink language selection and Korean text)
package io.github.morerokk.mhguxxrelink;

import android.app.AlertDialog;
import android.os.Handler;
import android.os.Looper;
import android.widget.Toast;

import java.io.File;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

import io.github.mhsave.WebDavClient;

/**
 * The automatic cloud save prompt: driven by the native save-completion event
 * (runtime/services/fs.c -> MHGUActivity.onGameSaveCompleted), so there is no timer or file watcher
 * while the game is idle.
 *
 * <p>It only ever uploads the immutable snapshot the native side takes after the game finished
 * committing {@code system} and {@code system_backup}; the local save is never modified here. A
 * worker thread is created only after the player chooses Yes, and credentials are never logged.</p>
 */
final class CloudSavePrompt {
    private static final int EN = 0, ES = 1, ZH = 2, KO = 3;

    private final MHGUActivity activity;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private boolean resumed, closed, pending, uploading;
    private AlertDialog dialog;

    CloudSavePrompt(MHGUActivity activity) { this.activity = activity; }

    private String t(String en, String es, String zh, String ko) {
        switch (language()) {
            case ES: return es;
            case ZH: return zh;
            case KO: return ko;
            default: return en;
        }
    }

    // The app's menu language, as the runtime stores it in mhguxx-relink.ini ([Application] Language).
    private int language() {
        try {
            File home = FilesFolder.get(activity);
            return CloudLayout.language(home);
        } catch (RuntimeException e) {
            return EN;
        }
    }

    /** Called from MHGUActivity.onGameSaveCompleted (on the UI thread) after a completed save. */
    void saved() {
        if (closed || CloudAccount.authenticated(activity) == null) return;
        pending = true;
        show();
    }

    void resume() { resumed = true; show(); }
    void pause() { resumed = false; }
    void close() {
        closed = true;
        ui.removeCallbacksAndMessages(null);
        if (dialog != null) dialog.dismiss();
    }

    private void show() {
        if (closed || !resumed || !pending || uploading || dialog != null
                || activity.isFinishing() || activity.isDestroyed()) return;
        if (CloudAccount.authenticated(activity) == null) { pending = false; return; }
        dialog = new AlertDialog.Builder(activity)
                .setTitle(t("Cloud save", "Guardado en la nube", "云存档", "클라우드 저장"))
                .setMessage(t("Game saved. Upload a cloud copy?",
                        "Partida guardada. ¿Subir una copia a la nube?",
                        "游戏保存完成，是否保存一份云存档？",
                        "게임이 저장되었습니다. 클라우드 사본을 저장할까요?"))
                .setPositiveButton(t("Yes", "Sí", "是", "예"), (d, which) -> {
                    pending = false;
                    upload();
                })
                .setNegativeButton(t("No", "No", "否", "아니요"), (d, which) -> pending = false)
                .setOnCancelListener(d -> pending = false)
                .create();
        dialog.setOnDismissListener(d -> { dialog = null; show(); });
        try {
            dialog.show();
        } catch (RuntimeException e) {
            // (the window went away in the meantime; keep pending, the next resume tries again)
            dialog = null;
        }
    }

    private void upload() {
        final String[] account = CloudAccount.authenticated(activity);
        if (account == null || uploading) return;
        uploading = true;
        toast(t("Uploading cloud save…", "Subiendo partida…", "正在上传云存档…", "클라우드 저장 업로드 중…"));
        // Create a worker only after an explicit Yes, and release it after this upload.
        ExecutorService worker = Executors.newSingleThreadExecutor();
        worker.execute(() -> {
            boolean success = false;
            try {
                byte[] save = null;
                // The native snapshot can refuse while a write or a commit is still finishing: retry briefly.
                for (int attempt = 0; attempt < 10 && save == null; attempt++) {
                    save = MHGUActivity.cloudSaveSnapshot();
                    if (save == null) Thread.sleep(200);
                }
                if (save == null) throw new java.io.IOException("save busy");
                CloudCore.uploadSnapshot(save, new WebDavClient(account[0], account[1]));
                success = true;
            } catch (Exception | LinkageError error) {
                // Do not log server responses or credentials. The local save is unchanged.
            } finally {
                final boolean uploaded = success;
                ui.post(() -> {
                    uploading = false;
                    if (closed) return;
                    toast(uploaded
                            ? t("Cloud save uploaded.", "Partida subida.", "云存档保存成功。", "클라우드 저장을 완료했습니다.")
                            : t("Upload failed. Local save is safe; retry from Cloud saves.",
                                "Falló la subida. La partida local está guardada; reintenta desde Nube.",
                                "云存档上传失败，本地存档已保存，可到云存档页面重试。",
                                "클라우드 업로드에 실패했습니다. 로컬 저장은 안전합니다. 클라우드 저장 페이지에서 다시 시도하세요."));
                    show();
                });
                worker.shutdown();
            }
        });
    }

    private void toast(String message) { Toast.makeText(activity, message, Toast.LENGTH_LONG).show(); }
}
