// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 XTH (cloud save improvements and auto cloud save; adapted from MHGU-Xth 0.2.6)
// Copyright (c) 2026 MEKCCK and NovemLaurant (MHGUXX-Relunk legacy credentials migration)
package io.github.morerokk.mhguxxrelunk;

import android.content.Context;
import android.content.SharedPreferences;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.AtomicFile;
import android.util.Base64;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.security.KeyStore;

import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

/**
 * Synchronously persisted private credentials, never exported with game files or logs.
 *
 * <p>The authoritative store is {@code <filesDir>/cloud-account.bin}, an {@link AtomicFile}
 * (XTH's transaction). Older MHGURecomp builds kept the e-mail and the AndroidKeyStore-encrypted
 * app password in the {@code mhrelink-cloud} SharedPreferences; {@link #load(Context)} migrates
 * them once, and {@link #enableSavePrompt(Context, String, String)} keeps an encrypted mirror there
 * so a downgrade still finds the account. Nothing here is ever logged.</p>
 */
final class CloudAccount {
    private static final int MAGIC = 0x434c4431;
    private static final String LEGACY_PREFS = "mhrelink-cloud";
    private static final String LEGACY_KEY = "mhrelink.cloud.dav";
    private static final String LEGACY_USER = "user";
    private static final String LEGACY_SECRET = "secret";
    private static final String LEGACY_PASSWORD = "password";

    private CloudAccount() {}

    static SharedPreferences prefs(Context context) {
        return context.getSharedPreferences(LEGACY_PREFS, Context.MODE_PRIVATE);
    }

    private static AtomicFile file(Context context) {
        return new AtomicFile(new File(context.getFilesDir(), "cloud-account.bin"));
    }

    static synchronized String[] load(Context context) {
        AtomicFile account = file(context);
        try (DataInputStream in = new DataInputStream(account.openRead())) {
            if (in.readInt() == MAGIC) {
                String user = in.readUTF(), password = in.readUTF();
                if (!user.isEmpty() && !password.isEmpty()) return new String[] {user, password};
            }
        } catch (IOException | RuntimeException ignored) {
            // (missing or unreadable: migrate the older preferences below)
        }
        // Older MHGURecomp builds: e-mail in SharedPreferences, app password AES-GCM encrypted with the
        // AndroidKeyStore key "mhrelink.cloud.dav". (A plaintext "password" key is accepted too, in case a
        // build from before the keystore encryption left one.)
        SharedPreferences preferences = prefs(context);
        String user = preferences.getString(LEGACY_USER, "");
        String password = "";
        try {
            String secret = preferences.getString(LEGACY_SECRET, "");
            if (!secret.isEmpty()) password = decrypt(secret);
            if (password.isEmpty()) password = preferences.getString(LEGACY_PASSWORD, "");
        } catch (Exception ignored) {
            // (the keystore key is gone: the app password has to be entered again in the cloud settings)
        }
        user = user == null ? "" : user.trim();
        if (user.isEmpty() || password.isEmpty()) return null;
        enableSavePrompt(context, user, password);
        return new String[] {user, password};
    }

    /** The e-mail of an older build's saved account, or "" (so the UI can ask for the password again). */
    static String legacyUser(Context context) {
        String user = prefs(context).getString(LEGACY_USER, "");
        return user == null ? "" : user.trim();
    }

    static synchronized boolean enableSavePrompt(Context context, String user, String password) {
        user = user == null ? "" : user.trim();
        password = password == null ? "" : password;
        // Lifecycle callbacks with empty/unfinished fields must not erase a saved account.
        if (user.isEmpty() || password.isEmpty()) return false;
        AtomicFile account = file(context);
        FileOutputStream stream = null;
        try {
            stream = account.startWrite();
            DataOutputStream out = new DataOutputStream(stream);
            out.writeInt(MAGIC);
            out.writeUTF(user);
            out.writeUTF(password);
            out.flush();
            account.finishWrite(stream);
        } catch (IOException error) {
            if (stream != null) account.failWrite(stream);
            return false;
        }
        // Compatibility mirror for older MHGURecomp builds: e-mail + AndroidKeyStore-encrypted password.
        // The atomic private file remains authoritative; a mirror that cannot be made never loses the account.
        SharedPreferences.Editor editor = prefs(context).edit().putString(LEGACY_USER, user);
        try {
            editor.putString(LEGACY_SECRET, encrypt(password));
        } catch (Exception ignored) {
            editor.remove(LEGACY_SECRET);  // (no keystore: an older build would ask for the password again)
        }
        editor.commit();
        return true;
    }

    static synchronized void authenticated(Context context, String user, String password) {
        String[] saved = load(context);
        // A stale network completion must not overwrite an account changed meanwhile.
        if (saved != null && saved[0].equals(user) && saved[1].equals(password))
            enableSavePrompt(context, user, password);
    }

    static String[] authenticated(Context context) {
        // Saved credentials are sufficient; restarting never requires another login/test.
        return load(context);
    }

    // ---- AndroidKeyStore encryption (the legacy MHGURecomp mirror and its migration)

    private static String encrypt(String value) throws Exception {
        if (value.isEmpty()) return "";
        KeyStore store = KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        if (!store.containsAlias(LEGACY_KEY)) {
            KeyGenerator generator = KeyGenerator.getInstance("AES", "AndroidKeyStore");
            generator.init(new KeyGenParameterSpec.Builder(LEGACY_KEY,
                    KeyProperties.PURPOSE_ENCRYPT | KeyProperties.PURPOSE_DECRYPT)
                    .setBlockModes("GCM").setEncryptionPaddings("NoPadding").build());
            generator.generateKey();
        }
        SecretKey key = (SecretKey) store.getKey(LEGACY_KEY, null);
        if (key == null) throw new IOException("no legacy key");
        Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE, key);
        return Base64.encodeToString(cipher.getIV(), Base64.NO_WRAP) + "."
                + Base64.encodeToString(cipher.doFinal(value.getBytes(StandardCharsets.UTF_8)), Base64.NO_WRAP);
    }

    private static String decrypt(String value) throws Exception {
        if (value.isEmpty()) return "";
        KeyStore store = KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        SecretKey key = (SecretKey) store.getKey(LEGACY_KEY, null);
        if (key == null) throw new IOException("no legacy key");
        String[] parts = value.split("\\.");
        if (parts.length != 2) throw new IOException("bad legacy secret");
        Cipher cipher = Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.DECRYPT_MODE, key, new GCMParameterSpec(128, Base64.decode(parts[0], Base64.NO_WRAP)));
        return new String(cipher.doFinal(Base64.decode(parts[1], Base64.NO_WRAP)), StandardCharsets.UTF_8);
    }
}
