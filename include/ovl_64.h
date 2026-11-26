#ifndef OVL_64_H
#define OVL_64_H

/* Declarations local to overlay 0x64 (FMV player, loaded at 0x80198700;
 * other overlays such as ovl_15 call into it). Overlay addresses mean
 * different things in different overlays, so they live here, not in ff9.h. */
#include "ff9.h"

/* main exe: candidates for ff9.h */
void bcopy(void *, void *, s32);
extern s8 g_mbgRgb24;
extern s32 g_mbgFrame;
extern s8 g_mbgPaused;
void akao_sendCmdE2(void);
char *strcpy(char *, const char *);
extern s8 g_mbgIsBackground;
u8 cd_readStreamAsync(s32, void (*)());
u8 cd_pauseAsync(void (*)(u8 *));
s32 cd_pause(void);
void CdSetDebug(s32);
s32 akao_sendCmdE8(s32, s32);
#if VERSION_JP
s32 akao_streamPushBlock(); /* (void *unused): JP's mbg_update calls it with nothing in $a0 */
#else
s32 akao_streamPushBlock(void *);
#endif
int SetGraphDebug(int level);
int CdPosToInt(CdlLOC *p);

/* PsyQ libpress */
void DecDCToutCallback(void (*func)());
extern volatile u32 *g_mdec1Reg; /* MDEC1 register pointer */

/* ---- this overlay ---- */

/* movie table entry (0x14 bytes) */
typedef struct {
    char *path; /* movie file name (cd_findFile, mbg_getEntryName) */
    u8 rgb24;
    u8 background; /* copied to g_mbgIsBackground by mbg_play */
    s16 startFrame;
    s16 lastFrame; /* last frame */
    s16 xOffset; /* x offset */
    u8 padC[0x14 - 0xC];
} Ovl64MovieInfo;

typedef struct {
    s16 count; /* count */
    Ovl64MovieInfo *entries;
} Ovl64Movie; /* 8-byte entries */
/* 5 lists (the data has 5); mbg_getEntryCount / mbg_getEntryName bound the index with `>= 6` (an off-by-one in
 * the original): list 5 would read g_mbgMaskBit (0x8000) as its count. mbg_play bounds it with `>= 5`. */
extern Ovl64Movie g_mbgMovieLists[5];

typedef struct {
    s32 x;
    s32 y;
} Ovl64Size;
extern Ovl64Size g_mbgGeomOffset;

/* FMV player state (g_mbgPlayer). */
typedef struct {
    u8 ended;
    u8 rgb24;
    u8 savedCameraId; /* field background camera at the start (fldbg_getCamera), restored at the end */
    u8 modeSwitch; /* MBG_SWITCH_* */
    u8 pauseReq;
    u8 unk5; /* write-only (cleared) */
    s8 firstFrame; /* set by mbg_play; mbg_readFrame keeps the first frame's camera in g_mbgStartCamera and clears it */
    s8 vsyncStep; /* PAL: 0, 1, 2 over the movie frames: 4 vblanks at 0, 3 otherwise (mbg_update) */
#if !VERSION_JP /* (JP: mbg_update leaves the pacing to the caller, ending_movieSwap) */
    s32 shortFrame; /* set by mbg_update on every 50th movie frame, the next frame then waits vsyncMode 3 instead of 4 and clears it */
#endif
    CdlLOC startPos; /* stream start position */
    u8 pad10[0x24 - 0x10];
    CdlLOC streamPos; /* stream position (seek target after a bad frame) */
    s32 savedOtBias; /* the field scene's otBias, zeroed while the movie plays */
    s32 width; /* frame width */
    s32 height; /* frame height */
    s32 audioFrames; /* frames with audio pushed (mbg_streamPushAudio) */
    s32 volumeDelay; /* at audioFrames == volumeDelay: akao_sendCmdE5(volumeFade, volume) (mbg_setVolume, default 3) */
    s32 volumeFade; /* default 4 */
    s32 volume; /* default 0x7F; the field passes movieSndVolume */
    void *vlcTable;
    s32 mdecIn0;
    s32 mdecIn1;
    s32 mdecOut0;
    s32 mdecOut1;
    s32 ringBuf;
    s32 audioBuf;
    void (*endCallback)(); /* end callback (called without arguments) */
    s32 unk64; /* not used by C */
} Ovl64State;
/* Ovl64State.modeSwitch */
/* frame geometry: a 320-pixel frame is MBG_VRAM_W_16 VRAM units wide in 16-bit mode, MBG_VRAM_W_24 in 24-bit
 * (g_mbgRgb24); MDEC output goes to VRAM in 16-pixel-wide slices of MBG_SLICE_W_16 / _24 units */
