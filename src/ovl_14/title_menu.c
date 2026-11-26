#include "ovl_14.h"

void opening_titleInit(void) {
    g_titleMenu.cursor = TITLE_CONTINUE;
    opening_titleLoadImages();
}

void opening_titleEnter(void) {
    s32 i;

    menu_initForMode();
    pad_setStickAsDpad(1);
    g_titleMenu.decided = 0;
    g_titleMenu.unk0 = 1;
    g_titleMenu.cardPolling = 0;
    g_titleMenu.cardPort = 0;
    g_titleMenu.shown = 0;
    g_titleMenu.fadingIn = 0;
    g_titleMenu.fadeFrames = 0;
    g_titleMenu.unk10 = 0;
    for (i = 0; i < 2; i++) {
        g_titleMenu.cardIn[i] = 0;
    }
    opening_titleOpenCardEvents();
    opening_titleStartFadeIn();
}

void opening_titleRefresh(void) {
    opening_titleStartFadeIn();
}

void opening_titleUpdate(void) {
    pad_updateRepeat(0);
    if (g_titleMenu.decided == 0) {
        opening_titleInput();
        opening_titleDraw();
        opening_titleTick();
    } else {
        opening_titleConfirm();
    }
}

void opening_titleLeave(void) {
    pad_setStickAsDpad(0);
    opening_titleCloseCardEvents();
    if (g_titleMenu.cursor == TITLE_CONTINUE) {
        menu_open(MENU_SAVE, 1);
    }
}

void opening_titleInput(void) {
    if (fade_isBusy() == 0) {
        if (g_titleMenu.shown != 0 && g_titleMenu.fadingIn == 0) {
            if (g_padRepeat & PAD_UP) {
                snd_playSe(SE_CURSOR);
                g_titleMenu.cursor = g_titleMenu.cursor != 0 ? g_titleMenu.cursor - 1 : TITLE_CONTINUE;
            } else if (g_padRepeat & PAD_DOWN) {
                snd_playSe(SE_CURSOR);
                g_titleMenu.cursor = g_titleMenu.cursor == 0 ? g_titleMenu.cursor + 1 : 0;
            } else if (g_padRepeat & (PAD_START | BTN_CONFIRM)) {
                opening_titleDecide();
            }
        }
    }
}

void opening_titleDraw(void) {
    opening_titleOnDraw();
    opening_titleDrawBackground();
    opening_titleDrawChoices();
    opening_titleDrawCursor();
}

void opening_titleTick(void) {
    opening_titlePollCard();
    opening_titleStepFadeIn();
}

void opening_titleLoadImages(void) {
    FileEntry *file;

    file = file_find(DIR_COMMON, FILE_TITLE_IMAGES);
    cd_readSync(g_gameState->imgSector + file->sector, (file->link - file->sector) << 11, TITLE_PACK_BUF, file->sector);
    opening_titleLoadTims((s32 *)TITLE_PACK_BUF);
}

void opening_titleLoadTims(s32 *pack) {
    RECT *clut;
    RECT *img;
    TmTimLike *tim;
    s32 i;
    s32 count;
    u32 mode;
    s32 sh;
    s32 u;
    s32 tp;
    s32 yb;
    s32 xb;
    s32 y2;
    s32 *ofs;

    count = pack[0];
    ofs = pack + 1;
    for (i = 0; i < count; i++) {
        tim = (TmTimLike *)((u8 *)pack + ofs[i]);
        file_loadTim((s32)tim);
        file_getTimRects(tim, &clut, &img);
        u = img->x & 0x3F;
        mode = tim->flags & 3;
        sh = 2 - mode;
        g_titleMenu.images[i].uvClut.s.u = u << sh;
        g_titleMenu.images[i].uvClut.s.v = img->y;
        g_titleMenu.images[i].w = img->w << sh;
        g_titleMenu.images[i].h = img->h;
        tp = mode << 7;
        yb = (s16)((s16)(img->y & 0x100) >> 4);
        xb = (img->x & 0x3FF) >> 6;
        y2 = (s16)(img->y & 0x200) << 2;
        g_titleMenu.images[i].tpage = ((i == TITLE_IMG_10) ? (tp | (yb | TPAGE_ABR_ADD)) : (tp | yb)) | xb | y2;
        if (mode < 2) {
            g_titleMenu.images[i].uvClut.s.clut = (clut->y << 6) | ((clut->x >> 4) & 0x3F);
        } else {
            g_titleMenu.images[i].uvClut.s.clut = 0;
        }
        DrawSync(0);
    }
}

