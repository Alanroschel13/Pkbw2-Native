package dev.twilight.library;

import java.io.IOException;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;

final class RomFile {
    private static final long MAX_BYTES = 512L * 1024 * 1024;

    private RomFile() {}

    static Edition identify(InputStream stream) throws IOException {
        try {
            // Match known file revisions. This fingerprint does not attest to file provenance.
            MessageDigest digest = MessageDigest.getInstance("SHA-1");
            byte[] buffer = new byte[64 * 1024];
            long total = 0;
            int count;
            while ((count = stream.read(buffer)) != -1) {
                if (Thread.currentThread().isInterrupted()) {
                    throw new InterruptedIOException();
                }
                total += count;
                if (total > MAX_BYTES) {
                    return null;
                }
                digest.update(buffer, 0, count);
            }
            return Edition.identify(digest.digest());
        } catch (NoSuchAlgorithmException exception) {
            throw new IllegalStateException("SHA-1 indisponível", exception);
        }
    }
}
