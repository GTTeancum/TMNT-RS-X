/*
 * Portable C-locale float conversions for the upstream game's native text
 * assets. Xbox nxdk's strtod/strtof are assert(0) stubs. No libc or gameplay
 * emulation: round each exact decimal or hexadecimal ratio to IEEE nearest,
 * ties-to-even, for either binary32 or binary64, without changing game code.
 */
#pragma once
#include <stdint.h>
double tmnx_strtod(const char*,char**);
float tmnx_strtof(const char*,char**);
