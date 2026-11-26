#include "ff9.h"

void game_initData(void) {
    GameData *gd;

    g_allocTop = g_gameState->allocTop;
    game_allocData();
    gd = g_gameState->gameData;
    game_resetData();
    PutDispEnv(&g_gameState->dispEnv[gd->drawBuf]);
    preload_init();
    game_loadCommonDb();
    game_loadCommonAkao();
    game_loadCommonImages();
    gd->allocTop = g_allocTop;
}

void game_quitData(void) {
    game_unloadCommonDb();
}

void game_allocData(void) {
    GameData *gd;
    u8 *buf;
    s32 i;
    s32 w;

    g_gameState->gameData = (GameData *)g_allocTop;
    gd = g_gameState->gameData;
    buf = (u8 *)(gd + 1);
    for (i = 0; i < 2; i++) {
        gd->ot[i] = (u32 *)(buf + 0x20);
        buf += 0x4040;
    }
    gd->chrModels = (void *)(buf + 0x558);
    gd->chrModelObjs = (void *)buf;
    gd->packetBuf = (s32)(buf + 0x60C);
#if VERSION_JP
    g_allocTop = gd->packetBuf + 0x6000; /* (JP: two 0x3000-byte packet buffers, game_initGfx) */
#else
    g_allocTop = gd->packetBuf + 0x8000;
#endif
    gd->preloadQueue = (void *)g_allocTop;
    g_allocTop += 0x120;
    gd->musicSeq = (void *)g_allocTop;
    w = g_allocTop + 0x6800;
    gd->musicSeq2 = w;
    gd->sfxSlotBuf[0] = (void *)(w + 0x2000);
    gd->sfxSlotBuf[1] = (void *)(w + 0x2800);
    g_allocTop = w + 0x3000;
}

void game_resetData(void) {
    GameData *gd = g_gameState->gameData;
    s32 i;

    gd->projDist = 0x200;
    gd->viewMatrix.m[0][0] = gd->viewMatrix.m[1][1] = gd->viewMatrix.m[2][2] = ONE;
    gd->fieldAreaId = 1;
    gd->battleId = 0x235;
    gd->enemyGroup = -1;
    gd->worldId = 0x2331;
    gd->worldAreaId = 0x44;
    gd->flags = 0;
    gd->allocTop = 0;
    gd->drawBuf = 0;
    gd->unk9 = 0;
    gd->npcCount = 0;
    gd->npcModelSlots = 0;
    gd->viewMatrix.t[0] = gd->viewMatrix.t[1] = gd->viewMatrix.t[2] = 0;
    gd->viewMatrix.m[0][1] = gd->viewMatrix.m[0][2] = gd->viewMatrix.m[1][0] = gd->viewMatrix.m[1][2] = gd->viewMatrix.m[2][0] =
        gd->viewMatrix.m[2][1] = 0;
    gd->fieldId = 0;
    gd->font = NULL;
    gd->kanjiFont = NULL;
    gd->locationName = NULL;
    gd->debugLocationName = NULL;
    gd->chocograph = 0;
    gd->soundLoadState = SND_LOAD_IDLE;
    gd->musicFadeStart = 0;
    gd->soundLoadBank = 0xFFFF;
    for (i = 1; i >= 0; i--) {
        gd->musicId[i] = MUSIC_NONE;
        gd->musicBank[i] = 0xFFFF;
        gd->musicHandle[i] = 0;
        gd->musicVolume[i] = SND_VOL_MAX;
    }
    gd->musicFadeFrames = 0x1E;
    gd->savedMusicId = MUSIC_NONE;
    gd->savedMusicBank = 0xFFFF;
    gd->savedMusicField = 0xFFFF;
    gd->savedMusicVolume = 0;
    gd->musicFileSector = -1;
    gd->musicFileSectors = 0xFFFF;
    gd->savedMusicFileSector = -1;
    gd->savedMusicFileSectors = 0xFFFF;
    for (i = 1; i >= 0; i--) {
        gd->sfxSlotId[i] = SE_NONE;
        (&gd->worldBankReq)[i] = 0xFFFF;
        gd->sfxSlotVolume[i] = SND_VOL_MAX;
        gd->sfxSlotPan[i] = SND_PAN_CENTER;
        gd->sfxSlotSuspendField[i] = 0xFFFF;
    }
    gd->modelHook = NULL;
    gd->soundHook = NULL;
    for (i = CHR_COUNT - 1; i >= 0; i--) {
        game_clearModelSlot(&gd->chrModels[i]);
        gd->chrModels[i].model = (struct BtlModel *)&gd->chrModelObjs[i];
    }
    gd->npcModelObjs = NULL;
    gd->npcModels = NULL;
    gd->commonDb = NULL;
    for (i = 1; i >= 0; i--) {
        gd->returnSector[i] = -1;
        gd->returnSectors[i] = -1;
        gd->sceneSector[i] = -1;
        gd->sceneSectors[i] = -1;
    }
    gd->depTable = (struct FileTable *)-1;
    gd->soundLoadDest = 0;
    gd->soundLoadChunk = 0;
    gd->soundBankSize = 0;
    memset(&gd->worldCamera, 0, 0x28);
    gd->cardOpponent = 0;
    gd->preloadRequest = NULL;
    gd->ctx.ovl65 = NULL;
    for (i = 0; i >= 0; i--) {
        gd->unk849[i] = 0;
    }
    for (i = 7; i >= 0; i--) {
        gd->unk8CC[i] = 0;
    }
}

