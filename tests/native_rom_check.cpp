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

    std::array<std::uint8_t, 0x280> image {};
    image[0x20] = 0x00;
    image[0x21] = 0x02;
    image[0x2c] = 0x20;
    image[0x30] = 0x20;
    image[0x31] = 0x02;
    image[0x3c] = 0x20;
    // Two NitroFS entries at 0x240. File 0 contains two bytes.
    image[0x48] = 0x40;
    image[0x49] = 0x02;
    image[0x4c] = 0x10;
    image[0x240] = 0x60;
    image[0x241] = 0x02;
    image[0x244] = 0x62;
    image[0x245] = 0x02;
    image[0x248] = 0x70;
    image[0x249] = 0x02;
    image[0x24c] = 0x80;
    image[0x24d] = 0x02;
    image[0x260] = 0x11;
    image[0x261] = 0x22;
    image[0x270] = 0x33;
    assert(write(fd, image.data(), image.size()) == static_cast<ssize_t>(image.size()));
    assert(lseek(fd, 64, SEEK_SET) == 64);
    assert(check_rom_access(fd) == RomAccess::readable);
    std::uint8_t data = 0;
    assert(read_rom_file(fd, 0, 1, &data, 1) == RomAccess::readable && data == 0x22);
    assert(read_rom_file(fd, 1, 0, &data, 1) == RomAccess::readable && data == 0x33);
    assert(read_rom_file(fd, 2, 0, &data, 1) == RomAccess::invalid_layout);
    assert(read_rom_file(fd, 0, 2, &data, 1) == RomAccess::invalid_layout);
    assert(read_rom_file(fd, 0, UINT32_MAX, &data, 1) == RomAccess::invalid_layout);
    assert(lseek(fd, 0, SEEK_CUR) == 64);

    const std::uint8_t oversized = 0xff;
    assert(pwrite(fd, &oversized, 1, 0x244) == 1);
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
