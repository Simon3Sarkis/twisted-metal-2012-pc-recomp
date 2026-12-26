#pragma once
// glibc's jmp_buf is 200 bytes on x86-64; translated code gets the place from the runtime and only its size matters here
typedef struct __attribute__((aligned(16))) { unsigned long long part[2]; } tmx_jump_part; typedef tmx_jump_part jmp_buf[16];
#ifdef __cplusplus
extern "C"
#endif
int _setjmp(jmp_buf) __attribute__((returns_twice));
#define setjmp _setjmp