s32 game_loadCommonAkao(void) {
    s32 addr = (s32)db_lookupRegistered(DB_GET_ADDR, DB_SOUND_BANK | SND_BANK_COMMON, 0);
    s32 size = (s32)db_lookupRegistered(DB_GET_SIZE, DB_SOUND_BANK | SND_BANK_COMMON, 0);

    akao_beginBankUpload();
    akao_uploadBank(addr, size, 1);
    return 0;
}

#if VERSION_JP /* (JP: the TIMs one by one, the last of US's eight (0x2716) left out) */
#define LOAD_COMMON_TIM(id)                                                                                            \
    if ((addr = (s32)db_lookupRegistered(DB_GET_ADDR, (id) | DB_TIM, 0)) != 0) {                                      \
        file_loadTim(addr);                                                                                            \
        DrawSync(0);                                                                                                   \
    }
s32 game_loadCommonImages(void) {
    GameData *gd = g_gameState->gameData;
    s32 addr;

    gd->font = db_lookupRegistered(DB_GET_ADDR, DB_FONT, 0);
    LOAD_COMMON_TIM(0);
    LOAD_COMMON_TIM(0x2710);
    LOAD_COMMON_TIM(0x2711);
    LOAD_COMMON_TIM(0x2712);
    LOAD_COMMON_TIM(0x2713);
    LOAD_COMMON_TIM(0x2714);
    LOAD_COMMON_TIM(0x2715);
    return 0;
}
#else
s32 game_loadCommonImages(void) {
    GameData *gd = g_gameState->gameData;
    u16 ids[8] = { 0, 0x2710, 0x2711, 0x2712, 0x2713, 0x2714, 0x2715, 0x2716 };
    u32 i;
    s32 addr;

    gd->font = db_lookupRegistered(DB_GET_ADDR, DB_FONT, 0);
    for (i = 0; i < 8; i++) {
        addr = (s32)db_lookupRegistered(DB_GET_ADDR, ids[i] | DB_TIM, 0);
        if (addr != 0) {
            file_loadTim(addr);
            DrawSync(0);
        }
    }
    return 0;
}
#endif

s32 game_loadCommonDb(void) {
    FileEntry *file = file_find(DIR_COMMON, FILE_COMMON_DB);

    cdRead_init(g_gameState->gameData->cdRead, file->sector, (file->link - file->sector) << 11, (void *)g_allocTop, 0,
                  -1, NULL);
    while (cdRead_update(g_gameState->gameData->cdRead)) {
    }
    g_gameState->gameData->commonDb = (void *)g_allocTop;
    db_register((s32)g_gameState->gameData->commonDb, 0);
    g_allocTop = db_lookup((s32)g_gameState->gameData->commonDb, DB_GET_BLOCK, DB_SOUND_BANK, 0);
    return 0;
}

s32 game_unloadCommonDb(void) {
    db_unregister(g_gameState->gameData->commonDb);
    g_gameState->gameData->commonDb = 0;
    return 0;
}

