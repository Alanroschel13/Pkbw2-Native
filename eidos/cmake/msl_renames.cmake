#
# cmake/msl_renames.cmake -- the game's C library names, renamed for its units.
#
# The game's MSL defines the same names as the host's C library.  The boot's
# matched units (Black: CMakeLists.txt; Black 2: cmake/bw2.cmake) compile
# with these definitions, so the game's code keeps its own library under the
# MSL_ spellings and the port's code gets the host's.  CMakeLists.txt says
# why each group is there.
#
set(EIDOS_MSL_RENAMES
    atof=MSL_atof
    atoi=MSL_atoi
    atoll=MSL_atoll
    copysign=MSL_copysign
    cos=MSL_cos
    fabs=MSL_fabs
    fclose=MSL_fclose
    floor=MSL_floor
    fread=MSL_fread
    frexp=MSL_frexp
    fseek=MSL_fseek
    ftell=MSL_ftell
    fwide=MSL_fwide
    ldexp=MSL_ldexp
    memchr=MSL_memchr
    memmove=MSL_memmove
    nan=MSL_nan
    pow=MSL_pow
    qsort=MSL_qsort
    rand=MSL_rand
    rewind=MSL_rewind
    scalbn=MSL_scalbn
    sin=MSL_sin
    sprintf=MSL_sprintf
    srand=MSL_srand
    strcat=MSL_strcat
    strchr=MSL_strchr
    strcmp=MSL_strcmp
    strcpy=MSL_strcpy
    strcspn=MSL_strcspn
    strlen=MSL_strlen
    strncmp=MSL_strncmp
    strncpy=MSL_strncpy
    strstr=MSL_strstr
    strtod=MSL_strtod
    strtol=MSL_strtol
    strtoll=MSL_strtoll
    strtoul=MSL_strtoul
    vsnprintf=MSL_vsnprintf
    wcscpy=MSL_wcscpy
    wcslen=MSL_wcslen)
