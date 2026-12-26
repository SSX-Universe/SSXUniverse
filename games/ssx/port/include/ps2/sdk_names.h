// The functions of Sony's libraries and the C library that the decomp still calls by address, under the port's names for
// them (port/game/sdk_*.cpp, kernel_native.cpp, port/sce/). Included by compat.h into every game unit. A name that the
// decomp gives one of them later simply goes from here.
#ifndef SSX1_PS2_SDK_NAMES_H
#define SSX1_PS2_SDK_NAMES_H

// pads
#define func_00246BF0 scePadPortOpen
#define func_00246D48 scePadPortClose
#define func_00246E40 scePadRead
#define func_00246ED0 scePadGetState
#define func_00247038 scePadGetReqState
#define func_002470D8 scePadInfoAct
#define func_002472B0 scePadInfoMode
#define func_002473B8 scePadSetMainMode
#define func_00247468 scePadSetActDirect
#define func_00247500 scePadSetActAlign
#define func_002476F0 scePadInfoPressMode
#define func_00247720 scePadEnterPressMode

// memory cards
#define func_00251158 sceMcOpen
#define func_00251240 sceMcMkdir
#define func_00251278 sceMcClose
#define func_00251428 sceMcRead
#define func_00251500 sceMcWrite
#define func_00251638 sceMcSync
#define func_00251780 sceMcGetInfo
#define func_002518C8 sceMcGetDir
#define func_00251B20 sceMcFormat
#define func_00251BB0 sceMcDelete

// the kernel
#define func_00264420 ExitDeleteThread
#define func_00264470 ChangeThreadPriority
#define func_00264490 RotateThreadReadyQueue
#define func_002644D0 GetThreadId
#define func_002644E0 ReferThreadStatus
#define func_00264500 SleepThread
#define func_00264510 iWakeupThread
#define func_00265378 iWakeupThread
#define func_00264600 SignalSema
#define func_00264630 PollSema
#define func_002645C0 port_end_of_heap

// films
#define func_0024A290 sceMpegInit
#define func_0024A2E0 sceMpegCreate
#define func_0024A520 sceMpegDelete
#define func_0024A528 sceMpegAddBs
#define func_0024A560 port_mpeg_picture
#define func_0024A678 sceMpegIsEnd
#define func_0024A740 sceMpegAddCallback

// files on a development kit's PC
#define func_00267A70 sceOpen
#define func_00267BC8 sceClose
#define func_00267C80 sceLseek
#define func_00267DF0 sceRead
#define func_00267F20 sceWrite

// the C library, and VU0's matrix product
#define func_002456B8 port_mul_matrix
#define func_002520B8 port_tan
#define func_00252148 port_tanf
#define func_002521D0 port_sqrt
#define func_00252420 port_logf
#define func_002599D8 port_bsearch
#define func_00259AC0 port_malloc
#define func_00259AE8 port_free
#define func_0025A4C8 port_memcmp
#define func_0025A55C port_memcpy
#define func_0025A770 port_qsort
#define func_0025B910 port_strchr
#define func_0025BE30 port_strncasecmp
#define func_0025BF10 port_strncmp
#define func_0025C0C8 port_strncpy
#define func_0025C288 port_strstr
#define func_0025E858 port_vsprintf

// the disc's files (port/game/disc_native.cpp), whose callers spell g++ 2.95's names
#define initDiscFileSystem__FiiP9tDiscFilePFi_v port_disc_init
#define findDiscFileIndex__FPCciPi port_disc_find
#define startDiscFileRead__FiPcii port_disc_read
#define getDiscFileInfo__FiPcPi port_disc_entry
#define libc__strlen__FPCc libc__strlen
#define unpackRefPack__FPCUcPci port_unpack_refpack

#endif // SSX1_PS2_SDK_NAMES_H
