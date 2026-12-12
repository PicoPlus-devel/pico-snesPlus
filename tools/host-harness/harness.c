/* Host-side test harness for the pico_snesPlus vendored snes9x core.
 *
 * Boots a ROM exactly the way main.cpp does on the RP2350 and dumps
 * rendered frames as PPM images, so render bugs can be reproduced and
 * bisected on a desktop machine in seconds instead of on hardware.
 * Used to find and fix the DKC "Nintendo presents" mode-5 strip-seam bug.
 *
 * Build variants (see build.sh):
 *   fb1_nolut — RENDER_TO_FB=1: strip-renderer mimic (16-row strips +
 *               copy-out into a 320x240 framebuffer), the device render flow
 *   fb0_nolut — RENDER_TO_FB=0: classic full-frame render, device color math
 *   fb0_lut   — RENDER_TO_FB=0 with the upstream ZERO-LUT color math
 *
 * Byte-comparing PPMs between variants isolates a bug's layer:
 *   fb1 vs fb0 differs  -> strip renderer;  fb0_nolut vs fb0_lut differs
 *   -> LUT-free color math.
 *
 * Env: TRACE_FROM=<frame> logs strip chunk ranges (fb1) and PPU registers
 * per frame from that frame on.
 *
 * LIVE=1 (any variant, when built with SDL2) shows the frames in a window,
 * plays the audio and reads the keyboard as the pad, paced to real time
 * (harness_sdl.c). PAD_REC=<file> records the pad and resets per frame and
 * PAD_PLAY=<file> replays them, so a live session reproduces exactly in a
 * headless run. See README.md.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>

#include "snes9x.h"
#include "memmap.h"
#include "apu.h"
#include "gfx.h"
#include "ppu.h"
#include "soundux.h"
#include "display.h"
#include "cpuexec.h"
#include "apu.h"
#include "spc7110.h"
#include "port_alloc.h"
#include <time.h>
#if ENABLE_SPC7110
#include "spc7110.h"
#endif
#if ENABLE_SDD1
#include "sdd1.h"
#endif
#if HARNESS_SDL
#include "harness_sdl.h"
#endif

/* LIVE=1: window, audio and keyboard through harness_sdl.c. */
static int live_on;

/* ---- allocator: both tiers are plain malloc on the host -------------- */
void *port_alloc_sram(size_t bytes)  { return malloc(bytes); }
void *port_alloc_psram(size_t bytes) { return malloc(bytes); }
void  port_alloc_free(void *p)       { free(p); }

/* ---- audio: mix the way the device does ------------------------------ */
/* S9xMixSamples works in soundux.c's static MixBuffer/EchoBuffer, which hold
 * SOUND_BUFFER_SIZE (1321) int32 slots. The device never asks for more than
 * 64 stereo frames per call (core1_mix_task; 256 on the core0 pump). The
 * harness used to mix a whole video frame at once -- 735 frames, 1470 slots --
 * which ran off the end of both buffers into the echo FIR taps and the
 * envelope rate tables: the echo then fed back to full scale (Zelda's title
 * music pinned at +/-32767) and envelopes, which the SPC700 driver reads back
 * through ENVX, went wrong too. Chunk it exactly like core1_mix_task. */
#define HARNESS_MIX_CHUNK 64
static void harness_mix(int16_t *buf, int frames)
{
    while (frames > 0) {
        int n = frames > HARNESS_MIX_CHUNK ? HARNESS_MIX_CHUNK : frames;
        S9xMixSamples(buf, n * 2);
        buf    += n * 2;
        frames -= n;
    }
}

/* ---- MSU-1 backend: stdio stand-in for msu1_port.cpp's FatFs ---------- */
#if ENABLE_MSU1
#include <time.h>
#include "msu1.h"

static char  msu_base[1024];   /* rom path with the extension stripped */
static FILE *msu_data_fp;
static FILE *msu_track_fp;

/* Virtual wall clock, advanced one frame period per emulated frame.
 *
 * msu1.c sizes each refill from elapsed real time, because audio is consumed
 * in real time while msu1_pump runs once per video frame. The harness
 * deliberately runs *faster* than real time, so a true clock would report
 * microseconds between pumps and starve the ring — with a virtual clock the
 * core sees exactly the interval it would see on hardware. FPS=<n> models a
 * game running below 60, which is the case that starves a fixed-size budget
 * (Zelda's intro FMV at 40 fps).
 *
 * Consequence: the us figures in the MSU1: line are meaningless here; read
 * cost can only be measured on the device. */
static uint32_t msu_vclock_us;
static uint32_t msu_frame_us = 1000000u / 60u;

uint32_t msu1_backend_now_us(void)
{
    return msu_vclock_us;
}

static FILE *msu_open(const char *suffix, long *size_out)
{
    char path[1200];
    snprintf(path, sizeof path, "%s%s", msu_base, suffix);
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (size_out) {
        fseek(fp, 0, SEEK_END);
        *size_out = ftell(fp);
        fseek(fp, 0, SEEK_SET);
    }
    return fp;
}

bool msu1_backend_available(void)
{
    long sz;
    FILE *fp = msu_open(".msu", &sz);
    if (!fp) fp = msu_open("-1.pcm", &sz);
    if (!fp) return false;
    fclose(fp);
    return true;
}

uint32_t msu1_backend_open_data(void)
{
    long sz = 0;
    if (msu_data_fp) { fclose(msu_data_fp); msu_data_fp = NULL; }
    msu_data_fp = msu_open(".msu", &sz);
    return msu_data_fp ? (uint32_t)sz : 0u;
}

uint32_t msu1_backend_read_data(uint8_t *dst, uint32_t offset, uint32_t bytes)
{
    if (!msu_data_fp) return 0;
    if (fseek(msu_data_fp, (long)offset, SEEK_SET) != 0) return 0;
    return (uint32_t)fread(dst, 1, bytes, msu_data_fp);
}

bool msu1_backend_open_track(uint16_t track)
{
    char suffix[32];
    if (msu_track_fp) { fclose(msu_track_fp); msu_track_fp = NULL; }
    snprintf(suffix, sizeof suffix, "-%u.pcm", (unsigned)track);
    msu_track_fp = msu_open(suffix, NULL);
    return msu_track_fp != NULL;
}

uint32_t msu1_backend_read_track(uint8_t *dst, uint32_t bytes)
{
    if (!msu_track_fp) return 0;
    return (uint32_t)fread(dst, 1, bytes, msu_track_fp);
}

bool msu1_backend_seek_track(uint32_t offset)
{
    if (!msu_track_fp) return false;
    return fseek(msu_track_fp, (long)offset, SEEK_SET) == 0;
}

void msu1_backend_close(void)
{
    if (msu_data_fp)  { fclose(msu_data_fp);  msu_data_fp  = NULL; }
    if (msu_track_fp) { fclose(msu_track_fp); msu_track_fp = NULL; }
}
#endif /* ENABLE_MSU1 */

/* ---- input / peripheral stubs ---------------------------------------- */
/* Scripted pad. S9xUpdateJoypads (ppu.c) refills IPPU.Joypads from here every
 * frame, so this — not a direct write to IPPU.Joypads — is the hook.
 *   PAD_AUTO=n   tap Start+A+B every n frames (PAD_HOLD frames, default 8)
 * Enough to walk a title screen or a boot self-test that waits on a press. */
uint32_t harness_pad0;
uint32_t S9xReadJoypad(int32_t port)
{
    return port == 0 ? harness_pad0 : 0;
}

/* Scripted SNES Mouse (env MOUSE=1): circles the cursor around screen
 * center (so deltas keep flowing however long the run) and holds the left
 * button for 10 frames from MOUSE_CLICK on — exercises the core mouse path
 * (Mario Paint) that port_glue.cpp feeds from the USB HID mouse on device.
 * Returns false (no mouse) when MOUSE is unset, keeping existing A/B
 * render runs unchanged. */
#include <math.h>
static int      mouse_enabled;
static uint32_t mouse_click = UINT32_MAX;
static uint32_t mouse_frame;

