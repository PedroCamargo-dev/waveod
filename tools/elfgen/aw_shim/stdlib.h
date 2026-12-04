#pragma once
#include <stddef.h>
#include <stdint.h>
#ifndef RAND_MAX
#define RAND_MAX 0x7fffffff
#endif
static inline void *calloc(size_t, size_t) { return (void *)0; }
static inline void free(void *) {}
