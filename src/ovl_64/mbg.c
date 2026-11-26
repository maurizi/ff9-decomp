#include "ovl_64.h"

u8 *mbg_readFrame(Ovl64Dec *out) {
    RECT clearRect;
    u8 *data;
    Ovl64RingHdr *hdr;
    Ovl64FrameInfo *info;
    Ovl64Pair *maskData;
    MbgRumble *rumble;
    s32 tries;
    s32 status;
    s8 hi;

    tries = MBG_FRAME_TRIES;
    info = NULL;
    maskData = NULL;
    rumble = NULL;
    status = mbg_streamGetFrame(&data, &hdr, &info, &maskData, &rumble);
    while (status != MBG_FRAME_OK) {
        if (status == MBG_FRAME_END) {
            g_mbgPlayer.ended = 1;
            return NULL;
        }
        if (--tries == 0) {
            return NULL;
        }
        status = mbg_streamGetFrame(&data, &hdr, &info, &maskData, &rumble);
    }
    if (info != NULL) {
        gte_SetGeomOffset((s16)info->ofsX + SCREEN_W / 2, (s16)info->ofsY + SCREEN_H / 2);
        if (g_mbgPlayer.firstFrame != 0) {
            g_mbgGeomOffset.x = (s16)info->ofsX + 0xA0;
            g_mbgGeomOffset.y = (s16)info->ofsY + 0x70;
            g_mbgStartCamera.m00 = info->m00;
            g_mbgStartCamera.m01 = info->m01;
            g_mbgStartCamera.m02 = info->m02;
            g_mbgStartCamera.m10 = info->m10;
            g_mbgStartCamera.m11 = info->m11;
            g_mbgStartCamera.m12 = info->m12;
            g_mbgStartCamera.m20 = info->m20;
            g_mbgStartCamera.m21 = info->m21;
            g_mbgStartCamera.m22 = info->m22;
            g_mbgStartCamera.tx = info->tx;
            g_mbgStartCamera.ty = info->ty;
            g_mbgStartCamera.tz = info->tz;
            g_mbgStartCameraId = info->id;
            g_mbgPlayer.firstFrame = 0;
        } else {
            g_gameState->gameData->viewMatrix.m[0][0] = info->m00;
            g_gameState->gameData->viewMatrix.m[0][1] = info->m01;
            g_gameState->gameData->viewMatrix.m[0][2] = info->m02;
            g_gameState->gameData->viewMatrix.m[1][0] = info->m10;
            g_gameState->gameData->viewMatrix.m[1][1] = info->m11;
            g_gameState->gameData->viewMatrix.m[1][2] = info->m12;
            g_gameState->gameData->viewMatrix.m[2][0] = info->m20;
            g_gameState->gameData->viewMatrix.m[2][1] = info->m21;
            g_gameState->gameData->viewMatrix.m[2][2] = info->m22;
            g_gameState->gameData->viewMatrix.t[0] = info->tx;
            g_gameState->gameData->viewMatrix.t[1] = info->ty;
            g_gameState->gameData->viewMatrix.t[2] = info->tz;
            g_gameState->gameData->projDist = info->id;
        }
    }
    if (rumble != NULL && (!((Ovl64Cfg *)&g_gameState->config)->vibrationOff || g_gameState->mode == GS_MODE_UNUSED_5)) {
        g_padActuator[0].smallMotor = rumble->on;
        g_padActuator[0].largeMotor = rumble->level;
    }
    if (maskData != NULL && maskData->size != 0) {
        bcopy((void *)maskData->data, &g_mbgMaskData[g_gameState->gameData->drawBuf ^ 1], maskData->size);
        g_mbgMaskSize[g_gameState->gameData->drawBuf ^ 1] = maskData->size;
    } else {
        g_mbgMaskSize[g_gameState->gameData->drawBuf ^ 1] = 0;
    }
    if (g_mbgFrame >= g_mbgMovie->lastFrame) {
        g_mbgPlayer.ended = 1;
    }
    if (g_mbgPlayer.width != hdr->width || g_mbgPlayer.height != hdr->height) {
        hi = g_mbgRgb24;
        if (hi) {
            clearRect.x = 0;
            clearRect.y = 0;
            clearRect.w = 2 * MBG_VRAM_W_24;
            clearRect.h = SCREEN_H;
        }
        g_mbgPlayer.width = hdr->width;
        g_mbgPlayer.height = hdr->height;
        if (hi) {
            out->frameRect[0].w = g_mbgPlayer.width * 3 / 2;
            out->frameRect[1].w = g_mbgPlayer.width * 3 / 2;
        } else {
            out->frameRect[0].w = g_mbgPlayer.width;
            out->frameRect[1].w = g_mbgPlayer.width;
        }
        out->frameRect[0].h = g_mbgPlayer.height;
        out->frameRect[1].h = g_mbgPlayer.height;
        out->slice.h = g_mbgPlayer.height;
    }
    return data;
}

