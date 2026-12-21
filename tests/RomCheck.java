package dev.twilight.library;

import java.io.ByteArrayInputStream;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.util.HexFormat;

class RomCheck {
    public static void main(String[] args) throws Exception {
        var hex = HexFormat.of();
        assert Edition.identify(hex.parseHex("e51e6dfb8678a3d19dcd2a10691b96a569ca0abb")) == Edition.BLACK_2;
        assert Edition.identify(hex.parseHex("b5d7490be7b415b8f1e672a53e978a9cc667e56a")) == Edition.WHITE_2;
        assert Edition.identify(new byte[20]) == null;
        assert RomFile.identify(new ByteArrayInputStream(new byte[0])) == null;
        assert RomFile.identify(new ByteArrayInputStream(new byte[] {1, 2, 3})) == null;
        Thread.currentThread().interrupt();
        try {
            RomFile.identify(new ByteArrayInputStream(new byte[] {1}));
            throw new AssertionError("Expected InterruptedIOException");
        } catch (InterruptedIOException expected) {
            Thread.interrupted();
        }
        var oversized = new InputStream() {
            long remaining = 513L * 1024 * 1024;
            public int read() { throw new AssertionError("Expected buffered read"); }
            public int read(byte[] bytes) {
                int count = (int) Math.min(remaining, bytes.length);
                remaining -= count;
                return count == 0 ? -1 : count;
            }
        };
        assert RomFile.identify(oversized) == null;
        assert oversized.remaining > 0;
        System.out.println("7 verificações passaram.");
    }
}
