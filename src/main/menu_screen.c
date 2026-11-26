#include "ff9.h"

void menuScreen_init(void) {
    MenuScreenDef *defs;

#if VERSION_JP
    /* (JP: no path printf) */
#elif VERSION_PAL
    printf("path=%s\n", "f:/code/dms/" PAL_LOC_DIR "/ff9db.h");
#else
    printf("path=%s\n", "f:/code/dms/loc_us/ff9db.h");
#endif
    g_menuScreen.screen = 0;
    g_menuScreen.active = 1;
    g_menuScreen.slideIn = 1;
    g_menuScreen.frame = 0;
    g_menuScreen.savedOtz = fade_getOtz();
    g_menuScreen.member = party_getFirstMember();
    g_menuScreenSwitch.cmdRect = g_menuCmdRectInit;
    g_menuScreenSwitch.titleScroll = 0;
    g_menuScreenSwitch.busy = 0;
    g_menuScreenSwitch.loadedOverlay = 0xFF;
    g_menuScreenSwitch.titleResizing = 0;
    g_menuScreenSwitch.overlayLoading = 0;
    g_menuScreenSwitch.switching = 0;
    g_menuScreenSwitch.fadingOut = 0;
    g_menuScreenSwitch.screens = g_gameState->mode != GS_MODE_WORLD ? g_menuScreensField : g_menuScreensWorld;
    defs = g_menuScreenSwitch.screens;
    defs[g_menuScreenCur].init();
}

void menuScreen_drawCommands(void) {
    u8 all = 0;
    RECT *rect = &g_menuScreenSwitch.cmdRect;
    s32 sel;
    s32 i;
    s32 y;

    if (g_menuScreenCur == 0 || (g_menuScreenSwitch.busy != 0 && (*(u32 *)&g_menuScreenSwitch & MENU_SWITCH_TITLE_MOVING))) {
        all = 1;
    }
    win_setClip(NULL, 2, WIN_STYLE_BEVEL);
    if (g_menuScreenSwitch.target != 0) {
        sel = g_menuScreenSwitch.target - 1;
    } else {
        sel = g_menuScreenCur - 1;
    }
    for (i = 0; i < 7; i++) {
        y = i * 15 + 6;
        if (all || i == sel) {
            text_drawBlock(rect->x + 10, rect->y + y + g_menuScreenSwitch.titleScroll, 2,
                          (u8 *)text_getFrom(g_menuScreenStrings, i), TEXT_PAL_WHITE);
        }
    }
    win_setClip(rect, 2, WIN_STYLE_BEVEL);
    win_drawBox(rect, 2, WIN_STYLE_BEVEL);
    win_drawShadow(rect, 2, WIN_STYLE_BEVEL);
}

void menuScreen_updateOpen(void) {
    if (g_menuScreenSwitch.busy != 0) {
        if (g_menuScreenSwitch.overlayRetry != 0) {
            menuScreen_requestOverlay();
        }
        if (g_menuScreenSwitch.titleResizing != 0) {
            menuScreen_stepTitleResize();
        }
        if (g_menuScreenSwitch.titleScrolling != 0) {
            menuScreen_stepTitleScroll();
        }
        if (g_menuScreenSwitch.switching == 0 && g_menuScreenSwitch.overlayRetry == 0 && *(u16 *)&g_menuScreenSwitch.overlayLoading == 0 &&
            !(*(u32 *)&g_menuScreenSwitch & MENU_SWITCH_TITLE_MOVING)) {
            g_menuScreenSwitch.busy = 0;
            g_menuScreen.frame = 0;
            g_menuScreen.screen = g_menuScreenSwitch.target;
            fade_inDefault();
            DrawSync(0);
            EnterCriticalSection();
            FlushCache();
            ExitCriticalSection();
            g_menuScreenSwitch.screens[g_menuScreen.screen].init();
        }
    }
}

void menuScreen_stepTitleScroll(void) {
    g_menuScreenSwitch.titleScroll += g_menuScreenSwitch.titleScrollStep;
    if (g_menuScreenSwitch.titleScrollStep >= 0) {
        if (g_menuScreenSwitch.titleScroll >= g_menuScreenSwitch.titleScrollEnd) {
            g_menuScreenSwitch.titleScroll = g_menuScreenSwitch.titleScrollEnd;
            g_menuScreenSwitch.titleScrolling = 0;
            g_menuScreenSwitch.titleScrollFrame = 0;
        }
    } else if (g_menuScreenSwitch.titleScrollEnd >= g_menuScreenSwitch.titleScroll) {
        g_menuScreenSwitch.titleScroll = g_menuScreenSwitch.titleScrollEnd;
        g_menuScreenSwitch.titleScrolling = 0;
        g_menuScreenSwitch.titleScrollFrame = 0;
    }
    g_menuScreenSwitch.titleScrollFrame++;
}

void menuScreen_update(void) {
    void (*fn)(void);
    MenuScreenDef *defs;
    menuScreen_drawCommands();
    menuScreen_updateOpen();
    defs = g_menuScreenSwitch.screens;
    fn = defs[g_menuScreen.screen].update;
    if (fn != NULL) {
        fn();
    }
    g_menuScreen.frame++;
}

