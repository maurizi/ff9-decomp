#include "ff9.h"

void game_initState(void) {
    GameState *gs;

    game_allocState();
    gs = g_gameState;
    game_resetState();
    game_setScreenHeight(SCREEN_H);
    file_initImg();
    file_loadDirTables();
    config_init();
    game_initTimer();
    gs->allocTop = g_allocTop;
}

void game_quitState(void) {
}

void game_allocState(void) {
    g_allocTop = (s32)RAM_GAME_STATE(u8 *);
    g_gameState = &RAM_GAME_STATE(GameStateBlock *)->state;
    g_gameState->dispEnv = RAM_GAME_STATE(GameStateBlock *)->dispEnv;
    g_gameState->drawEnv = RAM_GAME_STATE(GameStateBlock *)->drawEnv;
    g_gameState->dirs = RAM_GAME_STATE(GameStateBlock *)->dirs;
    g_gameState->dirTables = RAM_GAME_STATE(GameStateBlock *)->dirTables;
    g_allocTop = (s32)(RAM_GAME_STATE(GameStateBlock *) + 1);
}

void game_resetState(void) {
    GameState *gs = g_gameState;
    s32 i;

    gs->flags = GS_RELOAD_FILE_TABLES;
    gs->disc = DISC_NONE;
    gs->allocTop = 0;
    gs->mode = GS_MODE_OPENING;
    gs->prevMode = GS_MODE_OPENING;
    gs->imgSector = -1;
    gs->gameData = NULL;
    game_setClearColor(0, 0, 0);
    game_setScreenHeight(SCREEN_H);
    gs->vsyncMode = 0;
    for (i = 14; i >= 0; i--) {
        gs->dirs[i].type = i;
        gs->dirs[i].count = 0;
        gs->dirs[i].tableSector = 0;
        gs->dirs[i].firstSector = 0;
        gs->dirTables[i] = NULL;
    }
    gs->dirCount = 0;
    for (i = 0; (u32)i < 15; i++) {
        gs->unk34[i] = 0;
    }
}

void game_setClearColor(s32 r, s32 g, s32 b) {
    DRAWENV *env;

    env = g_gameState->drawEnv;
    env[1].r0 = r;
    env[0].r0 = r;
    env = g_gameState->drawEnv;
    env[1].g0 = g;
    env[0].g0 = g;
    env = g_gameState->drawEnv;
    env[1].b0 = b;
    env[0].b0 = b;
}

void game_setScreenHeight(s32 h) {
    Unk4 fade_getColor(void);
    Unk4 col;
    RECT rect;
    s32 fade;
    s32 busy;
    DRAWENV *draw;

    fade = 0;
    if (fade_isActive() || fade_isBusy()) {
        fade = 1;
    }
    busy = fade_isSubtractive();
    col = fade_getColor();
    if (busy == 1) {
        col.b[0] = 0xFF - col.b[0];
        col.b[1] = 0xFF - col.b[1];
        col.b[2] = 0xFF - col.b[2];
    }
    if (!fade) {
        col.b[0] = g_gameState->drawEnv->r0;
        col.b[1] = g_gameState->drawEnv->g0;
        col.b[2] = g_gameState->drawEnv->b0;
    }
    if (g_gameState->dispEnv->disp.h < h) {
        rect.x = 0;
        rect.y = g_gameState->dispEnv->disp.h;
        rect.w = 0x280;
        rect.h = h - g_gameState->dispEnv->disp.h;
        ClearImage(&rect, col.b[0], col.b[1], col.b[2]);
        DrawSync(0);
    }
    SetDefDispEnv(&g_gameState->dispEnv[0], SCREEN_W, 0, SCREEN_W, h);
    SetDefDispEnv(&g_gameState->dispEnv[1], 0, 0, SCREEN_W, h);
    g_gameState->dispEnv[0].isinter = g_gameState->dispEnv[1].isinter = 0;
    g_gameState->dispEnv[0].screen.x = g_gameState->dispEnv[1].screen.x = 0;
    g_gameState->dispEnv[0].screen.y = g_gameState->dispEnv[1].screen.y = (SCREEN_H_TV - h) / 2;
    g_gameState->dispEnv[0].screen.h = g_gameState->dispEnv[1].screen.h = h;
    SetDefDrawEnv(&g_gameState->drawEnv[0], 0, 0, SCREEN_W, h);
    SetDefDrawEnv(&g_gameState->drawEnv[1], SCREEN_W, 0, SCREEN_W, h);
    draw = g_gameState->drawEnv;
    draw[1].dfe = 1;
    draw[0].dfe = 1;
    draw = g_gameState->drawEnv;
    draw[1].dtd = 1;
    draw[0].dtd = 1;
    draw = g_gameState->drawEnv;
    draw[1].isbg = 1;
    draw[0].isbg = 1;
    VSync(0);
    if (g_gameState->gameData != NULL) {
        PutDispEnv(&g_gameState->dispEnv[g_gameState->gameData->drawBuf]);
    }
}

void game_freezeScreen(void) {
    Unk4 fade_getColor(void); /* ovl_0a declares it with an out-pointer */
    Unk4 col;
    s32 fade;
    s32 busy;

    if (g_gameState->gameData != NULL) {
        VSync(0);
        PutDispEnv(&g_gameState->dispEnv[g_gameState->gameData->drawBuf]);
        fade = 0;
        memmove(&g_freezeDrawEnv, &g_gameState->drawEnv[g_gameState->gameData->drawBuf ^ 1], sizeof(DRAWENV));
        if (fade_isActive() || fade_isBusy()) {
            fade = 1;
        }
        busy = fade_isSubtractive();
        col = fade_getColor();
        if (fade && !busy) {
            g_freezeDrawEnv.isbg = 1;
            g_freezeDrawEnv.r0 = col.b[0];
            g_freezeDrawEnv.g0 = col.b[1];
            g_freezeDrawEnv.b0 = col.b[2];
        } else {
            g_freezeDrawEnv.isbg = 0;
        }
        PutDrawEnv(&g_freezeDrawEnv);
        DrawSync(0);
    }
}
