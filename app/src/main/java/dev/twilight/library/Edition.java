package dev.twilight.library;

import java.security.MessageDigest;

enum Edition {
    BLACK_2("Black 2", "e51e6dfb8678a3d19dcd2a10691b96a569ca0abb"),
    WHITE_2("White 2", "b5d7490be7b415b8f1e672a53e978a9cc667e56a");

    final String title;
    private final byte[] fingerprint;

    Edition(String title, String fingerprint) {
        this.title = title;
        this.fingerprint = new byte[fingerprint.length() / 2];
        for (int index = 0; index < this.fingerprint.length; index++) {
            int start = index * 2;
            this.fingerprint[index] = (byte) Integer.parseInt(fingerprint.substring(start, start + 2), 16);
        }
    }

    static Edition identify(byte[] fingerprint) {
        for (Edition edition : values()) {
            if (MessageDigest.isEqual(edition.fingerprint, fingerprint)) {
                return edition;
            }
        }
        return null;
    }
}