void mbg_mdecOutCallback(void) {
    u8 readyArgs[8];
    s32 cur;

    memset(readyArgs, 0, sizeof(readyArgs));
    if (g_mbgStreamDeferred != 0) {
        mbg_streamReadyCallback(2, readyArgs);
        g_mbgStreamDeferred = 0;
    }
    if (g_mbgRgb24 == 0 && g_mbgMaskCursor.size != 0) {
        mbg_applyMask(&g_mbgMaskCursor, g_mbgDecode.mdecOut[g_mbgDecode.outIdx], g_mbgMaskBit);
    }
    cur = g_mbgDecode.outIdx;
    g_mbgLoadRects[g_mbgLoadRectIdx] = g_mbgDecode.slice;
    g_mbgDecode.outIdx ^= 1;
    g_mbgDecode.slice.x += g_mbgDecode.slice.w;
    if (g_mbgDecode.slice.x < g_mbgDecode.frameRect[g_gameState->gameData->drawBuf].x + g_mbgDecode.frameRect[g_gameState->gameData->drawBuf].w) {
        if (DecDCTinSync(1) == 0) {
            g_mbgDecode.frameDone = 1;
            g_mbgDecode.slice.x = g_mbgDecode.frameRect[g_gameState->gameData->drawBuf ^ 1].x;
            g_mbgDecode.slice.y = g_mbgDecode.frameRect[g_gameState->gameData->drawBuf ^ 1].y;
        }
        DecDCTout(g_mbgDecode.mdecOut[g_mbgDecode.outIdx], (g_mbgDecode.slice.w * g_mbgDecode.slice.h) >> 1);
    } else {
        if (DecDCTinSync(1) == 1) {
            DecDCTReset(1);
        }
        g_mbgDecode.frameDone = 1;
        if ((s8)g_mbgPlayer.modeSwitch == MBG_SWITCH_PENDING) {
            if (g_mbgRgb24 == 1 && g_gameState->gameData->drawBuf == 0) {
                g_mbgRgb24 = 0;
                g_mbgPlayer.rgb24 = 0;
                g_mbgDecode.frameRect[0].x = MBG_VRAM_W_16;
                g_mbgDecode.frameRect[0].w = MBG_VRAM_W_16;
                g_mbgDecode.frameRect[1].w = MBG_VRAM_W_16;
                g_mbgDecode.slice.w = MBG_SLICE_W_16;
                if (g_gameState->mode == GS_MODE_FIELD || g_gameState->mode == GS_MODE_UNUSED_5) {
                    g_fieldFlagQueue.mapFlags[1][0] = FLD_MAP_NO_BGI_ANIM | FLD_MAP_NO_WINDOWS;
                    g_fieldFlagQueue.gameFlags[1][0] |= GD_HIDE_SPRITES | GD_HIDE_MODELS;
                }
                g_mbgPlayer.modeSwitch = MBG_SWITCH_RESET_ENV;
            }
            if (g_mbgRgb24 == 0 && g_gameState->gameData->drawBuf == 1) {
                g_mbgPlayer.rgb24 = 1;
                g_mbgDecode.frameRect[0].x = MBG_VRAM_W_24;
                g_mbgDecode.frameRect[0].w = MBG_VRAM_W_24;
                g_mbgDecode.frameRect[1].w = MBG_VRAM_W_24;
                g_mbgDecode.slice.w = MBG_SLICE_W_24;
                g_gameState->gameData->flags |= GD_HIDE_MODELS | GD_HIDE_SPRITES;
                g_mbgRgb24 = 1;
                if (g_gameState->mode == GS_MODE_FIELD || g_gameState->mode == GS_MODE_UNUSED_5) {
                    g_gameState->gameData->ctx.ovl65->flags |= FLD_MAP_NO_WINDOWS | FLD_MAP_NO_BGI_ANIM;
                }
                g_mbgPlayer.modeSwitch = MBG_SWITCH_RESET_ENV;
            }
        }
        if ((s8)g_mbgPlayer.pauseReq != 0) {
            g_mbgPaused = 1;
            g_mbgPlayer.pauseReq = 0;
            mbg_streamSetPaused(1);
            g_padActuator[0].smallMotor = 0;
            g_padActuator[0].largeMotor = 0;
        }
        g_mbgDecode.slice.x = g_mbgDecode.frameRect[g_gameState->gameData->drawBuf ^ 1].x;
        g_mbgDecode.slice.y = g_mbgDecode.frameRect[g_gameState->gameData->drawBuf ^ 1].y;
    }
    LoadImage(&g_mbgLoadRects[g_mbgLoadRectIdx], g_mbgDecode.mdecOut[cur]);
    g_mbgLoadRectIdx = (g_mbgLoadRectIdx + 1) % 4;
}

