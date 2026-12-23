#pragma once
/* The page passes the models in ready, so names and messages go nowhere. */
#include <stddef.h>
#define stderr 0
#define fprintf(...) ((void)0)
static inline int snprintf(char *to, size_t n, const char *f, ...) { (void)f; if (n) to[0] = 0; return 0; }