bool S9xReadMousePosition(int32_t p, int32_t *x, int32_t *y, uint32_t *b)
{
    if (!mouse_enabled || p != 0) return false;
    double a = (double)mouse_frame * 0.05;
    *x = SNES_WIDTH  / 2 + (int32_t)(64.0 * cos(a));
    *y = SNES_HEIGHT / 2 + (int32_t)(48.0 * sin(a));
    *b = (mouse_frame >= mouse_click && mouse_frame < mouse_click + 10) ? 1 : 0;
    return true;
}
bool S9xReadSuperScopePosition(int32_t *x, int32_t *y, uint32_t *b)
{ (void)x; (void)y; (void)b; return false; }
bool JustifierOffscreen(void) { return true; }
void JustifierButtons(uint32_t *b) { (void)b; }
void S9xToggleSoundChannel(int32_t c) { (void)c; }

/* ---- display ---------------------------------------------------------- */
#define FB_WIDTH  320
#define FB_HEIGHT 240
static uint16_t host_fb[FB_WIDTH * FB_HEIGHT];

#if RENDER_TO_FB
/* Mimic of port_glue.cpp's strip renderer — keep in sync with it. */
#define STRIP_GUARD_ROWS (S9X_STRIP_ROWS + 1)

static uint8_t *strip_screen;
static uint8_t *strip_sub;
static uint8_t *strip_z;
static uint8_t *strip_subz;

int s9x_port_max_endy = SNES_HEIGHT - 1;
uint16_t *s9x_port_fb_window = NULL;
uint8_t *s9x_port_objonline = NULL;
void (*s9x_port_strip_top_hook)(uint16_t *strip, int stride,
                                int block_start, int block_end) = NULL;

void s9x_port_anchor_screen(void)
{
    int h = PPU.ScreenHeight ? PPU.ScreenHeight
                             : (Settings.PAL ? SNES_HEIGHT_EXTENDED : SNES_HEIGHT);
    const int marginTop  = (FB_HEIGHT - h) / 2;
    const int marginLeft = (FB_WIDTH - SNES_WIDTH) / 2;
    s9x_port_fb_window = host_fb + marginTop * FB_WIDTH + marginLeft;
    s9x_port_max_endy = FB_HEIGHT - marginTop - 1;
}

void s9x_port_strip_repoint(uint32_t row)
{
    GFX.Screen     = strip_screen - (size_t)row * SNES_WIDTH * 2;
    GFX.SubScreen  = strip_sub    - (size_t)row * SNES_WIDTH * 2;
    GFX.ZBuffer    = strip_z      - (size_t)row * SNES_WIDTH;
    GFX.SubZBuffer = strip_subz   - (size_t)row * SNES_WIDTH;
}

static int trace_blocks;

void s9x_port_strip_copyout(uint32_t start_row, uint32_t end_row)
{
    if (trace_blocks)
        fprintf(stderr, "  chunk [%u..%u]\n", start_row, end_row);
    if (start_row < 8 && s9x_port_strip_top_hook)
        s9x_port_strip_top_hook((uint16_t *)strip_screen, SNES_WIDTH,
                                (int)start_row, (int)end_row);
    const uint8_t *src = strip_screen;
    uint16_t      *dst = s9x_port_fb_window + start_row * FB_WIDTH;
    for (uint32_t y = start_row; y <= end_row; y++) {
        memcpy(dst, src, SNES_WIDTH * 2);
        src += SNES_WIDTH * 2;
        dst += FB_WIDTH;
    }
}

bool S9xInitDisplay(void)
{
    GFX.Pitch  = SNES_WIDTH * 2;
    GFX.ZPitch = SNES_WIDTH;
    s9x_port_anchor_screen();

    strip_screen = malloc((size_t)STRIP_GUARD_ROWS * SNES_WIDTH * 2);
    strip_sub    = malloc((size_t)STRIP_GUARD_ROWS * SNES_WIDTH * 2);
    strip_z      = malloc((size_t)STRIP_GUARD_ROWS * SNES_WIDTH);
    strip_subz   = malloc((size_t)STRIP_GUARD_ROWS * SNES_WIDTH);
    s9x_port_objonline = malloc((size_t)SNES_HEIGHT_EXTENDED * 128);

    GFX.Screen     = strip_screen;
    GFX.SubScreen  = strip_sub;
    GFX.ZBuffer    = strip_z;
    GFX.SubZBuffer = strip_subz;
    return strip_screen && strip_sub && strip_z && strip_subz && s9x_port_objonline;
}

void S9xDeinitDisplay(void) { }
#else
static int trace_blocks; /* unused on this path; keeps main() simple */

bool S9xInitDisplay(void)
{
    const size_t pitch_bytes = (size_t)SNES_WIDTH * 2;
    const size_t z_stride    = pitch_bytes >> 1;

    GFX.Pitch  = pitch_bytes;
    GFX.ZPitch = z_stride;
    GFX.Screen     = malloc(pitch_bytes * SNES_HEIGHT_EXTENDED);
    GFX.SubScreen  = malloc(pitch_bytes * SNES_HEIGHT_EXTENDED);
    GFX.ZBuffer    = malloc(z_stride    * SNES_HEIGHT_EXTENDED);
    GFX.SubZBuffer = malloc(z_stride    * SNES_HEIGHT_EXTENDED);
    return GFX.Screen && GFX.SubScreen && GFX.ZBuffer && GFX.SubZBuffer;
}

void S9xDeinitDisplay(void) { }
#endif

/* ---- frame dump -------------------------------------------------------- */
/* RGB555 (PICO_SNESPLUS_HSTX pixel format): R at bit 10, G at 5, B at 0. */
static void write_ppm(const char *path, const uint16_t *px,
                      int w, int h, int pitch_px)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint16_t p = px[y * pitch_px + x];
            uint8_t rgb[3] = {
                (uint8_t)(((p >> 10) & 31) << 3 | ((p >> 12) & 7)),
                (uint8_t)(((p >>  5) & 31) << 3 | ((p >>  7) & 7)),
                (uint8_t)(( p        & 31) << 3 | ((p >>  2) & 7)),
            };
            fwrite(rgb, 1, 3, f);
        }
    }
    fclose(f);
}

/* The last rendered frame: the whole 320x240 framebuffer on the strip path,
 * the native SNES image (512 wide after hi-res) on the classic one. Shared by
 * the PPM dump and the live window so both always show the same pixels. */
static const uint16_t *frame_pixels(int *w, int *h, int *pitch_px)
{
#if RENDER_TO_FB
    *w = FB_WIDTH;
    *h = FB_HEIGHT;
    *pitch_px = FB_WIDTH;
    return host_fb;
#else
    *w = IPPU.RenderedScreenWidth ? (int)IPPU.RenderedScreenWidth : SNES_WIDTH;
    *h = PPU.ScreenHeight ? PPU.ScreenHeight : SNES_HEIGHT;
    *pitch_px = GFX.Pitch / 2;
    return (const uint16_t *)GFX.Screen;
#endif
}

static void dump_frame(const char *dir, const char *tag, uint32_t frame)
{
    char path[512];
    int w, h, pitch_px;
    const uint16_t *px = frame_pixels(&w, &h, &pitch_px);
    snprintf(path, sizeof path, "%s/%s_f%05u.ppm", dir, tag, frame);
    write_ppm(path, px, w, h, pitch_px);
}

/* ---- scripted MSU-1 driver --------------------------------------------- */
#if ENABLE_MSU1
/* Stands in for the game's MSU-1 driver: select a track, wait out
 * AUDIO_BUSY, then set volume and press play — the sequence qwertymodo's
 * msu1.asm patch uses. Driven through S9xGetPPU/S9xSetPPU on purpose, so the
 * ppu.c register traps are exercised and not just the state machine. */
