#include "ff9.h"

void evt_setNextLocation(s32 sceneId) {
    game_setNextScene(sceneId);
}

void evt_setNextBattle(u16 sceneId) {
    game_setNextScene(sceneId);
}

void evt_setCardOpponent(opponent)
    s16 opponent;
{
    g_gameState->gameData->cardOpponent = opponent;
}

s32 evt_createModel(EvtObject *obj) {
    return g_gameState->gameData->modelHook(obj->modelId | DB_MODEL, obj);
}

s32 evt_getAnimFrameCount(unused, animId)
    s32 unused;
    u16 animId;
{
    return ((u16 *)PSX_NULLABLE(db_lookupRegistered(DB_GET_ADDR, animId | DB_ANIM, 0)))[1];
}

s32 evt_updateActorWalkmesh(EvtObject *obj) {
    if (g_gameState->mode == GS_MODE_WORLD) {
        goto ret0;
    }
    if (obj->kind != EVT_KIND_ACTOR) {
        return 0;
    }
    if (obj->modelId == EVT_MODEL_NONE) {
    ret0:
        return 0;
    }
    return bgi_updateActor(obj->modelSlot);
}

void mbg_resetState(void) {
    g_mbgState = 0;
}