void menuScreen_exit(void) {
    help_setCallback(0);
    g_menuScreen.active = 0;
}

void menuScreen_open(s32 screen) {
    s32 prev = g_menuScreenCur;

    if (g_menuScreenSwitch.screens[screen].update != 0) {
        g_menuScreenSwitch.target = screen;
        g_menuScreenSwitch.busy = 1;
        g_menuScreenSwitch.titleResizing = 1;
        g_menuScreenSwitch.fadingOut = 1;
        g_menuScreenSwitch.overlayRetry = 0;
        g_menuScreenSwitch.overlayLoading = 0;
        g_menuScreenSwitch.switching = 0;
        menuScreen_startTitleAnim();
        menuScreen_requestOverlay();
        g_menuScreenSwitch.onFaded = g_menuScreenSwitch.screens[prev].exit;
        fade_outDefault();
        fade_setOtz(3);
        fade_setOnDone(menuScreen_onOpenFaded);
    }
}

void menuScreen_switch(u8 screen) {
    g_menuScreenSwitch.busy = 1;
    g_menuScreenSwitch.switching = 1;
    g_menuScreenSwitch.target = screen;
    menuScreen_startTitleAnim();
    fade_out(0xC);
    fade_setOnDone(menuScreen_onSwitchFaded);
}

u8 menuScreen_getCurrent(void) {
    return g_menuScreenCur;
}

void menuScreen_close(void) {
    help_setCallback(NULL);
    fade_setOtz(g_menuScreen.savedOtz);
    menu_close();
}

u8 menuScreen_needsMember(s32 i) {
    return g_menuScreenSwitch.screens[i].needsMember;
}

s32 menuScreen_getCommandHelp(s32 cmd) {
    return text_getFrom(g_menuScreenStrings, cmd + 9);
}

void menuScreen_stepTitleResize(void) {
    if (g_menuScreenSwitch.target == 0) {
        g_menuScreenSwitch.cmdRect.h += 8;
        if (g_menuScreenSwitch.cmdRect.h >= 0x74) {
            g_menuScreenSwitch.cmdRect.h = 0x74;
            g_menuScreenSwitch.titleResizing = 0;
        }
    } else {
        g_menuScreenSwitch.cmdRect.h -= 8;
        if (g_menuScreenSwitch.cmdRect.h < 0x1B) {
            g_menuScreenSwitch.cmdRect.h = 0x1A;
            g_menuScreenSwitch.titleResizing = 0;
        }
    }
}

void menuScreen_startTitleAnim(void) {
    s32 endScroll;
    s32 dist;
    s32 step;
    s32 targetScreen = g_menuScreenSwitch.target;
    if (targetScreen != 0) {
        endScroll = (1 - targetScreen) * 15;
    } else {
        endScroll = 0;
    }
    dist = endScroll - g_menuScreenSwitch.titleScroll;
    if (dist >= 0) {
        step = (dist + 11) / 12;
    } else {
        step = (dist - 11) / 12;
    }
    g_menuScreenSwitch.titleScrollStep = step;
    g_menuScreenSwitch.titleScrollEnd = endScroll;
    g_menuScreenSwitch.titleScrollFrame = 0;
    g_menuScreenSwitch.titleScrolling = 1;
}

void menuScreen_requestOverlay(void) {
    if (g_menuScreenSwitch.target != 0) {
        menuScreen_loadOverlay();
    }
}

void menuScreen_loadOverlay(void) {
    s32 id = g_menuScreenOvl[g_menuScreenSwitch.target];
    FileEntry *file;

    if (id != 0xFF && id != g_menuScreenSwitch.loadedOverlay) {
        g_menuScreenSwitch.overlayRetry = 1;
        g_menuScreenSwitch.loadedOverlay = id;
        file = file_find(DIR_OVERLAYS, id);
        if (cd_readAsync(g_gameState->imgSector + file->sector, (file->link - file->sector) << 11, RAM_SUB_OVL(void *), menuScreen_onOverlayRead)) {
            g_menuScreenSwitch.overlayLoading = 1;
            g_menuScreenSwitch.overlayRetry = 0;
        }
    }
}

void menuScreen_onOpenFaded(void) {
    g_menuScreenSwitch.fadingOut = 0;
    if (g_menuScreenSwitch.onFaded != NULL) {
        g_menuScreenSwitch.onFaded();
    }
}

void menuScreen_onSwitchFaded(void) {
    g_menuScreenSwitch.screens[g_menuScreen.screen].exit();
    g_menuScreenSwitch.busy = 0;
    g_menuScreen.screen = g_menuScreenSwitch.target;
    g_menuScreenSwitch.screens[g_menuScreen.screen].init();
    if (g_gameState->mode != GS_MODE_WORLD) {
        menuMainField_setCursor(g_menuScreen.screen - 1);
    } else {
        menuMainWorld_setCursor(g_menuScreen.screen - 1);
    }
    fade_in(12);
    fade_setOnDone(NULL);
}

void menuScreen_onOverlayRead(u8 *result) {
    if (*result == 0) {
        g_menuScreenSwitch.overlayLoading = 0;
    }
}

INCLUDE_RODATA("asm/us/main/nonmatchings/menu_screen", g_menuScreenStrings);
