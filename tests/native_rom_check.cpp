#include "rom_reader.h"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <unistd.h>

int main() {
    auto* file = std::tmpfile();
    assert(file != nullptr);
    const int fd = fileno(file);
    assert(check_rom_access(fd) == RomAccess::invalid_layout);

    std::array<std::uint8_t, 0x240> image {};
    image[0x20] = 0x00;
    image[0x21] = 0x02;
    image[0x2c] = 0x20;
    image[0x30] = 0x20;
    image[0x31] = 0x02;
    image[0x3c] = 0x20;
    assert(write(fd, image.data(), image.size()) == static_cast<ssize_t>(image.size()));
    assert(lseek(fd, 64, SEEK_SET) == 64);
    assert(check_rom_access(fd) == RomAccess::readable);
    assert(lseek(fd, 0, SEEK_CUR) == 64);

    const std::uint8_t oversized = 0x21;
    assert(pwrite(fd, &oversized, 1, 0x3c) == 1);
    assert(check_rom_access(fd) == RomAccess::invalid_layout);

    const std::uint8_t zero = 0;
    assert(pwrite(fd, &zero, 1, 0x3c) == 1);
    assert(check_rom_access(fd) == RomAccess::invalid_layout);
    assert(std::fclose(file) == 0);
    assert(check_rom_access(-1) == RomAccess::unavailable);

    int pipe_ends[2];
    assert(pipe(pipe_ends) == 0);
    assert(check_rom_access(pipe_ends[0]) == RomAccess::unavailable);
    assert(close(pipe_ends[0]) == 0);
    assert(close(pipe_ends[1]) == 0);
}