static int     msu_on;             /* MSU-1 initialised for this run */
static int     msu_track;          /* >0: harness drives it; 0: the game does */
static int     msu_vol = 255;
static int     msu_repeat = 1;
static int     msu_stage;
static int16_t msu_mixbuf[(44100 / 10 + 1) * 2];   /* down to FPS=10 */
static FILE   *msu_audio_out;
static int     msu_peak;
static int     msu_peak_snes;

static void msu_check_identity(void)
{
    char id[7] = {0};
    for (int i = 0; i < 6; i++)
        id[i] = (char)S9xGetPPU((uint16_t)(0x2002 + i));
    uint8_t st = S9xGetPPU(0x2000);
    printf("MSU1 identity $2002-$2007 = \"%s\"  [%s]\n",
           id, strcmp(id, "S-MSU1") == 0 ? "ok" : "FAIL");
    printf("MSU1 status   $2000 = %02x  (revision %d)\n", st, st & 7);
}

/* Exercise the data port: seek via $2000-$2003, then read bytes out of
 * $2001. Prints what the CPU would see so it can be diffed against the
 * .msu file (e.g. `xxd -l 8 rom.msu`). */
static void msu_check_data_track(uint32_t offset, int count)
{
    printf("MSU1 data $2001 @%u:", offset);
    S9xSetPPU((uint8_t)(offset       & 0xff), 0x2000);
    S9xSetPPU((uint8_t)((offset >> 8) & 0xff), 0x2001);
    S9xSetPPU((uint8_t)((offset >> 16) & 0xff), 0x2002);
    S9xSetPPU((uint8_t)((offset >> 24) & 0xff), 0x2003);   /* commits the seek */
    for (int i = 0; i < count; i++)
        printf(" %02x", S9xGetPPU(0x2001));
    printf("\n");
}

static void msu_drive(uint32_t frame)
{
    uint8_t st;
    switch (msu_stage) {
    case 0:
        msu_check_identity();
        msu_check_data_track(0, 8);
        msu_check_data_track(256, 4);
        S9xSetPPU((uint8_t)(msu_track & 0xff), 0x2004);
        S9xSetPPU((uint8_t)(msu_track >> 8),   0x2005);
        printf("MSU1 f%u: selected track %d\n", frame, msu_track);
        msu_stage = 1;
        break;
    case 1:
        st = S9xGetPPU(0x2000);
        if (st & 0x08) {
            printf("MSU1 f%u: TRACK_MISSING (status %02x)\n", frame, st);
            msu_stage = 3;
            break;
        }
        if (st & 0x40)
            break;                        /* still AUDIO_BUSY — keep polling */
        S9xSetPPU((uint8_t)msu_vol, 0x2006);
        S9xSetPPU((uint8_t)(msu_repeat ? 3 : 1), 0x2007);
        printf("MSU1 f%u: AUDIO_BUSY cleared, vol=%d, play%s (status %02x)\n",
               frame, msu_vol, msu_repeat ? "+repeat" : "", S9xGetPPU(0x2000));
        msu_stage = 2;
        break;
    default:
        break;
    }
}

/* Pull one video frame's worth of audio the way core1_mix_task does on
 * device — at the *real-time* rate, which is what makes a below-60 fps run
 * consume more per frame than it refills if the budget is mis-sized.
 * Peaks are taken before and after msu1_mix so the MSU contribution can be
 * told apart from the SNES DSP's own output. */
static void msu_mix_frame(void)
{
    const int frames = (int)((uint64_t)44100 * msu_frame_us / 1000000u);
    harness_mix(msu_mixbuf, frames);
    for (int i = 0; i < frames * 2; i++) {
        int v = msu_mixbuf[i] < 0 ? -msu_mixbuf[i] : msu_mixbuf[i];
        if (v > msu_peak_snes) msu_peak_snes = v;
    }
    msu1_mix(msu_mixbuf, frames);
    for (int i = 0; i < frames * 2; i++) {
        int v = msu_mixbuf[i] < 0 ? -msu_mixbuf[i] : msu_mixbuf[i];
        if (v > msu_peak) msu_peak = v;
    }
    if (msu_audio_out)
        fwrite(msu_mixbuf, sizeof(int16_t), (size_t)frames * 2, msu_audio_out);
#if HARNESS_SDL
    if (live_on)
        hsdl_audio(msu_mixbuf, frames);
#endif
}
#endif /* ENABLE_MSU1 */

/* ---- main --------------------------------------------------------------- */
/* Audio trace (AUDIODBG=<frames between reports>). Mixes one video frame's
 * worth of samples per frame at the real-time rate, exactly the way
 * core1_mix_task does on device, and reports the state that decides whether
 * anything is audible. This is here to reproduce the Tengai "music fades to
 * silence after a fixed time" fault off-hardware: the failure scales with how
 * much mixing actually happens, so a harness that mixes at the right rate
 * should show it too. */
static int16_t adbg_buf[1600 * 2];
static int      adbg_peak;
static uint32_t adbg_mixed;
static FILE    *adbg_audio_out;    /* AUDIO_OUT without MSU-1 */

/* Mix one video frame of audio: 735 samples at 60 fps, 882 for a PAL game at
 * 50. Runs whenever something consumes audio -- AUDIODBG, the live window,
 * or input record/replay -- and not otherwise, so plain headless runs stay
 * exactly as they were. The mixer is part of the emulated machine (the sound
 * driver reads back ENVX/ENDX, which mixing advances), so a recording must
 * be replayed with mixing on exactly as it was recorded. */
static void mix_frame(void)
{
    const int n = 44100 / (Settings.PAL ? 50 : 60);
    harness_mix(adbg_buf, n);
    adbg_mixed += n;
    for (int i = 0; i < n * 2; i++) {
        int v = adbg_buf[i] < 0 ? -adbg_buf[i] : adbg_buf[i];
        if (v > adbg_peak) adbg_peak = v;
    }
    if (adbg_audio_out)
        fwrite(adbg_buf, sizeof(int16_t), (size_t)n * 2, adbg_audio_out);
#if HARNESS_SDL
    if (live_on)
        hsdl_audio(adbg_buf, n);
#endif
}

static void adbg_frame(uint32_t frame, uint32_t every)
{
#if AUDIO_WATCHDOG
    {   /* DSPLOG=<from>,<to>: trace DSP writes across the stall. */
        extern int g_dsp_log_on;
        const char *d = getenv("DSPLOG");
        if (d) {
            uint32_t a = (uint32_t)strtoul(d, NULL, 0);
            const char *c = strchr(d, ',');
            uint32_t b = c ? (uint32_t)strtoul(c + 1, NULL, 0) : a;
            g_dsp_log_on = (frame >= a && frame <= b);
        }
    }
#endif
    mix_frame();
    if (frame % every) return;

#if AUDIO_WATCHDOG
    extern uint32_t g_apu_kon_writes, g_apu_kon_bits;
    static uint32_t pk;
    printf("f%-6u mixed=%-9lu peak=%-6d keyed=%02x ENDX=%02x FLG=%02x "
           "KON(3s)=%-4lu bits=%02x |",
           frame, (unsigned long)adbg_mixed, adbg_peak,
           APU.KeyedChannels, APU.DSP[0x7c], APU.DSP[0x6c],
           (unsigned long)(g_apu_kon_writes - pk), (unsigned)g_apu_kon_bits);
    pk = g_apu_kon_writes; g_apu_kon_bits = 0;
    {   /* Same fields the on-device watchdog prints, so a desktop run and a
         * board run can be compared line for line. */
        extern uint32_t g_apu_port_writes;
        static uint32_t pw;
        printf(" [pw=%-7lu SPC PC=%04x ports=%02x %02x %02x %02x tmr=%x/%x/%x]",
               (unsigned long)(g_apu_port_writes - pw),
               (unsigned)(IAPU.PC - IAPU.RAM),
               APU.OutPorts[0], APU.OutPorts[1], APU.OutPorts[2], APU.OutPorts[3],
               IAPU.RAM[0xfd], IAPU.RAM[0xfe], IAPU.RAM[0xff]);
        pw = g_apu_port_writes;
    }
#else
    printf("f%-6u mixed=%-9lu peak=%-6d keyed=%02x ENDX=%02x |",
           frame, (unsigned long)adbg_mixed, adbg_peak,
           APU.KeyedChannels, APU.DSP[0x7c]);
#endif
    printf(" v0regs:");
    for (int r = 0; r < 8; r++) printf(" %02x", APU.DSP[r]);
    printf(" |");
    for (int v = 0; v < 8; v++)
        printf(" %d:s%d/e%d", v, SoundData.channels[v].state,
               SoundData.channels[v].envx);
    printf("\n");

    /* APUDUMP=<frame>: hex of the SPC700 code the driver is looping in, so the
     * idle loop can be disassembled and its exit condition identified. */
    {
        const char *d = getenv("APUDUMP");
        if (d && frame == (uint32_t)strtoul(d, NULL, 0)) {
            static const uint32_t lo[] = { 0xff20, 0x2390, 0x1300, 0x0980 };
            for (unsigned r = 0; r < sizeof lo / sizeof *lo; r++) {
                for (uint32_t a = lo[r]; a < lo[r] + 0x40; a += 16) {
                    printf("    %04x:", a);
                    for (int i = 0; i < 16; i++) printf(" %02x", IAPU.RAM[a + i]);
                    printf("\n");
                }
                printf("\n");
            }
        }
    }
    fflush(stdout);
    adbg_peak = 0;
}

