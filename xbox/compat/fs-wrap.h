#pragma once
#include <stdio.h>
FILE *tmnx_fopen(const char*,const char*);
int tmnx_remove(const char*),tmnx_rename(const char*,const char*);
#define fopen tmnx_fopen
#define remove tmnx_remove
#define rename tmnx_rename