INCLUDE_RODATA("asm/us/ovl_64/nonmatchings/mbg", s_mbgTestMoviePaths);

s32 MBG_init(s32 mode, u8 **buf) {
    u8 *base;
    s32 off;

    if (g_mbgState != 0) {
        printf("Warning! MBG_init() called when already initialized\n");
        g_mbgState = 0;
    }
    switch (mode) {
    case MBG_INIT_ONE_BUF:
        base = buf[0];
        g_mbgPlayer.mdecIn0 = base;
        off = MBG_MDEC_IN_SIZE;
        g_mbgPlayer.mdecIn1 = base + off;
        off = 2 * MBG_MDEC_IN_SIZE;
        g_mbgPlayer.ringBuf = base + off;
        off = 2 * MBG_MDEC_IN_SIZE + MBG_RING_BUF_SIZE;
        g_mbgPlayer.audioBuf = base + off;
        off = 2 * MBG_MDEC_IN_SIZE + MBG_RING_BUF_SIZE + MBG_AUDIO_BUF_SIZE;
        g_mbgPlayer.mdecOut0 = base + off;
        off = 2 * MBG_MDEC_IN_SIZE + MBG_RING_BUF_SIZE + MBG_AUDIO_BUF_SIZE + MBG_MDEC_OUT_SIZE;
        g_mbgPlayer.mdecOut1 = base + off;
        break;
    case MBG_INIT_TWO_BUFS:
        base = buf[0];
        g_mbgPlayer.mdecIn0 = base;
        off = MBG_MDEC_IN_SIZE;
        g_mbgPlayer.mdecIn1 = base + off;
        off = 2 * MBG_MDEC_IN_SIZE;
        g_mbgPlayer.mdecOut0 = base + off;
        off = 2 * MBG_MDEC_IN_SIZE + MBG_MDEC_OUT_SIZE;
        g_mbgPlayer.mdecOut1 = base + off;
        base = buf[1];
        g_mbgPlayer.ringBuf = base;
        off = MBG_RING_BUF_SIZE;
        g_mbgPlayer.audioBuf = base + off;
        break;
    }
    SetGraphDebug(0);
    g_mbgRgb24 = -1;
    g_mbgState = 1;
    g_mbgFrame = 0;
    g_mbgIsBackground = 0;
    g_mbgPlayer.volumeDelay = MBG_VOLUME_DELAY;
    g_mbgPlayer.volumeFade = MBG_VOLUME_FADE;
    g_mbgPlayer.volume = SND_VOL_MAX;
    g_mbgPlayer.modeSwitch = MBG_SWITCH_NONE;
    g_mbgPlayer.vlcTable = g_mbgVlcTable;
    return 1;

}

static inline s32 func_8019_decode_first(void) {
    s32 tries;
    s32 result;
    u8 *data;
    Ovl64Dec *dec = &g_mbgDecode;

    while (1) {
        tries = MBG_FRAME_TRIES;
        result = -1;
        do {
            data = (u8 *)mbg_readFrame(dec);
            if (data != NULL) {
                goto found;
            }
            if ((s8)g_mbgPlayer.ended == 1) {
                result = -1;
                goto check;
            }
        } while (--tries != 0);
        goto check;
    found:
        g_mbgFrame++;
        dec->inIdx ^= 1;
        if (DecDCTBufSize((u16 *)data) > MBG_MDEC_IN_WORDS) {
            mbg_streamFreeFrame(data);
            result = -1;
        } else {
            mbg_vlcDecode(data, dec->mdecIn[dec->inIdx], g_mbgPlayer.vlcTable);
            if (g_mbgPaused) {
                mbg_streamUngetFrame();
                result = 0;
            } else {
                mbg_streamFreeFrame(data);
                result = 0;
            }
        }
    check:
        if (result != -1) {
            break;
        }
        if ((s8)g_mbgPlayer.ended != 0) {
            return 0;
        }
        mbg_streamGetPos(&g_mbgPlayer.streamPos);
        mbg_streamSeek(&g_mbgPlayer.streamPos);
    }
    return 1;
}