/* ---- input record / replay (PAD_REC / PAD_PLAY) ------------------------ */
/* A recording is everything the machine was fed from outside: the port-1
 * pad per frame and every reset, as text, one line per change:
 *     <frame> <hexmask>        pad state from this frame on (PAD_MASK bits)
 *     <frame> reset [wram]     soft reset at the start of this frame
 *     <frame> end              the recording stopped before this frame
 * '#' starts a comment. Frames never decrease. Written by PAD_REC from the
 * effective pad (keyboard | PAD_AUTO) and all resets (RESET_AT, F5); read by
 * PAD_PLAY, which replaces keyboard, PAD_AUTO and RESET_AT until "end". A
 * file without "end" (written by hand) never ends: its last mask persists. */
enum { PEV_PAD, PEV_RESET, PEV_RESET_WRAM, PEV_END };
typedef struct { uint32_t frame; int kind; uint32_t mask; } pad_event;

static pad_event *pplay;
static size_t     pplay_n, pplay_i;
static FILE      *prec;
static uint32_t   prec_last;

static const char *base_name(const char *p)
{
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

static int pad_play_load(const char *path, const char *self)
{
    FILE *fp = fopen(path, "r");
    if (!fp) { perror(path); return 0; }
    char line[512];
    size_t cap = 0;
    unsigned ln = 0;
    uint32_t last = 0;
    while (fgets(line, sizeof line, fp)) {
        char *p = line, *e;
        ln++;
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "# binary: ", 10)) {
            /* Warn, don't refuse: replaying on another render path is how a
             * renderer A/B is done, and only a different chip set changes
             * the machine itself. */
            p += 10;
            p[strcspn(p, "\r\n")] = 0;
            if (strcmp(p, base_name(self)))
                fprintf(stderr, "PAD_PLAY: recorded with %s, replaying with %s -- "
                        "exact only if both have the same chips\n", p, base_name(self));
            continue;
        }
        if (*p == '#' || *p == '\n' || *p == '\r' || !*p) continue;
        pad_event ev = { (uint32_t)strtoul(p, &e, 10), PEV_PAD, 0 };
        if (e == p) {
            fprintf(stderr, "%s:%u: expected a frame number\n", path, ln);
            goto bad;
        }
        while (*e == ' ' || *e == '\t') e++;
        if (!strncmp(e, "reset", 5)) {
            ev.kind = strstr(e + 5, "wram") ? PEV_RESET_WRAM : PEV_RESET;
        } else if (!strncmp(e, "end", 3)) {
            ev.kind = PEV_END;
        } else {
            char *e2;
            ev.mask = (uint32_t)strtoul(e, &e2, 16);
            if (e2 == e) {
                fprintf(stderr, "%s:%u: expected a hex pad mask or \"reset\"\n", path, ln);
                goto bad;
            }
        }
        if (ev.frame < last) {
            fprintf(stderr, "%s:%u: frame %u comes after frame %u\n", path, ln,
                    ev.frame, last);
            goto bad;
        }
        last = ev.frame;
        if (pplay_n == cap) {
            cap = cap ? cap * 2 : 256;
            pplay = realloc(pplay, cap * sizeof *pplay);
            if (!pplay) { fprintf(stderr, "PAD_PLAY: out of memory\n"); goto bad; }
        }
        pplay[pplay_n++] = ev;
    }
    fclose(fp);
    printf("PAD_PLAY: %zu events from %s, last at frame %u\n", pplay_n, path, last);
    return 1;
bad:
    fclose(fp);
    return 0;
}

static int pad_rec_open(const char *path, const char *self, const char *rompath)
{
    /* Settings that change the machine must match on replay; list the ones
     * that are set so the replay command can be rebuilt from the file. */
    static const char *const machine_env[] = {
        "SRAM", "MOUSE", "MOUSE_CLICK", "MSU", "MSU_VOL", "MSU_REPEAT", "FPS",
        "RTC_SPEED", "RTC_WALL",
    };
    prec = fopen(path, "w");
    if (!prec) { perror(path); return 0; }
    fprintf(prec, "# pico_snesPlus host-harness input recording\n");
    fprintf(prec, "# binary: %s\n", base_name(self));
    fprintf(prec, "# rom: %s\n", rompath);
    for (size_t i = 0; i < sizeof machine_env / sizeof *machine_env; i++)
        if (getenv(machine_env[i]))
            fprintf(prec, "# env: %s=%s\n", machine_env[i], getenv(machine_env[i]));
    fprintf(prec, "# <frame> <hexmask> | <frame> reset [wram] | <frame> end\n");
    return 1;
}

static void pad_rec_close(uint32_t frames_run)
{
    if (!prec) return;
    fprintf(prec, "%u end\n", frames_run);
    fclose(prec);
    prec = NULL;
}

static void harness_reset(uint32_t frame, int wram, const char *why)
{
    if (wram) {
        memset(Memory.RAM, 0, RAM_SIZE);
        fprintf(stderr, "harness: reset at frame %u (WRAM cleared)%s\n", frame, why);
    } else {
        fprintf(stderr, "harness: soft reset at frame %u (WRAM preserved)%s\n", frame, why);
    }
    S9xReset();
    if (prec) fprintf(prec, "%u reset%s\n", frame, wram ? " wram" : "");
}

/* Cart clock trailer, the same 32 bytes main.cpp appends past the battery:
 * magic ("S7RT" SPC7110 RTC-4513 / "SRTC" Sharp S-RTC), version 1, flags
 * (bit 0: bytes 24-27 hold the board's time at save), the chip's 20 bytes,
 * and a rotate-add checksum over the first 28. RTC_WALL=<epoch seconds>
 * stands in for the board's real-time clock; unset means a board without
 * one, which is what every run did before. */
#include "srtc.h"
#define RTC_TRAILER_SIZE 32

static const char *rtc_trailer_magic(void)
{
#if ENABLE_SPC7110
    if (Settings.SPC7110RTC) return "S7RT";
#endif
    if (Settings.SRTC) return "SRTC";
    return NULL;
}

static uint32_t rtc_trailer_sum(const uint8_t *t)
{
    uint32_t sum = 0;
    for (int i = 0; i < RTC_TRAILER_SIZE - 4; i++)
        sum = (sum << 1) + (sum >> 31) + t[i];
    return sum;
}

