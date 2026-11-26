#include "ff9.h"

CdReadCtx *cdRead_init(void *ctx, s32 sector, s32 size, void *dest, s32 offset, s32 chunk, void (*onDone)(CdReadCtx *)) {
    CdReadCtx *cdCtx = ctx;
    if (cdCtx != NULL) {
        cdCtx->sector = sector;
        cdCtx->size = size;
        cdCtx->dest = dest;
        cdCtx->offset = offset;
        cdCtx->end = dest;
        cdCtx->chunk = chunk;
        cdCtx->onDone = onDone;
        cdCtx->requestSize = size;
        cdCtx->state = CDREAD_WAIT_CD;
    }
    return cdCtx;
}

s32 cdRead_update(void *ctx) {
    CdReadCtx *cdCtx = ctx;
    s32 bytes;

    if (cdCtx != NULL) {
        switch (cdCtx->state) {
        case CDREAD_WAIT_CD:
            if (cd_getState() == 0) {
                cdCtx->state = CDREAD_START;
            }
            break;
        case CDREAD_START:
            bytes = cdCtx->size - cdCtx->offset;
            if (cdCtx->chunk != -1 && cdCtx->chunk < bytes) {
                bytes = cdCtx->chunk;
            }
            if (bytes != 0) {
                cd_readAsync(g_gameState->imgSector + cdCtx->sector + cdCtx->offset / 2048, bytes, cdCtx->dest, NULL);
            }
            cdCtx->chunk = bytes;
            cdCtx->state = CDREAD_READING;
            cdCtx->end = cdCtx->dest + bytes;
            return 3;
        case CDREAD_READING:
            if (cd_getState() == 0) {
                if (cdCtx->onDone != NULL) {
                    cdCtx->onDone(cdCtx);
                }
                cdCtx->state = CDREAD_DONE;
            }
            break;
        default:
            return 0;
        }
        return cdCtx->state;
    }
    return 0;
}

s32 cdRead_getBytesRead(CdReadCtx *ctx) {
    if (ctx->state >= CDREAD_READING) {
        return g_cdLoad.bytesRead;
    }
    return 0;
}