#define MBG_VRAM_W_16 0x140
#define MBG_VRAM_W_24 0x1E0
#define MBG_SLICE_W_16 0x10
#define MBG_SLICE_W_24 0x18
#define MBG_FRAME_TRIES 1000 /* mbg_streamGetFrame polls before giving up on a frame */
#define MBG_MDEC_IN_WORDS 0x4000 /* a frame whose run-level data (DecDCTBufSize) needs more is dropped */
/* MBG_init modes (MBG_INIT_*): ff9.h */
#define MBG_MDEC_IN_SIZE (MBG_MDEC_IN_WORDS * 4) /* one run-level input buffer */
#define MBG_MDEC_OUT_SIZE (MBG_SLICE_W_24 * SCREEN_H_TV * 2) /* one decoded 16-pixel slice at 24 bits, the TV's lines */
#define MBG_RING_SLOT_SECTORS 8 /* mbg_streamSetRing: sectors per frame slot */
#define MBG_RING_SECTORS 0x40 /* and in the ring (8 slots) */
/* a video sector is read whole (CD_FORM2_WORDS) MBG_SECTOR_HDR bytes before its slot position, so each sector's
 * header is overwritten by the next one's data and a slot's data is contiguous (mbg_streamReadyCallback) */
#define MBG_SECTOR_HDR 0x20
#define MBG_SECTOR_DATA (CD_FORM2_WORDS * 4 - MBG_SECTOR_HDR) /* 0x8F4 */
#define MBG_RING_BUF_SIZE ((MBG_RING_SECTORS / MBG_RING_SLOT_SECTORS + 1) * sizeof(Ovl64RingHdr) + \
                           MBG_RING_SECTORS * MBG_SECTOR_DATA) /* the CD ring: a header per slot plus one, then data
                                                                * (mbg_streamSetRing) */
#define MBG_AUDIO_SECTORS 0xC /* mbg_streamSetAudioBuffer: audio sectors buffered */
#define MBG_AUDIO_BUF_SIZE (MBG_AUDIO_SECTORS * 0x800)
#define MBG_NO_LAST_FRAME 99999 /* mbg_streamStart lastFrame from mbg_play: none, play to the stream's end */
#if PAL_TV
#define MBG_SHORT_FRAME_PERIOD 72 /* mbg_update: every 72nd movie frame waits one vblank less (g_mbgPlayer.shortFrame) */
#else
#define MBG_SHORT_FRAME_PERIOD 50 /* mbg_update: every 50th movie frame waits one vblank less (g_mbgPlayer.shortFrame) */
#endif
#define MBG_DECODE_TIMEOUT 0x800000 /* busy-wait polls for the MDEC frame before mbg_update gives up and resets it */
#define MBG_VOLUME_DELAY 3 /* g_mbgPlayer.volumeDelay default (mbg_setVolume with < 0) */
#define MBG_VOLUME_FADE 4 /* g_mbgPlayer.volumeFade default */
#define MBG_SWITCH_NONE 0
#define MBG_SWITCH_PENDING 1 /* mbg_setRgb24 while playing: switch the rgb24 mode at the next frame end */
#define MBG_SWITCH_RESET_ENV 2 /* switched: mbg_update calls mbg_setGraphEnv and clears it */
extern Ovl64State g_mbgPlayer;
#if VERSION_PAL
extern s32 g_mbgPalVsyncStart; /* PAL: VSync(-1) at the movie's first update, -1 before; mbg_stop prints the vblanks since */
extern const char s_mbgPalRefreshesFmt[]; /* " PAL refreshes : %ld [%ld/second]\n" */
#endif

/* a frame's camera, laid out like a MATRIX (mbg_readFrame copies it into GameData.unk18) */
typedef struct {
    u16 m00, m01, m02;
    u16 m10, m11, m12;
    u16 m20, m21, m22;
    u8 pad12[2];
    s32 tx;
    s32 ty;
    s32 tz;
} Ovl64Header;
extern Ovl64Header g_mbgStartCamera;
extern u16 g_mbgStartCameraId; /* id of the start camera (Ovl64FrameInfo.id) */

