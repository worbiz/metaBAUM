#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void utils_normalize_path(char *path) {
    int len = strlen(path);
    if (len == 0) return;
    
    // Endenden Slash entfernen (außer bei root "/")
    if (len > 1 && path[len-1] == '/') {
        path[len-1] = '\0';
    }
    
    // Doppelte Slashes bereinigen
    char *read = path;
    char *write = path;
    int in_slash = 0;
    
    while (*read) {
        if (*read == '/') {
            if (!in_slash) {
                *write++ = *read;
                in_slash = 1;
            }
            read++;
        } else {
            *write++ = *read;
            in_slash = 0;
            read++;
        }
    }
    *write = '\0';
    
    // Sicherstellen, dass Pfad nicht leer ist
    if (strlen(path) == 0) {
        strcpy(path, ".");
    }
}

void utils_timestamp(char *buf, size_t buf_size) {
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(buf, buf_size, "%Y-%m-%d %H:%M:%S", t);
}

int utils_file_exists(const char *path) {
    struct stat buffer;
    return (stat(path, &buffer) == 0);
}

int utils_mkdirs(const char *path, mode_t mode) {
    char *copy = strdup(path);
    if (!copy) return -1;
    
    char *ptr = copy;
    int ret = 0;
    
    while (*ptr) {
        if (*ptr == '/') {
            *ptr = '\0';
            if (mkdir(copy, mode) == -1 && errno != EEXIST) {
                ret = -1;
                break;
            }
            *ptr = '/';
        }
        ptr++;
    }
    
    if (ret == 0) {
        mkdir(copy, mode);
    }
    
    free(copy);
    return ret;
}