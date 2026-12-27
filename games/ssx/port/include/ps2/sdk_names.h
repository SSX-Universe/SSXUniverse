// The C library's functions as the decomp declares and names them, under the port's names for them
// (port/game/sdk_names.cpp): lengths and sizes are ints there. Included by compat.h into every game unit.
#ifndef SSX1_PS2_SDK_NAMES_H
#define SSX1_PS2_SDK_NAMES_H

#define libm__sqrt port_sqrt
#define libc__memcmp port_memcmp
#define libc__memcpy port_memcpy
#define libc__strncpy port_strncpy
#define libc__vsprintf port_vsprintf
#define sceVu0MulMatrix port_mul_matrix
#ifdef __cplusplus
extern "C" void port_qsort(void* base, int count, int size, int (*compare)(const void*, const void*));
#endif
#define qsort port_qsort // the game's has other types than the C library's

#endif // SSX1_PS2_SDK_NAMES_H
