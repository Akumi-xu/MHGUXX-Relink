// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 MEKCCK and NovemLaurant
package io.github.morerokk.mhguxxrelink;

import java.util.regex.Pattern;

/**
 * The upload-name contract shared by every cloud version: our own files use the {@code Relink_} prefix, while the
 * cloud readers list every {@code .zip} (XTH's {@code OHOS_}/{@code Android_}/{@code PC_} names and unprefixed
 * legacy names included).
 */
public final class CloudNamingTest {
    private static void check(boolean ok, String what) {
        if (!ok) throw new AssertionError(what);
    }

    public static void main(String[] args) {
        Pattern mhgu = Pattern.compile("Relink_MHGU_\\d+\\.zip");
        Pattern mhxx = Pattern.compile("Relink_MHXX_\\d+\\.zip");
        String mhguName = CloudNames.upload("MHGU");
        String mhxxName = CloudNames.upload("MHXX");
        check(mhgu.matcher(mhguName).matches(), "MHGU upload name: " + mhguName);
        check(mhxx.matcher(mhxxName).matches(), "MHXX upload name: " + mhxxName);
        check(mhguName.startsWith("Relink_") && !mhguName.startsWith("Android_") && !mhguName.startsWith("OHOS_")
              && !mhguName.startsWith("PC_") && !mhguName.startsWith("MHGU_"), "unified prefix: " + mhguName);
        check(CloudNames.PREFIX.equals("Relink"), "prefix constant");

        // Every archive name in a shared cloud folder is listed: Relink, XTH's platform prefixes, old MHGU_ names,
        // and no prefix at all; non-zips are ignored.
        for (String name : new String[] {
                "Relink_MHGU_1730000000000.zip", "Relink_MHXX_1730000000000.zip",
                "OHOS_MHGU_1730000000000.zip", "Android_MHGU_1730000000000.zip", "PC_MHGU_20261129_120000.zip",
                "MHGU_1730000000000.zip", "save.zip", "system.ZIP"}) {
            check(CloudNames.isArchive(name), "archive accepted: " + name);
        }
        for (String name : new String[] {"readme.txt", "foo.zip.tmp", "system", "", null}) {
            check(!CloudNames.isArchive(name), "non-archive rejected: " + name);
        }
        System.out.println("PASS: cloud naming (Relink_ upload prefix; XTH prefixes and unprefixed .zip archives accepted)");
    }
}