#if VERSION_PAL && !defined(NON_MATCHING) /* (two lui in another order; the C below has the same effect) */
INCLUDE_ASM("asm/us/ovl_64/nonmatchings/mbg", mbg_play);
#else
s32 mbg_play(u32 movie, s32 idx) {
    Ovl64Size sz;
    s32 w;
    s32 file;
    s32 tries;
    s32 result;
    u8 *data;
    void (*cb)(void);
    s32 ok;
    Ovl64State *st;

    if (movie >= (s32)ARRAY_COUNT(g_mbgMovieLists) || idx < 0 || idx >= g_mbgMovieLists[movie].count) {
        return 0;
    }
    g_mbgMovie = &g_mbgMovieLists[movie].entries[idx];
    g_mbgIsBackground = g_mbgMovie->background;
    if (g_mbgRgb24 < 0) {
        mbg_setRgb24(g_mbgMovie->rgb24);
    }
    w = g_mbgMovie->xOffset;
    sz.y = 0;
    sz.x = w;
    if (g_mbgRgb24) {
        g_mbgPlayer.rgb24 = 1;
        g_mbgDecode.frameRect[0].x = w + 0x1E0;
        g_mbgDecode.inIdx = 0;
        g_mbgDecode.outIdx = 0;
        g_mbgDecode.frameRect[0].y = 0;
        g_mbgDecode.frameRect[1].x = w;
        g_mbgDecode.frameRect[1].y = 0;
        g_mbgDecode.slice.w = MBG_SLICE_W_24;
        g_mbgDecode.frameRect[0].w = MBG_VRAM_W_24;
        g_mbgDecode.frameRect[1].w = MBG_VRAM_W_24;
        g_mbgDecode.frameDone = 0;
        g_mbgDecode.mdecIn[0] = (u32 *)g_mbgPlayer.mdecIn0;
        g_mbgDecode.mdecIn[1] = (u32 *)g_mbgPlayer.mdecIn1;
        g_mbgDecode.mdecOut[0] = (u32 *)g_mbgPlayer.mdecOut0;
        g_mbgDecode.mdecOut[1] = (u32 *)g_mbgPlayer.mdecOut1;
    } else {
        g_mbgPlayer.rgb24 = 0;
        g_mbgDecode.frameRect[0].x = w + 0x140;
        g_mbgDecode.inIdx = 0;
        g_mbgDecode.outIdx = 0;
        g_mbgDecode.frameRect[0].y = 0;
        g_mbgDecode.frameRect[1].x = w;
        g_mbgDecode.frameRect[1].y = 0;
        g_mbgDecode.slice.w = MBG_SLICE_W_16;
        g_mbgDecode.frameRect[0].w = MBG_VRAM_W_16;
        g_mbgDecode.frameRect[1].w = MBG_VRAM_W_16;
        g_mbgDecode.frameDone = 0;
        g_mbgDecode.mdecIn[0] = (u32 *)g_mbgPlayer.mdecIn0;
        g_mbgDecode.mdecIn[1] = (u32 *)g_mbgPlayer.mdecIn1;
        g_mbgDecode.mdecOut[0] = (u32 *)g_mbgPlayer.mdecOut0;
        g_mbgDecode.mdecOut[1] = (u32 *)g_mbgPlayer.mdecOut1;
    }
    file = (s32)g_mbgMovie->path;
    cb = mbg_mdecOutCallback;
    DecDCTReset(0);
    DecDCToutCallback(cb);
    mbg_streamSetRing((Ovl64RingHdr *)g_mbgPlayer.ringBuf, MBG_RING_SLOT_SECTORS, MBG_RING_SECTORS);
    mbg_streamSetAudioBuffer((u8 *)g_mbgPlayer.audioBuf, 2, MBG_AUDIO_SECTORS);
    if (mbg_streamReset() != 0) {
        ok = 0;
    } else {
        if (g_gameState->mode == GS_MODE_FIELD || g_gameState->mode == GS_MODE_UNUSED_5) {
            mbg_streamSetBaseSector(((Ovl64Field8E4 *)g_gameState->gameData->ctx.ovl65)->area->scene->movieFile);
        }
        ok = mbg_streamStart(file, g_mbgMovie->startFrame, MBG_NO_LAST_FRAME, NULL, 0) == 0;
    }
    if (!ok) {
        return 0;
    }
    st = &g_mbgPlayer;
    g_mbgMaskCursor.runMasked = 0;
    g_mbgMaskCursor.runLength = 0;
    g_mbgMaskCursor.size = 0;
    g_mbgMaskCursor.data = 0;
    g_mbgMaskCursor.cursor = 0;
    if (st->vlcTable == NULL) {
        printf(g_mbgScratchpadMsg);
    }
    mbg_vlcBuildTable(st->vlcTable);
    g_mbgPaused = 0;
    g_mbgIsBackground = 0;
    st->ended = 0;
    st->pauseReq = 0;
    st->unk5 = 0;
    st->firstFrame = 1;
#if PAL_TV
    st->vsyncStep = 0;
    g_mbgPalVsyncStart = -1;
#endif
#if !VERSION_JP
    st->shortFrame = 0;
#endif
    st->audioFrames = 0;
    g_mbgState++;
    return func_8019_decode_first();
}
#endif

