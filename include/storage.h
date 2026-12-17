
#ifndef STORAGE_H
#define STORAGE_H

#include "course.h"

int storage_load(Catalog *catalog, const char *path, char *error, size_t error_len);
int storage_save(const Catalog *catalog, const char *path, char *error, size_t error_len);

#endif
