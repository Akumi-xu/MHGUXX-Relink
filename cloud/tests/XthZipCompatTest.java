// SPDX-License-Identifier: MulanPSL-2.0
// Copyright (c) 2026 MEKCCK and NovemLaurant
package io.github.morerokk.mhguxxrelink;

import io.github.mhsave.SaveArchive;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;
import java.util.Date;
import java.util.zip.CRC32;
import java.util.zip.Deflater;
import java.util.zip.ZipEntry;
import java.util.zip.ZipOutputStream;

/**
 * XTH cloud-save ZIP compatibility on Android: XTH's Java exporter writes a DEFLATE (method 8) `system`
 * entry with the UTF-8 flag and a data descriptor (local CRC/sizes zero), and XTH's PC exporter writes raw
 * DEFLATE (method 8) with sizes in the local header. Both are uploaded to the same cloud folder, so every
 * version's reader must accept them (the HarmonyOS parser got this fix in 4fe7d9b; Android's ZipInputStream
 * and the Windows flate2 reader already handle method 8).
 */
public final class XthZipCompatTest {
    private static final int MHGU_SIZE = 5_159_100;
    private static final int MHXX_SIZE = 4_726_152;

    private static byte[] payload(int size, int seed) {
        byte[] data = new byte[size];
        for (int i = 0; i < size; i++) data[i] = (byte) ((i * 17 + seed) & 0xff);
        // Make it compressible like a real save and different between games.
        for (int i = 0; i < 4096 && i < size; i++) data[i] = (byte) ('A' + (i + seed) % 26);
        return data;
    }

    private static void same(byte[] got, byte[] want, String what) {
        if (!Arrays.equals(got, want)) throw new AssertionError(what + ": content mismatch (got " + got.length + ")");
    }

    /** XTH's Java ZipExporter: ZipOutputStream, one root `system` entry, default DEFLATE, data descriptor. */
    private static byte[] javaZip(String name, byte[] data) throws IOException {
        CRC32 crc = new CRC32();
        crc.update(data, 0, data.length);
        ZipEntry entry = new ZipEntry(name);
        entry.setTime(1_700_000_000_000L);
        entry.setSize(data.length);
        entry.setCrc(crc.getValue());
        ByteArrayOutputStream bytes = new ByteArrayOutputStream();
        try (ZipOutputStream out = new ZipOutputStream(bytes)) {
            out.putNextEntry(entry);
            out.write(data);
            out.closeEntry();
        }
        return bytes.toByteArray();
    }

    private static byte[] rawDeflate(byte[] data) {
        Deflater deflater = new Deflater(Deflater.DEFAULT_COMPRESSION, true);
        deflater.setInput(data);
        deflater.finish();
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buf = new byte[65536];
        while (!deflater.finished()) out.write(buf, 0, deflater.deflate(buf));
        deflater.end();
        return out.toByteArray();
    }