static inline void func_8019_wait_frame(Ovl64Dec *dec) {
    volatile s32 timeout;

    timeout = MBG_DECODE_TIMEOUT;
    while (dec->frameDone == 0) {
        if (--timeout == 0) {
            dec->frameDone = 1;
            dec->slice.x = dec->frameRect[g_gameState->gameData->drawBuf].x;
            dec->slice.y = dec->frameRect[g_gameState->gameData->drawBuf].y;
            DecDCTReset(1);
        }
    }
    dec->frameDone = 0;
}

s32 mbg_update(s32 putDisp) {
    Ovl64State *st;
    Ovl64Dec *dec, *decCur;
    s32 tries;
    s32 result;
    u8 *data;
    u8 mode;
    DISPENV *env;
    CdlLOC *loc;

#if PAL_TV
    if (g_mbgPalVsyncStart < 0) {
        g_mbgPalVsyncStart = VSync(-1);
    }
#endif
    if (g_mbgState < 2) {
        return 0;
    }
    st = &g_mbgPlayer;
    if ((s8)st->ended != 0) {
        mbg_stop();
        return 0;
    }
#if VERSION_JP /* (JP: the audio block is pushed each frame, without the stream's count of sectors read) */
    if (akao_streamPushBlock(REG_PASSTHROUGH(NULL)) >= 0) {
#else
    if (mbg_streamPushAudio() == 0) {
#endif
        if (st->audioFrames++ == st->volumeDelay) {
            akao_sendCmdE5(st->volumeFade, st->volume);
        }
    }
    st = &g_mbgPlayer;
    if ((s8)st->modeSwitch == MBG_SWITCH_RESET_ENV) {
        mbg_setGraphEnv(SCREEN_H, g_mbgRgb24);
        st->modeSwitch = MBG_SWITCH_NONE;
    }
    st->streamPos = st->startPos;
    mode = g_gameState->mode;
    if (mode == GS_MODE_FIELD || mode == GS_MODE_UNUSED_5) {
        fldbg_getCamera(&st->savedCameraId);
        st->savedOtBias = ((Ovl64Field8E4 *)g_gameState->gameData->ctx.ovl65)->area->scene->otBias;
        ((Ovl64Field8E4 *)g_gameState->gameData->ctx.ovl65)->area->scene->otBias = 0;
    }
    g_mbgMaskCursor.runMasked = 0;
    g_mbgMaskCursor.runLength = 0;
    g_mbgMaskCursor.size = g_mbgMaskSize[g_gameState->gameData->drawBuf];
    g_mbgMaskCursor.cursor = g_mbgMaskCursor.data = (s32)&g_mbgMaskData[g_gameState->gameData->drawBuf];
    if (g_mbgRgb24 == 0 && g_mbgMaskCursor.size != 0) {
        Ovl64Stp *stp = &g_mbgMaskStp[g_gameState->gameData->drawBuf];
        stp->len = PRIM_LEN(DR_STP);
        stp->code[0] = GPU_STP(0, 1);
        stp->code[1] = 0;
    }
    dec = &g_mbgDecode;
    dec->slice.x = dec->frameRect[g_gameState->gameData->drawBuf].x;
    dec->slice.y = dec->frameRect[g_gameState->gameData->drawBuf].y;
    DecDCTin(dec->mdecIn[dec->inIdx], (s8)g_mbgPlayer.rgb24);
    DecDCTout(dec->mdecOut[dec->outIdx], (dec->slice.w * dec->slice.h) >> 1);
    while (1) {
        decCur = &g_mbgDecode;
        tries = MBG_FRAME_TRIES;
        result = -1;
        do {
            data = (u8 *)mbg_readFrame(decCur);
            if (data != NULL) {
                goto found;
            }
            if ((s8)g_mbgPlayer.ended == 1) {
                result = -1;
                goto check;
            }
        } while (--tries != 0);
        goto check;
    found:
        g_mbgFrame++;
        decCur->inIdx ^= 1;
        if (DecDCTBufSize((u16 *)data) > MBG_MDEC_IN_WORDS) {
            mbg_streamFreeFrame(data);
            result = -1;
        } else {
            mbg_vlcDecode(data, decCur->mdecIn[decCur->inIdx], g_mbgPlayer.vlcTable);
            if (g_mbgPaused) {
                mbg_streamUngetFrame();
                result = 0;
            } else {
                mbg_streamFreeFrame(data);
                result = 0;
            }
        }
    check:
        if (result != -1) {
            break;
        }
        if ((s8)g_mbgPlayer.ended != 0) {
            func_8019_wait_frame(&g_mbgDecode);
            mode = g_gameState->mode;
            if (mode == GS_MODE_FIELD || mode == GS_MODE_UNUSED_5) {
                ((Ovl64Field8E4 *)g_gameState->gameData->ctx.ovl65)->area->scene->otBias = g_mbgPlayer.savedOtBias;
                fldbg_setCamera((s8)g_mbgPlayer.savedCameraId);
            }
            return 1;
        }
        mbg_streamGetPos(&g_mbgPlayer.streamPos);
        mbg_streamSeek(&g_mbgPlayer.streamPos);
    }
    func_8019_wait_frame(&g_mbgDecode);
#if !VERSION_JP /* (JP: the caller paces the movie) */
    g_gameState->vsyncMode = 4;
#if PAL_TV
    /* PAL: 4, 3, 3 vblanks a movie frame, 15 frames a second at 50 Hz */
    if (g_mbgPlayer.vsyncStep == 0) {
        g_gameState->vsyncMode = 4;
    } else {
        g_gameState->vsyncMode = 3;
    }
    if (++g_mbgPlayer.vsyncStep == 3) {
        g_mbgPlayer.vsyncStep = 0;
    }
#endif
    if (g_mbgFrame != 0 && g_mbgFrame % MBG_SHORT_FRAME_PERIOD == 0) {
        g_mbgPlayer.shortFrame = 1;
    }
    if (g_mbgPlayer.shortFrame != 0 && g_gameState->vsyncMode >= 4) {
        g_gameState->vsyncMode--;
        g_mbgPlayer.shortFrame = 0;
    }
#endif
    if (putDisp != 0) {
        env = (DISPENV *)(g_gameState->gameData->drawBuf * 20 + (s32)g_gameState->dispEnv);
        VSync(0);
        PutDispEnv(env);
        SetDispMask(1);
    }
    return 1;
}

#if PAL_TV
s32 mbg_stop(void) {
    akao_sendCmdE2();
    mbg_streamStop();
    g_padActuator[0].smallMotor = 0;
    g_padActuator[0].largeMotor = 0;
    g_mbgState--;
    if (g_mbgPlayer.endCallback != NULL) {
        g_mbgPlayer.endCallback();
    }
    DecDCToutCallback(0);
    mbg_setGraphEnv(SCREEN_H, 0);
    ResetGraph(3);
    g_mbgPalVsyncStart = VSync(-1) - g_mbgPalVsyncStart;
    printf(s_mbgPalRefreshesFmt, g_mbgPalVsyncStart, g_mbgPalVsyncStart / VBLANK_HZ);
    g_mbgPalVsyncStart = -1;
    return 0;
}
#endif

s32 mbg_setRgb24(s32 on) {
    s8 k;

    if (g_mbgRgb24 >= 0) {
        if (on != 0) {
            if (g_mbgRgb24 != 0) {
                return 0;
            }
        } else if (g_mbgRgb24 != 1) {
            return 0;
        }
    }
    if (mbg_getStatus() & MBG_STATUS_PLAYING) {
        g_mbgPlayer.modeSwitch = MBG_SWITCH_PENDING;
    } else if (on != 0) {
        k = 1;
        g_mbgRgb24 = k;
        g_mbgPlayer.rgb24 = k;
        g_mbgDecode.frameRect[0].x = MBG_VRAM_W_24;
        g_mbgDecode.slice.w = MBG_SLICE_W_24;
        g_mbgPlayer.modeSwitch = MBG_SWITCH_RESET_ENV;
    } else {
        g_mbgRgb24 = 0;
        g_mbgPlayer.rgb24 = 0;
        g_mbgDecode.frameRect[0].x = MBG_VRAM_W_16;
        g_mbgDecode.slice.w = MBG_SLICE_W_16;
    }
    return 1;
}

void mbg_setDispEnv(s32 h, s32 hires, s32 i) {
    s32 w = MBG_VRAM_W_16;

    if (hires != 0) {
        w = MBG_VRAM_W_24;
    }
    SetDefDispEnv(&g_gameState->dispEnv[i], w, 0, w, h);
    if (hires != 0) {
        g_gameState->dispEnv[i].isrgb24 = 1;
        g_gameState->dispEnv[i].disp.w = g_gameState->dispEnv->disp.w * 2 / 3;
    }
    g_gameState->dispEnv[i].isinter = 0;
    g_gameState->dispEnv[i].screen.x = 0;
    g_gameState->dispEnv[i].screen.y = (SCREEN_H_TV - h) >> 1;
    g_gameState->dispEnv[i].screen.h = h;
}

void mbg_setGraphEnv(s32 h, s32 hires) {
    s32 w = MBG_VRAM_W_16;

    if (hires != 0) {
        w = MBG_VRAM_W_24;
    }
    SetDefDispEnv(&g_gameState->dispEnv[0], w, 0, w, h);
    SetDefDispEnv(&g_gameState->dispEnv[1], 0, 0, w, h);
    if (hires != 0) {
        g_gameState->dispEnv[0].isrgb24 = 1;
        g_gameState->dispEnv[0].disp.w = g_gameState->dispEnv[0].disp.w * 2 / 3;
        g_gameState->dispEnv[1].isrgb24 = 1;
        g_gameState->dispEnv[1].disp.w = g_gameState->dispEnv[1].disp.w * 2 / 3;
    }
    g_gameState->dispEnv[0].isinter = 0;
    g_gameState->dispEnv[0].screen.x = 0;
    g_gameState->dispEnv[0].screen.y = (SCREEN_H_TV - h) >> 1;
    g_gameState->dispEnv[0].screen.h = h;
    g_gameState->dispEnv[1].isinter = 0;
    g_gameState->dispEnv[1].screen.x = 0;
    g_gameState->dispEnv[1].screen.y = (SCREEN_H_TV - h) >> 1;
    g_gameState->dispEnv[1].screen.h = h;
    SetDefDrawEnv(&g_gameState->drawEnv[0], 0, 0, w, h);
    SetDefDrawEnv(&g_gameState->drawEnv[1], w, 0, w, h);
    g_gameState->drawEnv[0].dfe = 0;
    g_gameState->drawEnv[0].dtd = 1;
    g_gameState->drawEnv[0].isbg = 1;
    g_gameState->drawEnv[1].dfe = 0;
    g_gameState->drawEnv[1].dtd = 1;
    g_gameState->drawEnv[1].isbg = 1;
}

s32 mbg_shutdown(void) {
    if (g_mbgState == 0) {
        return 0;
    }
    g_mbgPlayer.mdecIn0 = 0;
    g_mbgPlayer.mdecIn1 = 0;
    g_mbgPlayer.ringBuf = 0;
    g_mbgPlayer.audioBuf = 0;
    g_mbgPlayer.vlcTable = 0;
    g_mbgPlayer.mdecOut0 = 0;
    g_mbgPlayer.mdecOut1 = 0;
    g_mbgState = 0;
    return 1;
}

s32 mbg_putDispEnv(DISPENV *env) {
    VSync(0);
    PutDispEnv(env);
    SetDispMask(1);
    return 1;
}

s32 mbg_playToEnd(void) {
    u8 done;

    if (g_mbgState < 2) {
        return 0;
    }
    done = 0;
    while (!done) {
        if (mbg_update(1) == 0) {
            done = 1;
        }
    }
    return 1;
}

s32 mbg_setPause(s32 paused) {
    if (paused != 0) {
        g_mbgPlayer.pauseReq = 1;
    } else {
        g_mbgPlayer.pauseReq = 0;
        g_mbgPaused = 0;
        mbg_streamSetPaused(0);
    }
    return 1;
}

#if !PAL_TV /* (PAL: right after mbg_update) */
s32 mbg_stop(void) {
    akao_sendCmdE2();
    mbg_streamStop();
    g_padActuator[0].smallMotor = 0;
    g_padActuator[0].largeMotor = 0;
    g_mbgState--;
    if (g_mbgPlayer.endCallback != NULL) {
        g_mbgPlayer.endCallback();
    }
    DecDCToutCallback(0);
    mbg_setGraphEnv(SCREEN_H, 0);
    ResetGraph(3);
    return 0;
}
#endif

s32 mbg_getFrame(void) {
    if (g_mbgState != 0) {
        return g_mbgFrame;
    }
    return -1;
}

void mbg_setVolume(s32 delay, s32 fade, s32 volume) {
    if (delay < 0) {
        g_mbgPlayer.volumeDelay = MBG_VOLUME_DELAY;
    } else {
        g_mbgPlayer.volumeDelay = delay;
    }
    if (fade < 0) {
        g_mbgPlayer.volumeFade = MBG_VOLUME_FADE;
    } else {
        g_mbgPlayer.volumeFade = fade;
    }
    if (volume < 0) {
        g_mbgPlayer.volume = SND_VOL_MAX;
    } else {
        g_mbgPlayer.volume = volume;
    }
}

s32 mbg_getCameraSelect(void) {
    s32 camera;

    mbg_streamGetCameraSelect(&camera);
    return camera;
}

void mbg_setCameraSelect(u32 camera) {
    if (camera < 2) {
        mbg_streamSetCameraSelect(camera);
    }
}

void mbg_setEndCallback(void (*cb)()) {
    g_mbgPlayer.endCallback = cb;
}

void mbg_setScratchVlcTable(s32 useScratch) {
    if (useScratch != 0) {
        g_mbgPlayer.vlcTable = NULL;
    } else {
        g_mbgPlayer.vlcTable = g_mbgVlcTable;
    }
}

s32 mbg_getEntryCount(s32 *outCount, u32 list) {
    if (list >= 6) {
        return 0;
    }
    *outCount = g_mbgMovieLists[list].count;
    return 1;
}

s32 mbg_getEntryName(s32 outName, u32 list, s32 entry) {
    if (list >= 6 || entry < 0 || entry >= g_mbgMovieLists[list].count) {
        return 0;
    }
    strcpy((char *)outName, g_mbgMovieLists[list].entries[entry].path);
    return 1;
}

s32 mbg_getLastFrame(void) {
    s32 lastFrame;

    if (g_mbgState < 2) {
        return -1;
    }
    mbg_streamGetLastFrame(&lastFrame);
    return lastFrame;
}

s32 mbg_getStartCamera(Ovl64Header *out, u16 *outCameraId) {
    if (g_mbgPlayer.firstFrame != 0) {
        return 0;
    }
    out->m00 = g_mbgStartCamera.m00;
    out->m01 = g_mbgStartCamera.m01;
    out->m02 = g_mbgStartCamera.m02;
    out->m10 = g_mbgStartCamera.m10;
    out->m11 = g_mbgStartCamera.m11;
    out->m12 = g_mbgStartCamera.m12;
    out->m20 = g_mbgStartCamera.m20;
    out->m21 = g_mbgStartCamera.m21;
    out->m22 = g_mbgStartCamera.m22;
    out->tx = g_mbgStartCamera.tx;
    out->ty = g_mbgStartCamera.ty;
    out->tz = g_mbgStartCamera.tz;
    *outCameraId = g_mbgStartCameraId;
    return 1;
}

s32 mbg_getGeomOffset(s32 *outX, s32 *outY) {
    if (g_mbgPlayer.firstFrame != 0) {
        return 0;
    }
    *outX = g_mbgGeomOffset.x;
    *outY = g_mbgGeomOffset.y;
    return 1;
}

INCLUDE_RODATA("asm/us/ovl_64/nonmatchings/mbg", g_mbgScratchpadMsg);

#if VERSION_PAL
INCLUDE_RODATA("asm/us/ovl_64/nonmatchings/mbg", s_mbgPalRefreshesFmt);
#endif
