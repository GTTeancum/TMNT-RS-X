#pragma once
typedef struct tmnx_dir DIR;
enum {DT_UNKNOWN=0,DT_DIR=4,DT_REG=8};
struct dirent { unsigned char d_type; char d_name[260]; };
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
int closedir(DIR *);