/* decode / display state (g_mbgDecode) */
typedef struct {
    u32 *mdecIn[2]; /* MDEC input buffers */
    s32 inIdx;     /* current input buffer */
    u32 *mdecOut[2]; /* MDEC output buffers */
    s32 outIdx;    /* current buffer */
    RECT frameRect[2]; /* frame area per draw buffer */
    RECT slice;    /* slice being decoded */
    s32 frameDone;     /* frame done */
    u8 pad34[0x38 - 0x34];
} Ovl64Dec;
extern Ovl64Dec g_mbgDecode;
extern u8 g_mbgVlcTable[];

typedef struct {
    u8 run; /* zero run: the asm mbg_vlcBuildTable puts run << 10 into both MDEC words it builds per pair */
    u8 level; /* coefficient level: the two words get level and -level & 0x3FF (MDEC run/level code) */
} Ovl64Vlc;
extern Ovl64Vlc g_mbgVlcPairs[108];
extern s32 g_mbgVlcSize;

/* CD stream ring (g_mbgStream) */
typedef struct {
    u16 status; /* MBG_RING_*; the low 12 bits are kept */
    u8 pad2[2];
    u16 firstSector; /* sector in the slot where the frame data starts */
    u8 pad6[2];
    u8 pad8[0x10 - 8];
    u16 width; /* frame width */
    u16 height; /* frame height */
    u8 pad14[0x20 - 0x14];
} Ovl64RingHdr; /* 0x20 */
/* Ovl64RingHdr.status (mbg_streamPeekFrame reports it as MBG_PEEK_*) */
#define MBG_PEEK_FREE 0
#define MBG_PEEK_READY 1
#define MBG_PEEK_FILLING 2
#define MBG_PEEK_BUSY 3
#define MBG_RING_FREE 0x1000 /* mbg_streamSetRing / mbg_streamClearRing / mbg_streamFreeFrame */
#define MBG_RING_FILLING 0x2000 /* with MBG_RING_BUSY: the reader started writing sectors into the slot */
#define MBG_RING_BUSY 0x4000 /* in use (filling or ready) */
#define MBG_RING_STATE (MBG_RING_FREE | MBG_RING_FILLING | MBG_RING_BUSY | MBG_RING_READY) /* the state changes keep the other bits */
#define MBG_RING_READY 0x8000 /* with MBG_RING_BUSY: a complete frame; mbg_streamGetFrame hands it out */

/* sector header at the end of each ring slot */
typedef struct {
    u16 unk0; /* not used by C */
    u16 type; /* 4: the frame's first sector, read for the mask info */
    u8 pad4[4];
    s32 frame; /* frame number, must equal g_mbgStream.frame */
    u8 padC[0x1C - 0xC];
    union {
        u32 w;
        struct {
            u16 lo;
            u16 hi;
        } h;
    } maskInfo; /* bit 29: mask data present, low 16 bits its size, hi & 0xFFF its offset (g_mbgSlotMasks) */
} Ovl64SectHdr;

/* per-frame camera record copied out of the stream (g_mbgSlotCameras); mbg_readFrame applies it to the GTE and
 * GameData.unk18 (rotation, translation) and GameData.unkA (id) */
typedef struct {
    u16 id;
    u16 m00, m01, m02;
    u16 m10, m11, m12;
    u16 m20, m21, m22;
    s32 tx;
    s32 ty;
    s32 tz;
    u16 ofsX; /* geometry offset - 160 */
    u16 ofsY; /* geometry offset - 112 */
} Ovl64FrameInfo; /* 0x24 */

/* 2 KB stream sector */
typedef struct {
    u8 pad0[0x12];
    u16 hasCamera; /* 1: cameras[] valid */
    Ovl64FrameInfo cameras[2]; /* selected by g_mbgStream.cameraSel */
    s32 rumble; /* negative: vibration, bits 8-15 >= 0x80 on, low byte the level (g_mbgSlotRumble) */
    u32 lastFrame; /* MBG_LAST_FRAME_NONE: none */
} Ovl64StreamSect;
#define MBG_LAST_FRAME_NONE 0xEEEEEEEE /* sector header lastFrame: no end frame given (mbg_stream keeps the previous one) */

/* per ring slot: the pad vibration of the frame (frame header +0x5C), copied to the actuator bytes g_padActuator
 * (which ovl_34's vibration test also writes) while the frame shows */
typedef struct {
    u8 on;    /* header byte 1 >= 0x80 */
    u8 level;
} MbgRumble;

