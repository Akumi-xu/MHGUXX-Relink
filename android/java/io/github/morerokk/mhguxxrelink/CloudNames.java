// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 MEKCCK and NovemLaurant
package io.github.morerokk.mhguxxrelink;

import java.util.Locale;

/**
 * Cloud-save file names shared by the UI and the auto-upload prompt.
 *
 * <p>Every MHGUXX-Relink platform uploads as {@code Relink_<folder>_<epoch-ms>.zip} so a cloud folder does not
 * expose which device made a save. The readers never filter by prefix: XTH's {@code OHOS_*},
 * {@code Android_*} and {@code PC_*} archives and older unprefixed {@code *.zip} files stay listed,
 * downloadable and restorable.</p>
 */
final class CloudNames {
    static final String PREFIX = "Relink";
    static final String UPLOAD_PREFIX = PREFIX + "_";

    private CloudNames() {}

    /** The cloud file name for a save uploaded now: {@code Relink_MHGU_<epoch-ms>.zip} or MHXX. */
    static String upload(String folder) {
        return UPLOAD_PREFIX + folder + "_" + System.currentTimeMillis() + ".zip";
    }

    /** Whether a local/cloud file name is a snapshot archive (any name ending in .zip, with or without prefix). */
    static boolean isArchive(String name) {
        return name != null && name.toLowerCase(Locale.ROOT).endsWith(".zip");
    }
}
