#include <jni.h>

#include "rom_reader.h"

extern "C" JNIEXPORT jint JNICALL
Java_dev_twilight_library_NativeRomAccess_checkDescriptor(JNIEnv*, jclass, jint fd) {
    return static_cast<jint>(check_rom_access(fd));
}