typedef struct {
    u8 unk0; /* write-only (set to 1) */
    u8 stalled; /* the ring was full: reading paused until mbg_streamFreeFrame */
    u8 endState; /* MBG_END_*; when set, mbg_streamGetFrame returns MBG_FRAME_END instead of MBG_FRAME_WAIT for an empty ring */
    u8 hasCamera; /* frames carry camera / mask data */
    void (*frameInfoCallback)(u8 *, u8 *, Ovl64FrameInfo *);
    void (*frameCallback)(void); /* called after each complete frame */
    s32 unkC; /* write-only (set from an argument) */
    s32 cameraSel;
    s32 lastReadTime;
    s32 channel;
    s32 baseSector;
    CdlLOC startPos;
    u8 pad24[0x38 - 0x24];
    s32 startFrame;
    u32 lastFrame;
    s32 startSector;
    s32 sector;
    u32 frameSector; /* sector within the current frame */
    u32 cycleSector; /* sector within the audio/video interleave; 0 and 1 are audio */
    u32 cycleLength;
    u32 frameSectors;
    u32 frame;
    u32 slotSectors; /* sectors per slot */
    u32 ringSectors; /* ring size in sectors */
    s32 slotSector; /* sector being written within the slot */
    s32 writeSlot; /* slot being written (counts down) */
    u32 slotCount; /* slot count */
    u32 readSlot; /* current slot */
    Ovl64RingHdr *ringHdrs; /* one per slot */
    u8 *ringData; /* slot data, 0x8F4 bytes per sector */
    u32 audioSectors; /* audio buffer size in sectors */
    u32 audioWrite; /* next audio sector */
    u32 audioLast; /* audio sector just written */
#if !VERSION_JP /* (JP: no pending count, the player does not push the audio itself) */
    u32 audioPending; /* written, not yet pushed (mbg_streamPushAudio takes 2) */
    u32 audioPendingMax;
#endif
    u8 *audioBuf;
} Ovl64Stream;
/* Ovl64Stream.endState */
#define MBG_END_NONE 0
#define MBG_END_LAST_FRAME 1 /* the frame counter passed lastFrame */
#define MBG_END_ERROR 2 /* channel or frame mismatch, or the read timed out */
/* mbg_streamGetFrame results. Evidence: [code] */
#define MBG_FRAME_OK 0 /* a ready frame was handed out */
#define MBG_FRAME_WAIT 3 /* the ring is empty, the stream goes on */
#define MBG_FRAME_END 5 /* the ring is empty and endState is set: mbg_readFrame marks the player ended */
extern s32 g_mbgSectorLogCount;
extern Ovl64Stream g_mbgStream;

/* mbg_drawStreamDebug: CD ring debug view, one colour per 8 sectors and a POLY_F4 per sector */
typedef struct {
    u8 r;
    u8 g;
    u8 b;
} Ovl64Rgb;
extern Ovl64Rgb g_mbgDebugRingColors[];
extern POLY_F4 g_mbgDebugRingPolys[2][80];
extern s32 g_mbgStreamBusy;
extern s32 g_mbgStreamDeferred;
/* per ring slot: the frame's mask data (applied by mbg_applyMask) */
typedef struct {
    s32 size;
    s32 data;
} Ovl64Pair;
extern Ovl64FrameInfo g_mbgSlotCameras[];
extern Ovl64Pair g_mbgSlotMasks[16];
extern MbgRumble g_mbgSlotRumble[];

void mbg_streamReadyCallback(u8, u8 *); /* CdReadyCallback */
void mbg_streamOnVideoSector(void);
void mbg_streamOnAudioSector(void);
void mbg_setGraphEnv(s32, s32);
s32 mbg_streamStop(void);
s32 mbg_streamGetCameraSelect(s32 *);
s32 mbg_streamSetCameraSelect(u32);
s32 mbg_streamGetLastFrame(s32 *);
s32 mbg_streamSetPaused(s32);
s32 mbg_streamClearRing(void);
s32 mbg_update(s32);

extern Ovl64MovieInfo *g_mbgMovie;
extern s32 g_mbgMaskSize[2];
typedef struct {
    u8 v[0x914];
} Ovl64Sub;
extern Ovl64Sub g_mbgMaskData[2];
typedef struct {
    u32 b0 : 7;
    u32 vibrationOff : 1; /* the Config screen's Vibration OFF (ovl_34 CFG_BIT_VIBRATION) */
    u32 pad : 24;
} Ovl64Cfg; /* view of GameState.unk24, the config word */

