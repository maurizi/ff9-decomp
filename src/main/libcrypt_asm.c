#include "ff9.h"

/* LibCrypt, the PAL copy protection (only linked in PAL builds): hand-written, reads the key from the disc's
 * subchannel through the CD drive and leaves it in COP0 for file_checkLibCrypt (docs/versions.md). */
#if VERSION_ES
INCLUDE_ASM("asm/us/main/nonmatchings/libcrypt_asm", func_800228D0_es);
#endif
