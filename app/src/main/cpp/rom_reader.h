#pragma once

enum class RomAccess {
    readable = 0,
    unavailable = 1,
    invalid_layout = 2,
};

// The caller owns fd. All reads are positional and leave its cursor untouched.
RomAccess check_rom_access(int fd);
