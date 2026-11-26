#include "ovl_14.h"

#if !VERSION_JP /* (JP: no boot screen; the object holds only the world camera setters) */
void opening_bootScreen(void) {
    RECT *imgRect;
    s32 framesLeft;

    framesLeft = BOOT_SCREEN_FRAMES;
    opening_bootScreenLoad();
    file_getTimRects((void *)g_bootScreenImage, NULL, &imgRect);
    imgRect->w *= 4;
    do {
        opening_bootClearOt();
        pad_update();
        if (framesLeft == BOOT_SCREEN_FRAMES) {
            game_startFade(FADE_FLAT, FADE_SUB, BOOT_FADE_FRAMES, FADE_COLOR_NONE);
        } else if (framesLeft == BOOT_FADE_FRAMES) {
            game_startFade(FADE_FLAT, FADE_SUB, BOOT_FADE_FRAMES, FADE_COLOR_FULL);
        }
        setSprt(&g_bootScreenSprite[g_gameState->gameData->drawBuf]);
        g_bootScreenSprite[g_gameState->gameData->drawBuf].r0 = 0x80;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].g0 = 0x80;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].b0 = 0x80;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].x0 = (SCREEN_W - imgRect->w) / 2;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].y0 = (SCREEN_H - imgRect->h) / 2;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].u0 = 0;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].v0 = 0;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].w = imgRect->w;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].h = imgRect->h;
        g_bootScreenSprite[g_gameState->gameData->drawBuf].clut = getClut(VRAM_IMAGE_CLUT_X, VRAM_IMAGE_CLUT_Y);
        addPrim(&g_gameState->gameData->ot[g_gameState->gameData->drawBuf][SCREEN_OTZ], &g_bootScreenSprite[g_gameState->gameData->drawBuf]);
        setDrawTPage(&g_bootScreenTpage[g_gameState->gameData->drawBuf], 1, 1, getTPage(0, 0, VRAM_IMAGE_X, VRAM_IMAGE_Y));
        addPrim(&g_gameState->gameData->ot[g_gameState->gameData->drawBuf][SCREEN_OTZ], &g_bootScreenTpage[g_gameState->gameData->drawBuf]);
        framesLeft--;
        game_updateFade();
        opening_bootSwap();
    } while (framesLeft > 0);
    opening_bootScreenFree();
}

void opening_bootScreenLoad(void) {
    u8 *data;
    FileEntry *file;

    while (cdRead_update(g_gameState->gameData->cdRead) != 0) {
    }
    file = file_find(DIR_COMMON, FILE_BOOT_SCREEN);
    cdRead_init(g_gameState->gameData->cdRead, file->sector, (file->link - file->sector) << 11, g_loadAreaEnd + 0x10000, 0, -1, 0);
    while (cdRead_update(g_gameState->gameData->cdRead) != 0) {
    }
    data = g_loadAreaEnd + 0x10000;
    g_bootScreenData = data;
    db_register((s32)data, 0);
    g_bootScreenImage = (s32)db_lookupRegistered(DB_GET_ADDR, BOOT_SCREEN_TIM, 0);
    file_setTimPos(g_bootScreenImage, VRAM_IMAGE_CLUT_X, VRAM_IMAGE_CLUT_Y, VRAM_IMAGE_X, VRAM_IMAGE_Y);
    file_loadTim(g_bootScreenImage);
    game_startFade(FADE_FLAT, FADE_SUB, 0, FADE_COLOR_FULL);
    g_padPortMask[0] = 0;
}

void opening_bootScreenFree(void) {
    db_unregister(g_bootScreenData);
    g_bootScreenData = NULL;
}

void opening_bootClearOt(void) {
    GameData *ctx = g_gameState->gameData;
    ClearOTagR(ctx->ot[ctx->drawBuf], OT_LEN);
}

void opening_bootSwap(void) {
    GameData *ctx;
    u8 i;

    DrawSync(0);
    g_gameState->vsyncMode = 0;
    VSync(g_gameState->vsyncMode);
    ResetGraph(1);
    PutDispEnv(&g_gameState->dispEnv[g_gameState->gameData->drawBuf]);
    ctx = g_gameState->gameData;
    i = ctx->drawBuf;
    DrawOTagEnv(ctx->ot[i] + OT_LAST, &g_gameState->drawEnv[i]);
    g_gameState->gameData->drawBuf ^= 1;
    gfx_setBuffer(g_gameState->gameData->drawBuf);
}

#endif

void opening_setWorldCamKeepNew(void) {
    g_gameState->gameData->worldCamKeep = 1;
}

void opening_setWorldCamKeepLoad(void) {
    GameData *ctx = g_gameState->gameData;
    if (ctx->worldCamKeep == 0) {
        ctx->worldCamKeep = 2;
    }
}
