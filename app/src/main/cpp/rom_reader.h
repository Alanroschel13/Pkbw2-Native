#pragma once

#include <cstddef>
#include <cstdint>

enum class RomAccess {
    readable = 0,
    unavailable = 1,
    invalid_layout = 2,
};

// The caller owns fd. All reads are positional and leave its cursor untouched.
RomAccess check_rom_access(int fd);

// Read a range within a verified NitroFS file ID without copying the ROM.
// Requests past the entry boundary are rejected, including integer overflow.
RomAccess read_rom_file(int fd, std::uint32_t file_id, std::uint32_t offset,
                        std::uint8_t* destination, std::size_t size);
