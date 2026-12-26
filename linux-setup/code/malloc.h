#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

void* malloc(size_t); void free(void*); void* _aligned_malloc(size_t, size_t); void _aligned_free(void*);      // only named by the compiler's own headers
#ifdef __cplusplus
}
#endif