static void rtc_trailer_build(uint8_t *t, const char *magic, uint64_t wall)
{
    memset(t, 0, RTC_TRAILER_SIZE);
    memcpy(t, magic, 4);
    t[4] = 1;
#if ENABLE_SPC7110
    if (Settings.SPC7110RTC)
        S9xSPC7110RTCExport(t + 8);
    else
#endif
        S9xSRTCExport(t + 8);
    if (wall) {
        uint32_t stamp = (uint32_t)wall;
        t[5] |= 1;
        t[24] = (uint8_t)stamp;         t[25] = (uint8_t)(stamp >> 8);
        t[26] = (uint8_t)(stamp >> 16); t[27] = (uint8_t)(stamp >> 24);
    }
    uint32_t sum = rtc_trailer_sum(t);
    t[28] = (uint8_t)sum;         t[29] = (uint8_t)(sum >> 8);
    t[30] = (uint8_t)(sum >> 16); t[31] = (uint8_t)(sum >> 24);
}

static int rtc_trailer_valid(const uint8_t *t, const char *magic)
{
    if (memcmp(t, magic, 4) != 0 || t[4] != 1) return 0;
    uint32_t sum = rtc_trailer_sum(t);
    return t[28] == (uint8_t)sum && t[29] == (uint8_t)(sum >> 8) &&
           t[30] == (uint8_t)(sum >> 16) && t[31] == (uint8_t)(sum >> 24);
}

/* main.cpp's snes_rtc_elapsed: seconds the board was off, 0 when unknown. */
static uint32_t rtc_trailer_elapsed(const uint8_t *t, uint64_t wall)
{
    if (!(t[5] & 1) || !wall) return 0;
    uint32_t stamp = (uint32_t)t[24] | ((uint32_t)t[25] << 8) |
                     ((uint32_t)t[26] << 16) | ((uint32_t)t[27] << 24);
    uint32_t n = (uint32_t)wall;
    if (stamp == 0 || n <= stamp) return 0;
    uint32_t d = n - stamp, max = 100u * 366u * 24u * 3600u;
    return d > max ? max : d;
}

/* main.cpp's snes_rtc_seed: a cart with no clock yet starts at the board's.
 * time_only: a restored clock that is only behind (SPC7110 control registers kept). */
