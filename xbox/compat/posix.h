#pragma once
#include <stddef.h>
char *strdup(const char*);
int strcasecmp(const char*,const char*);int strncasecmp(const char*,const char*,size_t);
char *strtok_r(char*,const char*,char**);

#include "malloc.h"
#ifndef M_PI
#define M_PI 3.14159265358979323846264338327950288
#endif

/* Redirect direct authored text conversions away from nxdk libc's assert stubs. */
double tmnx_strtod(const char *,char **);
float tmnx_strtof(const char *,char **);
#define strtod tmnx_strtod
#define strtof tmnx_strtof
