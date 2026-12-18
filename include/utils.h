#ifndef META_UTILS_H
#define META_UTILS_H

#include <stddef.h>
#include <sys/stat.h>
#include <errno.h>

void utils_normalize_path(char *path);
void utils_timestamp(char *buf, size_t buf_size);
int utils_file_exists(const char *path);
int utils_mkdirs(const char *path, mode_t mode);

#endif // META_UTILS_H