    /** XTH's PC pack_system / generic ZIP writer: explicit local/central headers, method 0 or 8, no descriptor. */
    private static byte[] manualZip(String[] names, byte[][] data, int[] methods) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        ByteArrayOutputStream central = new ByteArrayOutputStream();
        int count = names.length;
        for (int i = 0; i < count; i++) {
            byte[] name = names[i].getBytes(StandardCharsets.UTF_8);
            byte[] plain = data[i];
            CRC32 crc32 = new CRC32();
            crc32.update(plain, 0, plain.length);
            int crc = (int) crc32.getValue();
            byte[] comp = methods[i] == 8 ? rawDeflate(plain) : plain;
            int localOffset = out.size();
            le32(out, 0x04034b50); le16(out, 20); le16(out, 0); le16(out, methods[i]);
            le16(out, 0); le16(out, 0x21); le32(out, crc); le32(out, comp.length); le32(out, plain.length);
            le16(out, name.length); le16(out, 0); out.write(name); out.write(comp);
            le32(central, 0x02014b50); le16(central, 20); le16(central, 20); le16(central, 0);
            le16(central, methods[i]); le16(central, 0); le16(central, 0x21);
            le32(central, crc); le32(central, comp.length); le32(central, plain.length);
            le16(central, name.length); le16(central, 0); le16(central, 0); le16(central, 0);
            le16(central, 0); le32(central, 0); le32(central, localOffset); central.write(name);
        }
        int centralOffset = out.size();
        byte[] c = central.toByteArray();
        out.write(c);
        le32(out, 0x06054b50); le16(out, 0); le16(out, 0); le16(out, count); le16(out, count);
        le32(out, c.length); le32(out, centralOffset); le16(out, 0);
        return out.toByteArray();
    }

    private static void le16(ByteArrayOutputStream out, int v) {
        out.write(v & 0xff); out.write((v >>> 8) & 0xff);
    }

    private static void le32(ByteArrayOutputStream out, int v) {
        out.write(v & 0xff); out.write((v >>> 8) & 0xff); out.write((v >>> 16) & 0xff); out.write((v >>> 24) & 0xff);
    }

    private static void expectRejected(byte[] zip, String what) {
        try {
            SaveArchive.extractRaw(zip);
            throw new AssertionError(what + ": accepted a bad archive");
        } catch (IOException expected) {
            // fine
        }
    }

    public static void main(String[] args) throws Exception {
        byte[] mhgu = payload(MHGU_SIZE, 3);
        byte[] mhxx = payload(MHXX_SIZE, 9);

        // 1) XTH Java Android exporter: method 8 + data descriptor + UTF-8 flag.
        byte[] javaZip = javaZip("system", mhgu);
        int method = (javaZip[8] & 0xff) | ((javaZip[9] & 0xff) << 8);
        int flags = (javaZip[6] & 0xff) | ((javaZip[7] & 0xff) << 8);
        if (method != 8 || (flags & 8) == 0) throw new AssertionError("fixture is not XTH Java style: method=" + method + " flags=" + flags);
        same(SaveArchive.extractRaw(javaZip), mhgu, "XTH Java-style deflate (data descriptor), MHGU");

        // 2) XTH PC / raw-deflate exporter: method 8, sizes in the local header, no descriptor.
        byte[] pcZip = manualZip(new String[] {"system"}, new byte[][] {mhgu}, new int[] {8});
        same(SaveArchive.extractRaw(pcZip), mhgu, "XTH PC-style raw deflate, MHGU");

        // 3) Stored entry (our own older/mobile archives) and MHXX-sized save.
        byte[] stored = manualZip(new String[] {"system"}, new byte[][] {mhxx}, new int[] {0});
        same(SaveArchive.extractRaw(stored), mhxx, "stored MHXX-style payload");
        byte[] pcMhxx = manualZip(new String[] {"system"}, new byte[][] {mhxx}, new int[] {8});
        same(SaveArchive.extractRaw(pcMhxx), mhxx, "XTH PC-style raw deflate, MHXX size");

        // 4) Title-folder layout with a directory and an ignored system_backup (all XTH uploads may include them).
        byte[] nested = manualZip(
                new String[] {"0100770008DD8000/", "0100770008DD8000/system", "0100770008DD8000/system_backup"},
                new byte[][] {new byte[0], mhgu, mhxx}, new int[] {0, 8, 8});
        same(SaveArchive.extractRaw(nested), mhgu, "XTH-style nested title folder + backup");

        // 5) Corruption is still rejected, even when deflate data is used.
        byte[] corrupt = javaZip.clone();
        corrupt[corrupt.length / 2] ^= 0x5a;
        expectRejected(corrupt, "corrupt XTH Java-style deflate archive");

        System.out.println("PASS: XTH deflate ZIP compatibility (Android SaveArchive): Java data-descriptor, PC raw deflate, stored, nested/backup, MHGU/MHXX sizes, CRC");
    }
}
