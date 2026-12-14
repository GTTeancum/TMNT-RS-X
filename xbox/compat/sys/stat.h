#pragma once
#include <stdint.h>
struct stat { uint64_t st_size; unsigned st_mode; };
int stat(const char*, struct stat*);
int mkdir(const char*, int);