void opening_titleDecide(void) {
    if (g_titleMenu.cursor == TITLE_CONTINUE && opening_titleHasCard() == 0) {
        snd_playSe(SE_BUZZER);
        return;
    }
    snd_playSe(g_titleMenu.cursor == TITLE_NEW_GAME ? SE_GAME_START : SE_CURSOR);
    fade_out(0x10);
    fade_setOnDone(opening_titleOnFadeOut);
}

void opening_titleOnDraw(void) {
}

void opening_titleDrawBackground(void) {
    s32 i;

    for (i = 0; i < TITLE_BG_STRIPS; i++) {
        ui_drawSpriteDef(i << 5, 0, 10, &g_titleMenu.images[i], 0);
    }
    ui_drawSpriteDef(g_titleImage10Pos.x, g_titleImage10Pos.y, 5, &g_titleMenu.images[TITLE_IMG_10], 1);
    if (g_titleMenu.shown != 0) {
        if (g_titleMenu.fadingIn == 0) {
            ui_drawSpriteDef(g_titleImage13Pos.x, g_titleImage13Pos.y, 5, &g_titleMenu.images[TITLE_IMG_13], 0);
        } else {
            opening_titleDrawFading(g_titleImage13Pos.x, g_titleImage13Pos.y, 5, &g_titleMenu.images[TITLE_IMG_13], 0);
        }
    }
}

void opening_titleDrawChoices(void) {
    if (g_titleMenu.shown != 0) {
        if (g_titleMenu.fadingIn == 0) {
            ui_drawSpriteDef(g_titleNewGamePos.x, g_titleNewGamePos.y, 5, &g_titleMenu.images[TITLE_IMG_NEW_GAME], 0);
            ui_drawSpriteDef(g_titleContinuePos.x, g_titleContinuePos.y, 5, &g_titleMenu.images[TITLE_IMG_CONTINUE], opening_titleHasCard() == 0);
        } else {
            opening_titleDrawFading(g_titleNewGamePos.x, g_titleNewGamePos.y, 5, &g_titleMenu.images[TITLE_IMG_NEW_GAME], 0);
            opening_titleDrawFading(g_titleContinuePos.x, g_titleContinuePos.y, 5, &g_titleMenu.images[TITLE_IMG_CONTINUE], opening_titleHasCard() == 0);
        }
    }
}

void opening_titleDrawCursor(void) {
    if (fade_isBusy() == 0 && g_titleMenu.shown != 0 && g_titleMenu.fadingIn == 0) {
        g_menuHelp.x = g_titleCursorPos[g_titleMenu.cursor].x - 0x1A;
        g_menuHelp.y = g_titleCursorPos[g_titleMenu.cursor].y + 3;
        g_menuHelp.otz = 3;
        help_drawCursor(&g_menuHelp);
    }
}

void opening_titleStepFadeIn(void) {
    if (++g_titleMenu.fadeFrames > TITLE_FADE_FRAMES) {
        g_titleMenu.fadeFrames = 0;
        g_titleMenu.fadingIn = 0;
    }
}

void opening_titleOpenCardEvents(void) {
    s32 i;
    s32 h;

    EnterCriticalSection();
    for (i = 0; i < (s32)ARRAY_COUNT(g_titleMenu.cardEvents); i++) {
        h = OpenEvent(SwCARD, g_titleCardEvents[i], EvMdNOINTR, 0);
        g_titleMenu.cardEvents[i] = h;
        EnableEvent(h);
    }
    ExitCriticalSection();
}