typedef struct {
    u16 runMasked; /* current run: nonzero = pixels get the mask bit */
    u16 runLength; /* pixels left in the current run */
    s32 size; /* mask data size, 0 = none */
    s32 data; /* mask data (g_mbgMaskData) */
    s32 cursor; /* read position (mbg_applyMask) */
} Ovl64Vlc4C8; /* argument block of mbg_applyMask */
extern Ovl64Vlc4C8 g_mbgMaskCursor;
extern u16 g_mbgMaskBit;
extern u8 g_mbgLoadRectIdx;
extern RECT g_mbgLoadRects[4];
void mbg_applyMask(void *, u32 *, u16);
typedef struct {
    u8 pad0[3];
    u8 len; /* packet length (2) */
    u32 code[2]; /* GPU_STP(0, 1) (check mask), 0 */
} Ovl64Stp;
extern Ovl64Stp g_mbgMaskStp[2];
s32 mbg_stop(void);
#if !VERSION_JP
s32 mbg_streamPushAudio(void);
#endif
/* PsyQ libpress */
int DecDCTin(u32 *, int);
int DecDCTinSync(int);
int DecDCTout(u32 *, int);
int DecDCTReset(int);
/* ovl_0a's deferred flag queue ([0] set, [1] clear, one frame per entry), here to clear the flags the switch
 * to rgb24 set */
typedef struct {
    u16 gameFlags[2][4]; /* GameData.unk0 */
    u16 mapFlags[2][4]; /* FieldMap.flags */
    u16 movieFlags[2][4];
} Ovl64Field;
extern Ovl64Field g_fieldFlagQueue;

/* GameData.unk8E4 in field mode, as far as the movie player reads it */
typedef struct {
    u8 pad0[0x30];
    s16 otBias;
    u8 pad32[0x44 - 0x32];
    s32 movieFile; /* stream base sector */
} Ovl64FieldC14; /* ovl_0a FieldScene */
typedef struct {
    u8 pad0[0x14];
    Ovl64FieldC14 *scene;
} Ovl64FieldC; /* ovl_0a FieldMapObj */
typedef struct {
    u8 pad0[0xC];
    Ovl64FieldC *area;
} Ovl64Field8E4; /* ovl_0a FieldMap */


/* used by mbg_play */
extern char g_mbgScratchpadMsg[];
s32 mbg_setRgb24(s32);
void mbg_vlcBuildTable(void *);
void mbg_vlcDecode(u8 *, u32 *, void *);
s32 mbg_streamStart(s32 unused, u32 startFrame, s32 lastFrame, void (*frameCallback)(void), s32 unkC);
s32 mbg_streamReset(void);
s32 mbg_streamSetRing(Ovl64RingHdr *ring, u32 per, u32 size);
s32 mbg_streamSetAudioBuffer(u8 *audioBuf, s32 mode, u32 sectors);
s32 mbg_streamSetBaseSector(s32 sector);
s32 mbg_streamSeek(CdlLOC *loc);
s32 mbg_streamGetPos(CdlLOC *loc);
s32 mbg_streamUngetFrame(void);
s32 mbg_streamFreeFrame(u8 *data);
u32 DecDCTBufSize(u16 *p);
void mbg_mdecOutCallback(void);

/* mbg_streamReadyCallback: the two cross-jumped timeout blocks (one inline, called twice) */
s32 cd_restartAt(s32); /* main exe */
s32 DecDCToutSync(s32);
#if VERSION_JP /* (JP: the last read only) */
extern s32 g_mbgSectorLogFrame;
extern s32 g_mbgSectorLogSlot;
#else
extern s32 g_mbgSectorLogFrame[];
extern s32 g_mbgSectorLogSlot[];
#endif
static inline void mbg_streamReadyCallback_retry(void) {
    s32 limit;

    limit = 0xB4;
    if (g_mbgStream.frame == 1) {
        limit = 0x438;
    }
    if (VSync(-1) - g_mbgStream.lastReadTime < limit) {
        cd_restartAt(g_mbgStream.sector);
    } else {
        g_mbgStream.endState = MBG_END_ERROR;
        cd_pause();
    }
}

/* Functions called before (or without) a declaration in scope (tools/decl_check.py --protos) */
s32 fldbg_setCamera(s32 cameraId); /* ovl_0a */
s32 mbg_streamGetFrame(u8 **data, Ovl64RingHdr **hdr, Ovl64FrameInfo **outCamera, Ovl64Pair **outMask, MbgRumble **outRumble);

#endif
