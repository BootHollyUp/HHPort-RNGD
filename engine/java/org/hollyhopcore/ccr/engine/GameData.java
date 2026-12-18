package org.hollyhopcore.ccr.engine;

import java.io.*;
import java.nio.file.*;
import java.security.*;
import java.util.Locale;
import static java.nio.file.StandardCopyOption.ATOMIC_MOVE;

/** The destination names come exclusively from the built-in version manifest. */
final class GameData {
    static volatile boolean czech = "cs".equals(Locale.getDefault().getLanguage());
    static String tr(String english, String cesky) {
        return czech ? cesky : english;
    }

    static final class Entry {
        final String path, sha;
        final long size;
        Entry(String path, long size, String sha) {
            this.path = path;
            this.size = size;
            this.sha = sha;
        }
    }
    interface Source { InputStream open(String path) throws IOException; }
    interface Progress { void update(int percent); }
    private final Path game, staging, incoming, backup, applying;
    private final Entry[] entries;
    final long total;

    GameData(File files, Entry[] entries) {
        this.entries = entries;
        game = files.toPath().resolve("renegade");
        staging = files.toPath().resolve("ccr-import");
        incoming = staging.resolve("new");
        backup = staging.resolve("old");
        applying = staging.resolve("applying");
        long bytes = 0;
        for (Entry e : entries) bytes += e.size;
        total = bytes;
    }

    boolean complete() throws IOException {
        for (Entry e : entries) {
            Path p = game.resolve(e.path);
            if (!Files.isRegularFile(p) || Files.size(p) != e.size) return false;
        }
        return true;
    }

    boolean playable() {
        // Keep existing developer installations with only a few maps usable.
        for (String name : new String[]{"always.dat","always.dbs","Always2.dat","M00_Tutorial.mix"})
            if (!Files.isRegularFile(game.resolve("Data").resolve(name))) return false;
        return true;
    }

    private static void move(Path from, Path to) throws IOException {
        Files.createDirectories(to.getParent());
        Files.move(from, to, ATOMIC_MOVE);
    }

    // Only touch files named by the manifest. A missing staged file while
    // applying means its rename succeeded. Undo that rename before restoring
    // the old copy so recovery itself can be interrupted and repeated.
    void recover() throws IOException {
        if (Files.exists(applying)) {
            for (Entry e : entries) {
                Path next = incoming.resolve(e.path), live = game.resolve(e.path);
                Path old = backup.resolve(e.path);
                if (!Files.exists(next)) move(live, next);
                if (Files.exists(old)) move(old, live);
            }
            Files.delete(applying);
        }
        for (Path dir : new Path[]{incoming, backup}) {
            for (Entry e : entries) Files.deleteIfExists(dir.resolve(e.path));
            Files.deleteIfExists(dir.resolve("Data"));
            Files.deleteIfExists(dir);
        }
        Files.deleteIfExists(staging);
    }

    void install(Source source, Progress progress) throws IOException {
        recover();
        if (game.getParent().toFile().getUsableSpace() < total + (64L << 20))
            throw new IOException(GameData.tr("Free up enough space for game data plus 64 MB.", "Uvolni místo v telefonu pro data a dalších 64 MB."));
        long copied = 0;
        int previous = -1;
        byte[] buffer = new byte[256 * 1024];
        MessageDigest hash;
        try { hash = MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException impossible) { throw new AssertionError(impossible); }
        try {
            for (Entry e : entries) {
                Path dest = incoming.resolve(e.path);
                Files.createDirectories(dest.getParent());
                long count = 0;
                try (InputStream in = source.open(e.path);
                     FileOutputStream out = new FileOutputStream(dest.toFile())) {
                    for (int n; (n = in.read(buffer)) != -1;) {
                        if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
                        count += n;
                        if (count > e.size) throw new IOException(GameData.tr("Incorrect file size for ", "Nesprávná velikost ") + e.path);
                        hash.update(buffer, 0, n);
                        out.write(buffer, 0, n);
                        copied += n;
                        int percent = (int)(copied * 99 / total);
                        if (percent != previous) progress.update(previous = percent);
                    }
                    out.getFD().sync();
                }
                StringBuilder hex = new StringBuilder();
                for (byte b : hash.digest()) hex.append(String.format(Locale.ROOT, "%02x", b & 255));
                if (count != e.size || !e.sha.contentEquals(hex))
                    throw new IOException(GameData.tr("File does not match Steam 1.037 – ", "Soubor neodpovídá Steam 1.037 – ") + e.path);
            }
            Files.createFile(applying);
            for (Entry e : entries) {
                Path live = game.resolve(e.path);
                if (Files.exists(live)) {
                    if (!Files.isRegularFile(live)) throw new IOException(GameData.tr("File conflict at ", "Kolize souboru ") + e.path);
                    move(live, backup.resolve(e.path));
                }
                move(incoming.resolve(e.path), live);
            }
            Files.delete(applying);
        } finally {
            recover();
        }
        progress.update(100);
    }
}
