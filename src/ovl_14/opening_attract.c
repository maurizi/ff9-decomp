#include "ovl_14.h"

s32 opening_attract(s32 idx) {
    s32 timer;
    s32 i;
    s32 tim;
    s32 pad;
    s32 id;
    s32 k;
    s32 btn;

    i = 0;
    timer = -1;
    opening_attractInit(idx);
    do {
        opening_attractClearOt();
        pad_update();
        switch (g_attractState) {
        case ATTRACT_ST_START:
            i = 0;
            timer = -1;
            g_attractState = ATTRACT_ST_IMAGES;
            g_attractSkipped = 1;
            break;
        case ATTRACT_ST_IMAGES:
            if (i < ATTRACT_IMAGES) {
                k = idx * ATTRACT_IMAGES + i;
                id = g_attractImages[k] | DB_TIM;
                if (timer == -1) {
                    tim = (s32)db_lookupRegistered(DB_GET_ADDR, id, 0);
                    file_setTimPos(tim, VRAM_IMAGE_CLUT_X, VRAM_IMAGE_CLUT_Y, VRAM_IMAGE_X, VRAM_IMAGE_Y);
                    file_loadTim(tim);
                    timer = ATTRACT_FRAMES;
                    game_startFade(FADE_FLAT, FADE_SUB, ATTRACT_FADE_FRAMES, FADE_COLOR_NONE);
                } else if (timer != 0) {
                    pad = g_padPortPressed[0];
                    setSprt(&g_attractSprites[g_gameState->gameData->drawBuf][0]);
                    g_attractSprites[g_gameState->gameData->drawBuf][0].r0 = 0x80;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].g0 = 0x80;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].b0 = 0x80;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].x0 = 0;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].y0 = 0;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].u0 = 0;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].v0 = 0;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].w = ATTRACT_LEFT_W;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].h = SCREEN_H;
                    g_attractSprites[g_gameState->gameData->drawBuf][0].clut = getClut(VRAM_IMAGE_CLUT_X, VRAM_IMAGE_CLUT_Y);
                    addPrim(&g_gameState->gameData->ot[g_gameState->gameData->drawBuf][SCREEN_OTZ], &g_attractSprites[g_gameState->gameData->drawBuf][0]);
                    setDrawTPage(&g_attractTpages[g_gameState->gameData->drawBuf][0], 1, 1, getTPage(2, 0, VRAM_IMAGE_X, VRAM_IMAGE_Y));
                    addPrim(&g_gameState->gameData->ot[g_gameState->gameData->drawBuf][SCREEN_OTZ], &g_attractTpages[g_gameState->gameData->drawBuf][0]);
                    setlen((g_attractSprites[g_gameState->gameData->drawBuf] + 1), PRIM_LEN(SPRT));
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->code = GPU_SPRT;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->r0 = 0x80;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->g0 = 0x80;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->b0 = 0x80;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->x0 = ATTRACT_LEFT_W;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->y0 = 0;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->u0 = 0;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->v0 = 0;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->w = SCREEN_W - ATTRACT_LEFT_W;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->h = SCREEN_H;
                    (g_attractSprites[g_gameState->gameData->drawBuf] + 1)->clut = getClut(VRAM_IMAGE_CLUT_X, VRAM_IMAGE_CLUT_Y);
                    addPrim(&g_gameState->gameData->ot[g_gameState->gameData->drawBuf][SCREEN_OTZ], (g_attractSprites[g_gameState->gameData->drawBuf] + 1));
                    setDrawTPage(g_attractTpages[g_gameState->gameData->drawBuf] + 1, 1, 1, getTPage(2, 0, VRAM_IMAGE_X + ATTRACT_LEFT_W, VRAM_IMAGE_Y));
                    addPrim(&g_gameState->gameData->ot[g_gameState->gameData->drawBuf][SCREEN_OTZ], (g_attractTpages[g_gameState->gameData->drawBuf] + 1));
                    pad &= PAD_CONFIRM | PAD_START;
                    btn = pad;
                    if (!(g_attractFlags.bits & ATTRACT_FADING) || btn) {
                        if (btn) {
                            if (timer >= ATTRACT_SKIP_FADE_FRAMES + 1) {
                                timer = ATTRACT_SKIP_FADE_FRAMES;
                            }
                            g_attractSkipped = 1;
                            g_padPortMask[0] = -1;
                            g_attractFlags.bits |= ATTRACT_SKIP;
                        }
                        if (!(g_attractFlags.bits & ATTRACT_FADING) && timer < ATTRACT_FADE_FRAMES + 1) {
                            game_startFade(FADE_FLAT, FADE_SUB, timer, FADE_COLOR_FULL);
                            g_attractFlags.bits |= ATTRACT_FADING;
                        }
                    }
                    timer--;
                } else {
                    timer = -1;
                    g_attractFlags.bits &= ~ATTRACT_FADING;
                    if (g_attractFlags.bits & ATTRACT_SKIP) {
                        i = ATTRACT_IMAGES;
                    } else {
                        i++;
                    }
                }
            } else {
                timer = TITLE_IDLE_FRAMES;
                g_padPortMask[0] = 0;
                scene_setFadeScreen(g_attractSkipped);
                scene_set(SCENE_TITLE);
                g_attractState = ATTRACT_ST_TITLE;
            }
            break;
        case ATTRACT_ST_TITLE:
            scene_update();
            if (scene_get() == SCENE_END) {
                g_attractState = ATTRACT_ST_STARTED;
            }
            menu_update();
            game_updateWindows();
            if (!(g_attractFlags.bits & ATTRACT_IDLE_FADE) && (u8)scene_isTitleIdle() && timer < TITLE_IDLE_FADE + 1) {
                game_startFade(FADE_FLAT, FADE_SUB, TITLE_IDLE_FADE, FADE_COLOR_FULL);
                if (g_gameState->disc != DISC_NONE && (g_gameState->disc & DISC_1)) {
                    opening_soundCmd(SND_SONG_VOL_INTPL, TITLE_MUSIC, TITLE_IDLE_FADE, 0, 0);
                }
                g_attractFlags.bits |= ATTRACT_IDLE_FADE;
            }
            if (timer == 0) {
                if (g_attractState != ATTRACT_ST_STARTED) {
                    g_attractState = ATTRACT_ST_TIMEOUT;
                }
                if (g_gameState->disc != DISC_NONE && (g_gameState->disc & DISC_1)) {
                    opening_soundCmd(SND_MUSIC_STOP, TITLE_MUSIC, 0, 0, 0);
                }
            }
            if ((g_attractFlags.bits & ATTRACT_IDLE_FADE) || (u8)scene_isTitleIdle()) {
                timer--;
            }
            break;
        }
        game_updateFade();
        opening_attractSwap();
    } while ((u32)g_attractState < ATTRACT_ST_TIMEOUT);
    opening_attractFree(idx);
    return g_attractState == ATTRACT_ST_STARTED;
}

s32 opening_attractInit(s32 idx) {
    u8 *data;
    FileEntry *file;

    while (cdRead_update(g_gameState->gameData->cdRead) != 0) {
    }
    file = file_find(DIR_COMMON, g_attractFiles[idx]);
    cdRead_init(g_gameState->gameData->cdRead, file->sector, (file->link - file->sector) << 11, g_loadAreaEnd + 0x10000, 0, -1, 0);
    while (cdRead_update(g_gameState->gameData->cdRead) != 0) {
    }
    data = g_loadAreaEnd + 0x10000;
    g_attractData = data;
    db_register((s32)data, 0);
    game_startFade(FADE_FLAT, FADE_SUB, 0, FADE_COLOR_FULL);
    g_attractState = ATTRACT_ST_START;
    g_attractFlags.bits = 0;
    g_padPortMask[0] = 0;
    return 0;
}

s32 opening_attractFree(s32 unused) {
    db_unregister(g_attractData);
    g_attractData = NULL;
    return 0;
}

void opening_attractClearOt(void) {
    GameData *ctx = g_gameState->gameData;
    ClearOTagR(ctx->ot[ctx->drawBuf], OT_LEN);
}

void opening_attractSwap(void) {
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