void opening_titleCloseCardEvents(void) {
    s32 i;

    EnterCriticalSection();
    for (i = 0; i < (s32)ARRAY_COUNT(g_titleMenu.cardEvents); i++) {
        DisableEvent(g_titleMenu.cardEvents[i]);
        CloseEvent(g_titleMenu.cardEvents[i]);
    }
    ExitCriticalSection();
}

void opening_titlePollCard(void) {
    s32 event;

    if (g_titleMenu.cardPolling == 0) {
        opening_titleStartCardInfo();
        g_titleMenu.cardPolling = 1;
    }
    event = opening_titleTestCardEvents();
    if (event != -1) {
        g_titleMenu.cardIn[g_titleMenu.cardPort] = (event == 0 || event == 3) ? 1 : 0;
        g_titleMenu.cardPolling = 0;
        g_titleMenu.cardPort ^= 1;
    }
}

u8 opening_titleHasCard(void) {
    s32 i;
    u8 any = 0;

    for (i = 0; i < 2; i++) {
        any |= g_titleMenu.cardIn[i];
    }
    return any;
}

void opening_titleStartCardInfo(void) {
    s32 i;

    for (i = 0; i < (s32)ARRAY_COUNT(g_titleMenu.cardEvents); i++) {
        TestEvent(g_titleMenu.cardEvents[i]);
    }
    _card_wait(0);
    _card_wait(1);
    _card_info(g_titleMenu.cardPort << 4);
}

s32 opening_titleTestCardEvents(void) {
    s32 i;
    s32 event = -1;

    for (i = 0; i < (s32)ARRAY_COUNT(g_titleMenu.cardEvents); i++) {
        if (TestEvent(g_titleMenu.cardEvents[i]) == 1) {
            event = i;
            break;
        }
    }
    return event;
}

void opening_titleOnFadeOut(void) {
    g_titleMenu.decided = 1;
}

s32 opening_titleGetCursor(void) {
    return g_titleMenu.cursor;
}

void opening_titleStartFadeIn(void) {
    if (scene_getFadeScreen() == 0) {
        g_titleMenu.shown = 1;
        g_titleMenu.fadingIn = 1;
        g_titleMenu.fadeFrames = 0;
    } else {
        g_titleMenu.shown = 1;
        g_titleMenu.fadingIn = 0;
        g_titleMenu.fadeFrames = 0;
        fade_in(0x20);
    }
}

void opening_titleDrawFading(s32 x, s32 y, s32 z, TitleImage *image, s32 unused) {
    SprtWords *sprt;
    s32 level = g_titleMenu.fadeFrames;

    setlen(g_primPtr, PRIM_LEN(SPRT));
    sprt = (SprtWords *)g_primPtr;
    sprt->rgbc = (level << 1) | (level << 9) | (level << 17) | GPU_CODE(GPU_SPRT | GPU_ABE);
    sprt->xy = x | (y << 16);
    sprt->uvclut = image->uvClut.w;
    sprt->wh = image->w | (image->h << 16);
    g_primPtr = (u8 *)(sprt + 1);
    addPrim(&g_ot[z], sprt);
    SetDrawTPage(g_primPtr, 1, 1, image->tpage | TPAGE_ABR_ADD);
    addPrim(&g_ot[z], g_primPtr);
    g_primPtr += sizeof(SprtWords); /* sic: the DR_TPAGE is only 8 bytes */
}

void opening_titleConfirm(void) {
    s32 discNeeded;

    switch (g_titleMenu.cursor) {
    case TITLE_NEW_GAME:
        g_gameState->disc = DISC_1;
        discNeeded = scene_checkDisc();
        if (discNeeded != DISC_NONE) {
            menu_open(MENU_DISC, MENU_DISC_ARG(discNeeded, DISC_NO_LOCATION));
            scene_set(SCENE_DISC);
        } else {
            scene_set(SCENE_START);
        }
        break;
    case TITLE_CONTINUE:
        scene_set(SCENE_LOAD);
        menu_open(MENU_SAVE, 1);
        break;
    }
}