static void rtc_seed(uint64_t wall, int time_only)
{
    if (!wall) return;
    time_t w = (time_t)wall;
    struct tm t;
    gmtime_r(&w, &t);
#if ENABLE_SPC7110
    if (Settings.SPC7110RTC) {
        if (time_only)
            S9xSPC7110RTCSetTime(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                                 t.tm_hour, t.tm_min, t.tm_sec, t.tm_wday);
        else
            S9xSPC7110RTCSeed(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                              t.tm_hour, t.tm_min, t.tm_sec, t.tm_wday);
    } else
#endif
    if (Settings.SRTC)
        S9xSRTCSeed(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    else
        return;
    printf("SRAM: cart clock seeded from RTC_WALL %04d-%02d-%02d %02d:%02d:%02d\n",
           t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
}

static void rtc_trailer_import(const uint8_t *t, uint64_t wall)
{
    uint32_t elapsed = rtc_trailer_elapsed(t, wall);
#if ENABLE_SPC7110
    if (Settings.SPC7110RTC)
        S9xSPC7110RTCImport(t + 8, elapsed);
    else
#endif
        S9xSRTCImport(t + 8, elapsed);
    /* main.cpp: a trailer without the board's time (an older build) is behind
     * by an unknown amount; with a board clock, take the board's time, unless
     * the game had stopped the clock. */
    const uint8_t *chip = t + 8;
#if ENABLE_SPC7110
    int stopped = Settings.SPC7110RTC ? ((chip[13] & 1) || (chip[15] & 3)) : !chip[1];
#else
    int stopped = !chip[1];
#endif
    if (!(t[5] & 1) && wall && !stopped) {
        printf("SRAM: %.4s clock saved without the board's time\n", (const char *)t);
        rtc_seed(wall, 1);
        return;
    }
    printf("SRAM: %.4s clock restored, %u s on since the save\n", (const char *)t, elapsed);
}

int main(int argc, char **argv)
{
    live_on = getenv("LIVE") && atoi(getenv("LIVE"));
#if !HARNESS_SDL
    if (live_on) {
        fprintf(stderr, "%s: built without SDL2, so LIVE=1 is not available.\n"
                "Install libsdl2-dev and rerun tools/host-harness/build.sh.\n", argv[0]);
        return 2;
    }
#endif
    if (argc < (live_on ? 2 : 5)) {
        fprintf(stderr,
            "usage: %s <rom> <outdir> <tag> <maxframe> [dumpstep] [dumpfrom]\n"
            "       LIVE=1 %s <rom> [outdir] [tag] [maxframe] [dumpstep] [dumpfrom]\n"
            "env:   TRACE_FROM=<frame>  trace strip chunks + PPU regs\n"
            "       MOUSE=1            attach a scripted SNES Mouse (circling cursor)\n"
            "       MOUSE_CLICK=<f>    hold left button frames [f,f+10)\n"
            "       MSU=<track>        MSU-1 build only: play <rom>-<track>.pcm;\n"
            "                          MSU=0 initialises it and lets the ROM drive\n"
            "       MSU_VOL=<0-255>    MSU-1 volume  (default 255)\n"
            "       MSU_REPEAT=<0|1>   MSU-1 repeat  (default 1)\n"
            "       AUDIO_OUT=<path>   dump the mixed 44.1 kHz s16 stereo stream\n"
            "                          (needs MSU, AUDIODBG, LIVE or PAD_REC/PAD_PLAY)\n"
            "       FPS=<10-60>        model a game running below 60 fps\n"
            "       LIVE=1             window + audio + keyboard, real time (SDL2 build)\n"
            "       SCALE=<n>          LIVE window scale (default 3)\n"
            "       MUTE=1             LIVE without audio output\n"
            "       PAD_REC=<file>     record pad + resets per frame\n"
            "       PAD_PLAY=<file>    replay a PAD_REC recording\n",
            argv[0], argv[0]);
        return 2;
    }
    /* Live mode defaults: dumps land in the current directory as live_f*.ppm,
     * the run lasts until the window is closed, and only F12 dumps a frame
     * unless a dumpstep is given. */
    const char *rompath = argv[1];
    const char *outdir  = argc > 2 ? argv[2] : ".";
    const char *tag     = argc > 3 ? argv[3] : "live";
    uint32_t maxframe   = argc > 4 ? (uint32_t)strtoul(argv[4], NULL, 0) : UINT32_MAX - 1;
    uint32_t dumpstep   = argc > 5 ? (uint32_t)strtoul(argv[5], NULL, 0) : (live_on ? 0 : 1);
    uint32_t dumpfrom   = argc > 6 ? (uint32_t)strtoul(argv[6], NULL, 0) : 0;

    FILE *f = fopen(rompath, "rb");
    if (!f) { perror(rompath); return 1; }
    fseek(f, 0, SEEK_END);
    long romsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *rom = malloc((size_t)romsize + 0x200);
    if (fread(rom, 1, (size_t)romsize, f) != (size_t)romsize) {
        fprintf(stderr, "short read\n"); return 1;
    }
    fclose(f);

    /* Settings — identical to main.cpp snes9x_setup_settings(). */
    memset(&Settings, 0, sizeof(Settings));
    Settings.CyclesPercentage  = 100;
    Settings.H_Max             = SNES_CYCLES_PER_SCANLINE;
    Settings.HBlankStart       = (256 * Settings.H_Max) / SNES_HCOUNTER_MAX;
    Settings.FrameTimePAL      = 20000;
    Settings.FrameTimeNTSC     = 16667;
    Settings.ControllerOption  = SNES_JOYPAD;
    Settings.SoundPlaybackRate = 44100;
    Settings.SoundInputRate    = 44100;
    Settings.SoundBufferSize   = 1024;
    Settings.SoundMixInterval  = 0;
    Settings.InterpolatedSound = false;
    Settings.DisableSoundEcho  = false;
    Settings.Mute              = false;
    Settings.APUEnabled        = true;
    Settings.Shutdown          = true;

    const char *me = getenv("MOUSE");
    mouse_enabled = me && atoi(me);
    if (mouse_enabled) {
        const char *e;
        /* InitROM does MouseMaster = Mouse, so Mouse is the one to set. */
        Settings.Mouse = true;
        if ((e = getenv("MOUSE_CLICK"))) mouse_click = (uint32_t)strtoul(e, NULL, 0);
    }

    if (!S9xInitAPU())    { fprintf(stderr, "APU init failed\n");    return 1; }
    if (!S9xInitMemory()) { fprintf(stderr, "Memory init failed\n"); return 1; }
    if (!S9xInitSound(0, 0)) { fprintf(stderr, "Sound init failed\n"); return 1; }
    S9xSetPlaybackRate(44100);

    Memory.ROM           = rom;
    Memory.ROM_AllocSize = (uint32_t)romsize;
    Memory.ROM_Offset    = 0;
    if (!LoadROM(NULL))   { fprintf(stderr, "LoadROM failed\n"); return 1; }
    S9xReset();
    /* Reset always lands on SNES_JOYPAD; on device host_tick() flips the
     * live controller when a USB mouse is present — mimic that here. */
    if (mouse_enabled)
        IPPU.Controller = SNES_MOUSE;

    /* Cart battery SRAM, the same shape as main.cpp's snes_load_sram: the
     * real battery size is Memory.SRAMMask+1, and a shorter file is read as
     * far as it goes. Loaded after S9xReset, which does not clear SRAM.
     *
     * This is not optional for SPC7110 carts. Hudson's built-in "SPC7110 CHECK
     * PROGRAM" records its progress in cart SRAM: a blank battery gets stage 1
     * ("PUSH A BUTTON"), then a reset gets stage 2 ("PUSH B BUTTON"), and only
     * once both are recorded does the game boot. With SRAM starting at zero
     * every run the harness can never reach the game.
     *   SRAM=<file>      load this save before the first frame
     *   SRAM_OUT=<file>  write SRAM back out when the run ends
     *   RTC_WALL=<epoch> the board's real-time clock at load, in seconds
     *                    (local time counted as UTC, like the device). At
     *                    save it has advanced by the frames run / 60. */
    const uint64_t rtc_wall = getenv("RTC_WALL") ? strtoull(getenv("RTC_WALL"), NULL, 0) : 0;
    {
        const char *rtc_magic = rtc_trailer_magic();
        int rtc_restored = 0;
        /* main.cpp hard-resets the S-RTC before every load: its state is a
         * global that outlives a ROM change. */
        if (Settings.SRTC)
            S9xHardResetSRTC();
        const char *sp = getenv("SRAM");
        if (sp && Memory.SRAMSize) {
            size_t sz = (size_t)Memory.SRAMMask + 1;
            FILE *sf = fopen(sp, "rb");
            if (sf) {
                size_t n = fread(Memory.SRAM, 1, sz, sf);
                /* The clock trailer main.cpp appends past the battery. The
                 * SPC7110 cart's own MODE 2 diagnostic has an "RTC BACKUP"
                 * test that checks the clock survived the power cycle, so
                 * without this the harness reports NG where the device passes. */
                if (rtc_magic) {
                    uint8_t tr[RTC_TRAILER_SIZE];
                    if (fread(tr, 1, sizeof(tr), sf) == sizeof(tr) &&
                        rtc_trailer_valid(tr, rtc_magic)) {
                        rtc_trailer_import(tr, rtc_wall);
                        rtc_restored = 1;
                    }
                }
                fclose(sf);
                printf("SRAM: loaded %zu of %zu bytes from %s\n", n, sz, sp);
            } else {
                fprintf(stderr, "SRAM: cannot open %s\n", sp);
            }
        }
        if (rtc_magic && !rtc_restored)
            rtc_seed(rtc_wall, 0);
    }

    if (!S9xInitDisplay()) { fprintf(stderr, "Display init failed\n"); return 1; }
    if (!S9xInitGFX())     { fprintf(stderr, "GFX init failed\n");     return 1; }

    printf("ROM: %s  PAL=%d  size=%ld\n", Memory.ROMName, Settings.PAL, romsize);

#if ENABLE_MSU1
    {
        const char *e = getenv("MSU");
        if (e) {
            /* Same derivation as the device: strip at the last '.' of the
             * full path, then look for <base>.msu / <base>-<n>.pcm. */
            char *dot;
            strncpy(msu_base, rompath, sizeof msu_base - 1);
            dot = strrchr(msu_base, '.');
            if (dot) *dot = 0;
            msu_track = atoi(e);
            if ((e = getenv("MSU_VOL")))    msu_vol    = atoi(e);
            if ((e = getenv("MSU_REPEAT"))) msu_repeat = atoi(e);
            if ((e = getenv("FPS"))) {
                int fps = atoi(e);
                if (fps >= 10 && fps <= 60) msu_frame_us = 1000000u / (uint32_t)fps;
                printf("MSU1: modelling %u fps (%u us/frame)\n",
                       1000000u / msu_frame_us, msu_frame_us);
            }
            if (!msu1_init()) {
                fprintf(stderr, "MSU1: no pack for \"%s\" (.msu / -1.pcm)\n", msu_base);
            } else {
                msu_on = 1;
                if ((e = getenv("AUDIO_OUT"))) {
                    msu_audio_out = fopen(e, "wb");
                    if (!msu_audio_out) perror(e);
                }
                if (msu_track <= 0)
                    printf("MSU1: game-driven (MSU=0) — the ROM's own driver "
                           "writes $2000-$2007\n");
            }
        }
    }
#endif

    const char *tr = getenv("TRACE_FROM");
    uint32_t trace_from = tr ? (uint32_t)strtoul(tr, NULL, 0) : UINT32_MAX;

    /* Scripted pad: PAD="600:start,900:a" holds a button for PAD_HOLD frames
     * (default 8) starting at the given frame. Games that wait on a "press
     * Start" prompt need this to get past their own front end. PAD_AUTO=n
     * instead taps Start+A every n frames, which is enough to walk a boot
     * self-test or a title screen without scripting each press. */
    uint32_t pad_auto = getenv("PAD_AUTO") ? (uint32_t)atoi(getenv("PAD_AUTO")) : 0;
    uint32_t pad_hold = getenv("PAD_HOLD") ? (uint32_t)atoi(getenv("PAD_HOLD")) : 8;
    /* Nothing is pressed before PAD_FROM. This matters more than it looks:
     * holding a button at power-on is how Hudson's SPC7110 carts enter their
     * built-in "SPC7110 CHECK PROGRAM" diagnostic, which ends at "POWER OFF
     * PLEASE" and never reaches the game. Tapping from frame 0 puts every
     * SPC7110 cart into that screen. Default 240 = ~4 s of untouched boot. */
    uint32_t pad_from = getenv("PAD_FROM") ? (uint32_t)atoi(getenv("PAD_FROM")) : 240;
    /* Which buttons to tap. Default Start alone: pressing several at once is
     * how these carts' diagnostic mode is invoked, so B+Start+A drops you
     * into "SPC7110 CHECK PROGRAM" instead of past the title screen.
     * Bit order (bit15..bit4): B Y Sel Sta Up Dn Lf Rt A X L R. */
    uint32_t pad_mask = getenv("PAD_MASK")
                      ? (uint32_t)strtoul(getenv("PAD_MASK"), NULL, 0) : 0x1000u;

    /* RESET_AT=<frame> issues a soft reset, the way the user would hit the
     * console's reset button. Memory.SRAM survives S9xReset, which is the
     * point: Hudson's SPC7110 carts run their built-in "SPC7110 CHECK
     * PROGRAM" on a cold boot with uninitialised cart SRAM and finish with
     * "RESET THE SYSTEM." / "POWER OFF PLEASE". Without a reset (or a
     * persistent .srm) the harness never reaches the game at all. */
    uint32_t reset_at[8]; int reset_n = 0;
    if (getenv("RESET_AT")) {
        const char *q = getenv("RESET_AT");
        while (*q && reset_n < 8) {
            reset_at[reset_n++] = (uint32_t)strtoul(q, (char **)&q, 0);
            while (*q == ',' || *q == ' ') q++;
        }
    }

#if ENABLE_SPC7110
    /* Virtual clock for the RTC-4513, the way main.cpp feeds it time_us_64().
     * Without this the cart's clock stands still, so everything it drives --
     * on Tengai Makyou Zero that is day/night, and the music that changes with
     * it -- never happens, and the harness silently exercises far less of the
     * game than the device does. RTC_SPEED multiplies the rate so a full
     * in-game day fits in a run instead of taking 24 hours. */
    uint64_t s7_vclock_us = 0;
    uint32_t rtc_speed = getenv("RTC_SPEED") ? (uint32_t)atoi(getenv("RTC_SPEED")) : 1;
#endif

    /* PAD_UNTIL: stop the automated presses at this frame. The SPC7110 carts'
     * check program re-enters MODE 1 if a button is held at reset, so a
     * multi-stage run must go quiet before each RESET_AT. */
    uint32_t pad_until = getenv("PAD_UNTIL") ? (uint32_t)strtoul(getenv("PAD_UNTIL"), NULL, 0)
                                             : 0xffffffffu;

    uint32_t adbg_every = getenv("AUDIODBG") ? (uint32_t)atoi(getenv("AUDIODBG")) : 0;
    /* FRAME_US=<path>: host microseconds per S9xMainLoop, one "frame us" line
     * each. Absolute values are the desktop's, but a frame that costs several
     * times its neighbours here is a frame worth looking at on the device. */
    FILE *frame_us_log = getenv("FRAME_US") ? fopen(getenv("FRAME_US"), "w") : NULL;

    /* PAD_PLAY replays a PAD_REC recording: until the recording's "end" line
     * it supplies all input, and keyboard, PAD_AUTO and RESET_AT are ignored;
     * after it, they take over (so a live replay hands control back to you). */
    const char *pad_play_path = getenv("PAD_PLAY");
    const char *pad_rec_path  = getenv("PAD_REC");
    int pad_playing = 0;
    if (pad_play_path) {
        if (!pad_play_load(pad_play_path, argv[0])) return 1;
        pad_playing = 1;
        if (pad_auto || reset_n)
            printf("PAD_PLAY: the recording supplies the input; PAD_AUTO and "
                   "RESET_AT wait until it ends\n");
    }
    if (pad_rec_path && !pad_rec_open(pad_rec_path, argv[0], rompath)) return 1;
    /* Mix every frame whenever audio is consumed: see mix_frame(). */
    const int mix_always = live_on || pad_play_path || pad_rec_path;
#if ENABLE_MSU1
    const int msu_mixes = msu_on;   /* msu_mix_frame() owns the mixer then */
#else
    const int msu_mixes = 0;
#endif

    /* AUDIO_OUT on an ordinary run: dump the stream mix_frame() produces.
     * (With MSU-1 active the MSU path owns AUDIO_OUT and the mix instead.) */
    if ((adbg_every || mix_always) && getenv("AUDIO_OUT") && !msu_mixes) {
        adbg_audio_out = fopen(getenv("AUDIO_OUT"), "wb");
        if (!adbg_audio_out) perror(getenv("AUDIO_OUT"));
    }

#if HARNESS_SDL
    if (live_on) {
        /* Frame period for timer pacing (no audio device). With audio the
         * samples mixed per frame set the pace, which comes to the same. */
        uint32_t frame_us = Settings.PAL ? 20000 : 16667;
#if ENABLE_MSU1
        if (msu_on) frame_us = msu_frame_us;
#endif
        const char *sc = getenv("SCALE");
        const char *mu = getenv("MUTE");
        char title[96];
        snprintf(title, sizeof title, "%.*s (%s)", ROM_NAME_LEN, Memory.ROMName,
                 base_name(argv[0]));
        if (!hsdl_init(title, sc ? atoi(sc) : 3, !(mu && atoi(mu)), frame_us))
            return 1;
    }
    uint32_t live_pad = 0;
    int live_reset = 0;
#endif

#if ENABLE_SDD1 && SDD1_STATS
    /* Per-frame decompression load: the device does all of it synchronously
     * inside the $420B write on core0, so the worst frame is the budget. */
    uint32_t sdd1_frame_max = 0, sdd1_frame_max_at = 0, sdd1_busy_frames = 0;
    uint32_t sdd1_dframe_max = 0, sdd1_dframe_max_at = 0;
#endif
#if ENABLE_SDD1 && SDD1_STATS
    uint32_t sdd1_tr_from = 0xffffffffu, sdd1_tr_to = 0;
    if (getenv("SDD1_TRACE")) {
        const char *t = getenv("SDD1_TRACE"), *c = strchr(t, ',');
        sdd1_tr_from = (uint32_t)strtoul(t, NULL, 0);
        sdd1_tr_to   = c ? (uint32_t)strtoul(c + 1, NULL, 0) : sdd1_tr_from;
    }
#endif
    uint32_t auto_pad = 0, play_pad = 0, frames_run = 0;
    for (uint32_t frame = 0; frame <= maxframe; frame++) {
#if ENABLE_SDD1 && SDD1_STATS
        uint32_t sdd1_bytes_before = sdd1_stats.bytes;
        uint32_t sdd1_dbytes_before = sdd1_stats.decomp_bytes;
        sdd1_trace = (frame >= sdd1_tr_from && frame <= sdd1_tr_to);
        if (sdd1_trace && sdd1_stats.bytes == sdd1_bytes_before)
            printf("frame %u\n", frame);
#endif
#if ENABLE_SPC7110
        s7_vclock_us += (uint64_t)16667 * rtc_speed;
        S9xSPC7110RTCTick(s7_vclock_us);
#endif
        while (pad_playing && pplay_i < pplay_n && pplay[pplay_i].frame <= frame) {
            const pad_event *ev = &pplay[pplay_i++];
            if (ev->kind == PEV_PAD) {
                play_pad = ev->mask;
            } else if (ev->kind == PEV_END) {
                pad_playing = 0;
                printf("PAD_PLAY: recording ended at frame %u%s\n", frame,
                       live_on ? ", the keyboard has control" : "");
                fflush(stdout);
            } else {
                harness_reset(frame, ev->kind == PEV_RESET_WRAM, " (PAD_PLAY)");
            }
        }
        if (!pad_playing) {
            for (int ri = 0; ri < reset_n; ri++)
                if (frame == reset_at[ri])
                    harness_reset(frame, getenv("RESET_WRAM") != NULL, "");
#if HARNESS_SDL
            if (live_reset)
                harness_reset(frame, 0, " (F5)");
#endif
        }
#if HARNESS_SDL
        live_reset = 0;
#endif
        if (pad_auto && frame >= pad_from && frame <= pad_until) {
            /* SNES bit order (bit15..bit4): B Y Sel Sta Up Dn Lf Rt A X L R */
            uint32_t phase = (frame - pad_from) % pad_auto;
            auto_pad = (phase < pad_hold) ? pad_mask : 0;
        }
#if HARNESS_SDL
        harness_pad0 = pad_playing ? play_pad : (auto_pad | live_pad);
#else
        harness_pad0 = pad_playing ? play_pad : auto_pad;
#endif
        if (prec && harness_pad0 != prec_last) {
            fprintf(prec, "%u %04x\n", frame, harness_pad0);
            prec_last = harness_pad0;
        }
        mouse_frame = frame;
        IPPU.RenderThisFrame = true;
        trace_blocks = (frame >= trace_from);
        if (trace_blocks) fprintf(stderr, "frame %u:\n", frame);
        struct timespec ft0, ft1;
        if (frame_us_log) clock_gettime(CLOCK_MONOTONIC, &ft0);
        S9xMainLoop();
        if (frame_us_log) {
            clock_gettime(CLOCK_MONOTONIC, &ft1);
            fprintf(frame_us_log, "%u %ld\n", frame,
                    (long)((ft1.tv_sec - ft0.tv_sec) * 1000000L + (ft1.tv_nsec - ft0.tv_nsec) / 1000));
        }
#if ENABLE_SDD1 && SDD1_STATS
        {
            uint32_t b  = sdd1_stats.bytes - sdd1_bytes_before;
            uint32_t db = sdd1_stats.decomp_bytes - sdd1_dbytes_before;
            if (b) sdd1_busy_frames++;
            if (b > sdd1_frame_max) { sdd1_frame_max = b; sdd1_frame_max_at = frame; }
            if (db > sdd1_dframe_max) { sdd1_dframe_max = db; sdd1_dframe_max_at = frame; }
        }
#endif
        if (frame >= trace_from)
            fprintf(stderr,
                "  regs: BGMode=%d 2133=%02x 2130=%02x 2131=%02x "
                "TM=%02x TS=%02x 2105=%02x H=%d\n",
                PPU.BGMode, Memory.FillRAM[0x2133], Memory.FillRAM[0x2130],
                Memory.FillRAM[0x2131], Memory.FillRAM[0x212c],
                Memory.FillRAM[0x212d], Memory.FillRAM[0x2105],
                PPU.ScreenHeight);
#if ENABLE_MSU1
        if (msu_on) {
            msu_vclock_us += msu_frame_us;   /* one frame of wall time passed */
            if (msu_track > 0)
                msu_drive(frame);   /* stand in for the game's register writes */
            msu1_pump();            /* core0's end-of-frame SD refill */
            msu_mix_frame();        /* core1's mixer */
        }
#endif
        if (!msu_mixes) {       /* else msu_mix_frame() already drained the mixer */
            if (adbg_every)
                adbg_frame(frame, adbg_every);
            else if (mix_always)
                mix_frame();
        }
        if (dumpstep && frame >= dumpfrom && (frame - dumpfrom) % dumpstep == 0)
            dump_frame(outdir, tag, frame);
        frames_run = frame + 1;
#if HARNESS_SDL
        if (live_on) {
            int w, h, pitch_px, live_quit = 0;
            const uint16_t *px = frame_pixels(&w, &h, &pitch_px);
            hsdl_present(px, w, h, pitch_px);
            /* Input for the next frame. While paused this keeps polling, so F12
             * still dumps the frame on screen and N runs exactly one more. */
            for (;;) {
                int ev = 0;
                live_pad = hsdl_poll(&ev);
                if (ev & HSDL_EV_DUMP) {
                    dump_frame(outdir, tag, frame);
                    printf("LIVE: frame %u dumped to %s/%s_f%05u.ppm\n",
                           frame, outdir, tag, frame);
                    fflush(stdout);
                }
                if (ev & HSDL_EV_RESET) live_reset = 1;
                if (ev & HSDL_EV_QUIT) { live_quit = 1; break; }
                hsdl_status(frame);
                if (!hsdl_paused() || (ev & HSDL_EV_STEP)) break;
                hsdl_idle();
            }
            if (live_quit) break;
            hsdl_pace();
        }
#endif
    }
#if HARNESS_SDL
    if (live_on) hsdl_quit();
#endif
    pad_rec_close(frames_run);
#if ENABLE_MSU1
    if (msu_on) {
        msu1_stats_report();
        printf("MSU1: peak SNES-only = %d, peak SNES+MSU = %d  [%s]\n",
               msu_peak_snes, msu_peak,
               msu_peak > msu_peak_snes + 256 ? "MSU audio present"
                                              : "no MSU contribution — check the pack");
        if (msu_audio_out) fclose(msu_audio_out);
        msu1_deinit();
    }
#endif
#if ENABLE_SDD1 && SDD1_STATS
    if (Settings.SDD1) {
        printf("SDD1: transfers = %u (%u from cache)  bytes requested = %u  "
               "decompressed = %u (%.1f %% from cache)  largest transfer = %u\n",
               sdd1_stats.stages, sdd1_stats.hit_stages, sdd1_stats.bytes,
               sdd1_stats.decomp_bytes,
               sdd1_stats.bytes ? 100.0 * (sdd1_stats.bytes - sdd1_stats.decomp_bytes)
                                  / sdd1_stats.bytes : 0.0,
               sdd1_stats.max_transfer);
        printf("SDD1: decompressions by bitplane type 0/1/2/3 = %u/%u/%u/%u\n",
               sdd1_stats.mode_count[0], sdd1_stats.mode_count[1],
               sdd1_stats.mode_count[2], sdd1_stats.mode_count[3]);
        printf("SDD1: frames with a transfer = %u of %u  worst frame requested %u bytes "
               "(frame %u), decompressed %u (frame %u)  avg requested per busy frame = %u\n",
               sdd1_busy_frames, frames_run, sdd1_frame_max, sdd1_frame_max_at,
               sdd1_dframe_max, sdd1_dframe_max_at,
               sdd1_busy_frames ? sdd1_stats.bytes / sdd1_busy_frames : 0);
        printf("SDD1: bank writes = %u  pages selected = 0x%04x  "
               "armed-but-ignored DMAs = %u\n",
               sdd1_stats.bank_writes, sdd1_stats.pages_seen,
               sdd1_stats.ignored_armed);
        printf("SDD1: bank register value bits seen: $4804=%02x $4805=%02x $4806=%02x $4807=%02x\n",
               sdd1_stats.bank_or[0], sdd1_stats.bank_or[1],
               sdd1_stats.bank_or[2], sdd1_stats.bank_or[3]);
        printf("SDD1: register reads:");
        for (int i = 0; i < 8; i++)
            if (sdd1_stats.reg_reads[i])
                printf(" %04x:%u", 0x4800 + i, sdd1_stats.reg_reads[i]);
        printf("\n");
    }
#endif
#if ENABLE_SPC7110 && SPC7110_STATS
    if (Settings.SPC7110) {
        printf("SPC7110: mmio r/w = %u/%u  window($d0-$ff) = %u  "
               "FIFO bytes = %u\n",
               spc7110_stats.mmio_reads, spc7110_stats.mmio_writes,
               spc7110_stats.window_reads, spc7110_stats.fifo_reads);
        printf("SPC7110: decomp_init = %u (mode0 %u, mode1 %u, mode2 %u)  "
               "max seek index = %u\n",
               spc7110_stats.decomp_inits, spc7110_stats.mode_inits[0],
               spc7110_stats.mode_inits[1], spc7110_stats.mode_inits[2],
               spc7110_stats.max_seek_index);
        printf("SPC7110: register reads:");
        for (int i = 0; i < 0x43; i++)
            if (spc7110_stats.reg_reads[i])
                printf(" %04x:%u", 0x4800 + i, spc7110_stats.reg_reads[i]);
        printf("\n");
        printf("SPC7110: register writes:");
        for (int i = 0; i < 0x43; i++)
            if (spc7110_stats.reg_writes[i])
                printf(" %04x:%u", 0x4800 + i, spc7110_stats.reg_writes[i]);
        printf("\n");
    }
#endif
    {
        const char *so = getenv("SRAM_OUT");
        if (so && Memory.SRAMSize) {
            size_t sz = (size_t)Memory.SRAMMask + 1;
            FILE *sf = fopen(so, "wb");
            if (sf) {
                fwrite(Memory.SRAM, 1, sz, sf);
                const char *rtc_magic = rtc_trailer_magic();
                if (rtc_magic) {
                    uint8_t tr[RTC_TRAILER_SIZE];
                    rtc_trailer_build(tr, rtc_magic, rtc_wall ? rtc_wall + frames_run / 60 : 0);
                    fwrite(tr, 1, sizeof(tr), sf);
                    printf("SRAM: %.4s clock trailer appended\n", rtc_magic);
                }
                fclose(sf);
                printf("SRAM: wrote %zu bytes to %s\n", sz, so);
            } else {
                fprintf(stderr, "SRAM: cannot write %s\n", so);
            }
        }
    }
    printf("done: %u frames\n", frames_run);
    if (frame_us_log) fclose(frame_us_log);
    if (adbg_audio_out) fclose(adbg_audio_out);
    return 0;
}
