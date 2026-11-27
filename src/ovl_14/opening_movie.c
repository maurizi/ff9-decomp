#include "ovl_14.h"

s32 opening_movieThenTitle(void) {
    u8 *mbgWork;
    s32 timer;
    s32 i;
    s32 mbgStatus;
    s32 end;

    mbgWork = g_loadAreaEnd + LOAD_MOVIE_WORK;
    timer = -1;
    opening_movieInit();
    do {
        opening_movieClearOt();
        pad_update();
        switch (g_movieState) {
        case MOVIE_ST_START:
            if (g_gameState->disc != DISC_NONE && (g_gameState->disc & DISC_1)) {
                g_movieSkipped = 0;
                g_movieFlags = 1;
                g_movieState = MOVIE_ST_OPEN;
                fade_clear();
            } else {
                if (!(g_gameState->gameData->flags & GD_MUSIC_PLAYING)) {
                    opening_soundCmd(SND_MUSIC_PLAY, TITLE_MUSIC, 0, 0, 0);
                    opening_soundCmd(SND_SONG_VOL_FROM_INTPL, TITLE_MUSIC, TITLE_MUSIC_FADE_IN, 0, SND_VOL_MAX);
                }
                g_movieSkipped = 1;
                g_movieState = MOVIE_ST_END;
                g_movieFlags |= MOVIE_DONE;
                fade_out(1);
            }
            break;
        case MOVIE_ST_OPEN:
            i = 1;
            if (g_gameState->gameData->drawBuf != 0) {
                i = 2;
            }
            g_movieFlagQueue[0][i - 1] = MOVIE_NO_SCENES | MOVIE_NO_FADE | MOVIE_NO_OT;
            g_movieFlagQueue[0][i] = MOVIE_PLAYING;
            g_gameState->vsyncMode = 4;
            DrawSync(0);
            MBG_init(MBG_INIT_ONE_BUF, &mbgWork);
            mbg_setRgb24(1);
            mbg_setEndCallback(opening_movieOnEnd);
            g_movieLastFrame = g_mbgFrame;
            mbg_play(1, 0);
            g_movieState = MOVIE_ST_PLAY;
            break;
        case MOVIE_ST_PLAY:
            if ((g_movieFlags & MOVIE_PLAYING) && (mbg_getStatus() & MBG_STATUS_PLAYING)) {
#if VERSION_JP
                /* The do-while only raises timer's reference count (a use counts once more per loop it is in), so
                 * global-alloc gives it a register ahead of g_movieFlags' high half, as JP has; without it they swap. */
                do {
#endif
                mbgStatus = mbg_update(0);
                end = mbg_getLastFrame();
                if (mbgStatus != 0) {
                    DrawOTag(g_gameState->gameData->ot[g_gameState->gameData->drawBuf ^ 1] + OT_LAST);
#if VERSION_JP
                } else if (timer == -1 && g_gameState->gameData->drawBuf == 0) {
#else
                } else if (timer == -1 && g_gameState->gameData->drawBuf == 0 && !(g_movieFlags & MOVIE_SKIPPING)) {
#endif
                    g_gameState->dispEnv[g_gameState->gameData->drawBuf].disp.x = 0x1E0;
                }
                if ((g_mbgFrame >= end || g_movieLastFrame >= g_mbgFrame || timer == 0) && !(g_movieFlags & MOVIE_ENDED)) {
                    if (timer == 0) {
                        mbg_stop();
                        cd_pause();
                        if (!(g_gameState->gameData->flags & GD_MUSIC_PLAYING)) {
                            opening_soundCmd(SND_MUSIC_PLAY, TITLE_MUSIC, 0, 0, 0);
                            opening_soundCmd(SND_SONG_VOL_FROM_INTPL, TITLE_MUSIC, TITLE_MUSIC_FADE_IN, 0, SND_VOL_MAX);
                        }
                    }
                    if (g_movieLastFrame >= g_mbgFrame) {
                        g_movieFlags &= ~(MOVIE_NO_SCENES | MOVIE_NO_FADE | MOVIE_NO_OT);
                        if (g_gameState->gameData->drawBuf == 0) {
                            g_gameState->dispEnv[g_gameState->gameData->drawBuf].disp.x = 0x1E0;
                        }
                        printf("Fr: %d\n", g_movieLastFrame);
                    } else {
                        g_movieFlagQueue[1][0] = MOVIE_NO_SCENES | MOVIE_NO_FADE | MOVIE_NO_OT;
                    }
                    g_movieFlags |= MOVIE_ENDED;
                }
                if (!(g_movieFlags & MOVIE_MUSIC) && g_mbgFrame > 0) {
                    opening_soundCmd(SND_MUSIC_PLAY, TITLE_MUSIC, 0, 0, 0);
                    g_movieFlags |= MOVIE_MUSIC;
                }
#if VERSION_JP /* (JP: Start or Circle, the confirm button, until the movie's end too) */
                if (!(g_movieFlags & MOVIE_SKIPPING) && (g_padPortPressed[0] & (PAD_START | PAD_CONFIRM))) {
#else
                if (!(g_movieFlags & MOVIE_SKIPPING) && (g_padPortPressed[0] & (PAD_START | PAD_CROSS)) && g_mbgFrame < end) {
#endif
                    g_movieSkipped = 1;
                    mbg_setRgb24(0);
                    g_movieFlagQueue[1][g_gameState->gameData->drawBuf != 0 ? 1 : 2] = 2;
                    timer = 6;
                    game_startFade(FADE_FLAT, FADE_SUB, 0, FADE_COLOR_NONE);
                    game_startFade(FADE_FLAT, FADE_SUB, timer, FADE_COLOR_FULL);
                    g_padPortMask[0] = -1;
                    g_movieFlags |= MOVIE_SKIPPING;
                }
                g_movieLastFrame = g_mbgFrame;
                if (!(g_movieFlags & MOVIE_NO_FADE) && timer != -1) {
                    timer--;
                }
#if VERSION_JP
                } while (0);
#endif
            }
            break;
        case MOVIE_ST_END:
            if ((g_movieFlags & MOVIE_DONE) && cd_getState() == 0) {
                g_gameState->vsyncMode = 0;
                g_gameState->dispEnv[0].disp.x = 0x140;
                timer = TITLE_IDLE_FRAMES;
                g_gameState->dispEnv[1].disp.x = 0;
                g_padPortMask[0] = 0;
                scene_setFadeScreen(g_movieSkipped);
                scene_set(SCENE_TITLE);
                g_movieState = MOVIE_ST_TITLE;
            }
            break;
        case MOVIE_ST_TITLE:
            if (!(g_movieFlags & MOVIE_IDLE_FADE) && (u8)scene_isTitleIdle() && timer < TITLE_IDLE_FADE + 1) {
                game_startFade(FADE_FLAT, FADE_SUB, 0, FADE_COLOR_NONE);
                game_startFade(FADE_FLAT, FADE_SUB, TITLE_IDLE_FADE, FADE_COLOR_FULL);
                g_movieFlags |= MOVIE_IDLE_FADE;
            }
            if (timer == 0 && g_movieState != MOVIE_ST_STARTED) {
                g_movieState = MOVIE_ST_TIMEOUT;
            }
            if ((g_movieFlags & MOVIE_IDLE_FADE) || (u8)scene_isTitleIdle()) {
                timer--;
            }
            break;
        }
        if (!(g_movieFlags & MOVIE_NO_SCENES)) {
            scene_update();
            if (scene_get() == SCENE_END) {
                g_movieState = MOVIE_ST_STARTED;
            }
            menu_update();
            game_updateWindows();
        }
        if (!(g_movieFlags & MOVIE_NO_FADE)) {
            game_updateFade();
        }
        opening_movieSwap();
    } while ((u32)g_movieState < MOVIE_ST_TIMEOUT);
    return g_movieState == MOVIE_ST_STARTED;
}

s32 opening_movieInit(void) {
    FileEntry *file;
    s32 h;
    s32 i, j;

    while (cdRead_update(g_gameState->gameData->cdRead) != 0) {
    }
    file = file_find(DIR_OVERLAYS, OVL_MOVIE);
    cdRead_init(g_gameState->gameData->cdRead, file->sector, (file->link - file->sector) << 11, g_loadAreaEnd + LOAD_MOVIE_OVL, 0, LOAD_MOVIE_OVL_SIZE, NULL);
    while (cdRead_update(g_gameState->gameData->cdRead) != 0) {
    }
    EnterCriticalSection();
    FlushCache();
    ExitCriticalSection();
    if (g_gameState->disc != DISC_NONE && (g_gameState->disc & DISC_1)) {
        h = cd_findFile(g_mbgMovieLists[1].movies[0].path);
        cd_seekStreamAsync(h);
        while (cd_getState() != 0) {
        }
        mbg_streamSetBaseSector(h);
    }
    game_startFade(FADE_FLAT, FADE_SUB, 0, FADE_COLOR_FULL);
    g_movieState = MOVIE_ST_START;
    g_movieFlags = 0;
    for (i = 1; i >= 0; i--) {
        for (j = 3; j >= 0; j--) {
            g_movieFlagQueue[i][j] = 0;
        }
    }
    g_movieFrame = 0;
    scene_setFadeScreen(0);
    scene_set(SCENE_TITLE);
    g_padPortMask[0] = 0;
    return 0;
}

void opening_movieClearOt(void) {
    GameData *ctx = g_gameState->gameData;
    ClearOTagR(ctx->ot[ctx->drawBuf], OT_LEN);
}

void opening_movieSwap(void) {
    s32 i, j;
    GameData *gd;

    DrawSync(0);
    if (mbg_getStatus() & MBG_STATUS_PLAYING) {
        if (g_mbgFrame != 0 && g_mbgFrame == g_mbgFrame / 50 * 50) {
            g_gameState->vsyncMode = 3;
        } else {
            g_gameState->vsyncMode = 4;
        }
    } else {
        g_gameState->vsyncMode = 0;
    }
    VSync(g_gameState->vsyncMode);
    ResetGraph(1);
    PutDispEnv(&g_gameState->dispEnv[g_gameState->gameData->drawBuf]);
    if (g_movieFlags & MOVIE_NO_OT) {
        PutDrawEnv(&g_gameState->drawEnv[g_gameState->gameData->drawBuf]);
    } else {
        gd = g_gameState->gameData;
        DrawOTagEnv(gd->ot[gd->drawBuf] + OT_LAST, &g_gameState->drawEnv[gd->drawBuf]);
    }
    g_gameState->gameData->drawBuf ^= 1;
    gfx_setBuffer(g_gameState->gameData->drawBuf);
    g_movieFlags |= g_movieFlagQueue[0][0];
    g_movieFlags &= ~g_movieFlagQueue[1][0];
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 3; j++) {
            g_movieFlagQueue[i][j] = g_movieFlagQueue[i][j + 1];
        }
        g_movieFlagQueue[i][3] = 0;
    }
    g_movieFrame++;
}

void opening_movieOnEnd(void) {
    mbg_shutdown();
    cd_cancel();
    g_movieFlags |= MOVIE_DONE;
    g_movieState = MOVIE_ST_END;
}
