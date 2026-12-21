package dev.twilight.library;

import android.content.ContentResolver;
import android.net.Uri;
import android.os.ParcelFileDescriptor;

import java.io.IOException;

final class NativeRomAccess {
    enum Result { READABLE, UNAVAILABLE, INVALID_LAYOUT, LIBRARY_UNAVAILABLE }

    private NativeRomAccess() {}

    static Result check(ContentResolver resolver, Uri uri) {
        try (ParcelFileDescriptor file = resolver.openFileDescriptor(uri, "r")) {
            if (file == null) {
                return Result.UNAVAILABLE;
            }
            System.loadLibrary("twilight_native");
            switch (checkDescriptor(file.getFd())) {
                case 0:
                    return Result.READABLE;
                case 2:
                    return Result.INVALID_LAYOUT;
                default:
                    return Result.UNAVAILABLE;
            }
        } catch (IOException | SecurityException exception) {
            return Result.UNAVAILABLE;
        } catch (UnsatisfiedLinkError error) {
            return Result.LIBRARY_UNAVAILABLE;
        }
    }

    private static native int checkDescriptor(int fd);
}
