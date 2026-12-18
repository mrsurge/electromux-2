package org.electromux.calculator;

import android.content.Context;
import java.io.*;
import java.nio.file.*;
import java.util.zip.ZipInputStream;
import java.util.zip.ZipEntry;
import org.chromium.base.CommandLine;
import org.electromux.host.HostApplication;

/** Stages ordinary files so Chromium can navigate the original calculator file URLs. */
public final class CalculatorApplication extends HostApplication {
    @Override protected void attachBaseContext(Context base) {
        super.attachBaseContext(base);
        if (getProcessName().equals(getPackageName())) {
            CommandLine.getInstance().appendSwitchWithValue("fail-unsupported", "false");
        }
    }

    @Override public void ensureBrowserStarted() {
        try {
            Path resources = getFilesDir().toPath().resolve("node-runtime/resources");
            Files.createDirectories(resources);
            String revision;
            try (BufferedReader reader = new BufferedReader(new InputStreamReader(
                    getAssets().open("calculator.sha256"), java.nio.charset.StandardCharsets.US_ASCII))) {
                revision = reader.readLine();
            }
            if (revision == null || !revision.matches("[0-9a-f]{64}")) throw new IOException("Invalid package revision");
            Path version = resources.resolve("calculator-" + revision);
            if (!Files.isDirectory(version)) {
                Path stage = Files.createTempDirectory(resources, "staging-");
                try (ZipInputStream zip = new ZipInputStream(getAssets().open("calculator.zip"))) {
                    ZipEntry item;
                    byte[] buffer = new byte[32768];
                    while ((item = zip.getNextEntry()) != null) {
                        Path dest = stage.resolve(item.getName()).normalize();
                        if (!dest.startsWith(stage) || item.isDirectory()) throw new IOException("Invalid package entry");
                        Files.createDirectories(dest.getParent());
                        try (OutputStream output = Files.newOutputStream(dest, StandardOpenOption.CREATE_NEW)) {
                            int n;
                            while ((n = zip.read(buffer)) != -1) output.write(buffer, 0, n);
                        }
                    }
                    Files.move(stage, version, StandardCopyOption.ATOMIC_MOVE);
                } finally {
                    if (Files.exists(stage)) {
                        try (java.util.stream.Stream<Path> paths = Files.walk(stage)) {
                            for (Path path : (Iterable<Path>) paths.sorted(java.util.Comparator.reverseOrder())::iterator) Files.delete(path);
                        }
                    }
                }
            }
            Path app = resources.resolve("app");
            if (!Files.isSymbolicLink(app) || !Files.readSymbolicLink(app).equals(version.getFileName())) {
                Path link = resources.resolve("app-next");
                Files.deleteIfExists(link);
                Files.createSymbolicLink(link, version.getFileName());
                Files.move(link, app, StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
            }
        } catch (IOException error) {
            throw new IllegalStateException("Could not prepare calculator", error);
        }
        super.ensureBrowserStarted();
    }
}
