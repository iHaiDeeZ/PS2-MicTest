// mic-test (PS2): is there a USB microphone, and does sound come in? Loads usbd and mic-test's own IOP driver
// (iop/mictest.c), then shows what the driver found, the input level and the waveform, ten times a second.
// Runs on a PS2, in PCSX2, and in DawnStation's Core 77 (PCSX2), which emulates SingStar's microphone or a
// Logitech headset on the PS4's microphone.
#include <debug.h>
#include <stdarg.h>
#include <iopcontrol.h>
#include <audsrv.h>
#include <kernel.h>
#include <libpad.h>
#include <loadfile.h>
#include <math.h>
#include <sbv_patches.h>
#include <sifrpc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "../common/mictest_rpc.h"

#ifndef MICTEST_VERSION
#define MICTEST_VERSION "00.00"
#endif

extern unsigned char usbd_irx[];
extern unsigned int size_usbd_irx;
extern unsigned char mictest_irx[];
extern unsigned int size_mictest_irx;
extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

static u8 status_buf[MICTEST_STATUS_SIZE] __attribute__((aligned(64)));
static SifRpcClientData_t client __attribute__((aligned(64)));
static u8 stream_buf[MICTEST_STREAM_SIZE] __attribute__((aligned(64)));
static char pad_buf[256] __attribute__((aligned(64)));

// ---- the loopback: the mic's samples played on the PS2's own sound output (audsrv) ----
static int audio_ok, loopback = 1, play_rate, pad_ok, last_buttons;
static unsigned played, skipped;
static int last_queued, last_play;

static void audio_format(int rate)
{
    struct audsrv_fmt_t f;
    f.bits = 16;
    f.freq = rate;
    f.channels = 1;
    {
        int rc = audsrv_set_format(&f);
        audio_ok = rc == 0;
        printf("mictest-ee: audsrv_set_format(%d Hz, 16-bit mono) = %d (%s)\n", rate, rc, audsrv_get_error_string());
    }
    play_rate = rate;
}

// one round: the new samples to the speakers, and the pad (X: loopback on / off)
static void pump(void)
{
    const mictest_stream_t *m = (const mictest_stream_t *)stream_buf;
    SifCallRpc(&client, 1, 0, NULL, 0, stream_buf, MICTEST_STREAM_SIZE, NULL, NULL);
    if (m->count > 0 && m->rate > 0) {
        if (m->rate != play_rate)
            audio_format(m->rate);
        // at most 1/5 s waiting to be played: a late EE drops audio instead of lagging behind
        last_queued = audio_ok ? audsrv_queued() : -1;
        if (audio_ok && loopback && last_queued < m->rate * 2 / 5) {
            last_play = audsrv_play_audio((const char *)m->s, m->count * 2);
            played += m->count;
        } else
            skipped += m->count;
    }
    if (pad_ok) {
        struct padButtonStatus b;
        int state = padGetState(0, 0);
        if ((state == PAD_STATE_STABLE || state == PAD_STATE_FINDCTP1) && padRead(0, 0, &b) != 0) {
            int now = 0xffff ^ b.btns, pressed = now & ~last_buttons;
            last_buttons = now;
            if (pressed & PAD_CROSS)
                loopback = !loopback;
        }
    }
}

#define COLS 78

static void line(int y, const char *fmt, ...)
{
    char s[256];
    int n;
    va_list ap;
    va_start(ap, fmt);
    n = vsnprintf(s, sizeof(s), fmt, ap);
    va_end(ap);
    if (n < 0)
        n = 0;
    while (n < COLS && n < (int)sizeof(s) - 1)
        s[n++] = ' ';
    s[COLS] = 0;
    scr_setXY(1, y);
    scr_printf("%s", s);
}

static int load(const char *name, void *buf, unsigned size, int y)
{
    int res = 0, id = SifExecModuleBuffer(buf, size, 0, NULL, &res);
    line(y, "load %-8s id %d, result %d%s", name, id, res, id < 0 ? "   <- FAILED" : "");
    return id;
}

static const char *state_name(int s)
{
    switch (s) {
    case MT_WAITING: return "waiting for a USB microphone";
    case MT_SETUP: return "setting the microphone up";
    case MT_STREAMING: return "STREAMING";
    case MT_FAILED: return "SET UP FAILED";
    case MT_GONE: return "unplugged";
    }
    return "?";
}

static double db(int v)
{
    return v > 0 ? 20.0 * log10(v / 32767.0) : -96.0;
}

int main(void)
{
    int hold = 0, hold_ticks = 0, y, i, tick = 0;
    unsigned last_samples = 0;
    char bar[COLS + 1], wave[8][65];

    SifInitRpc(0);
    while (!SifIopReset("", 0))
        ;
    while (!SifIopSync())
        ;
    SifInitRpc(0);
    SifLoadFileInit();
    sbv_patch_enable_lmb();

    init_scr();
    scr_clear();
    line(1, "MIC TEST v%s  -  USB microphone input on the PS2", MICTEST_VERSION);
    line(2, "(SingStar mics, Logitech headset; in DawnStation: Core 77 PCSX2). X: loopback on/off");
    load("usbd", usbd_irx, size_usbd_irx, 4);
    if (load("mictest", mictest_irx, size_mictest_irx, 5) < 0) {
        for (;;)
            ;
    }
    while (SifBindRpc(&client, MICTEST_RPC_ID, 0) < 0 || client.server == NULL)
        nopdelay();

    {
        int a = SifLoadModule("rom0:LIBSD", 0, NULL), b, c, d, init = -1;
        b = load("audsrv", audsrv_irx, size_audsrv_irx, 6) >= 0;
        if (b)
            init = audsrv_init();
        printf("mictest-ee: rom0:LIBSD = %d, audsrv loaded %d, audsrv_init = %d (%s)\n", a, b, init, audsrv_get_error_string());
        b = b && init == 0;
        if (b)
            audsrv_set_volume(MAX_VOLUME);
        audio_format(48000);
        c = SifLoadModule("rom0:SIO2MAN", 0, NULL);
        d = SifLoadModule("rom0:PADMAN", 0, NULL);
        if (c >= 0 && d >= 0 && padInit(0) == 1 && padPortOpen(0, 0, pad_buf) != 0)
            pad_ok = 1;
        line(6, "LIBSD %d, audsrv %s (init %d), pad %s", a, b ? "ready" : "FAILED", init, pad_ok ? "ready" : "not found");
        printf("mictest-ee: SIO2MAN %d PADMAN %d pad %d\n", c, d, pad_ok);
        if (!b)
            audio_ok = 0;
    }

    for (;;) {
        const mictest_status_t *s = (const mictest_status_t *)status_buf;
        SifCallRpc(&client, 0, 0, NULL, 0, status_buf, MICTEST_STATUS_SIZE, NULL, NULL);

        y = 7;
        line(y++, "State: %s", state_name(s->state));
        line(y++, "USB devices seen: %d, with audio input: %d", s->devices, s->audio_devices);
        if (s->state != MT_WAITING) {
            char f[64] = "";
            for (i = 0; i < s->nfreqs && i < 8; i++)
                sprintf(f + strlen(f), "%s%d", i ? " " : "", s->freqs[i]);
            line(y++, "Device %04X:%04X  interface %d alt %d  %d ch %d-bit  endpoint %02X", s->vid, s->pid, s->intf,
                 s->alt, s->channels, s->bits, s->ep);
            line(y++, "Rates: %s   asked: %d Hz   packet %d bytes", f, s->freq, s->max_packet);
        } else {
            line(y++, "");
            line(y++, "");
        }
        if (s->step)
            line(y++, "Set-up step %d returned usbd 0x%X", s->step, s->last_rc);
        else
            line(y++, "");
        line(y++, "Transfers %u  errors %u  empty %u  last rc 0x%X  bytes %u", s->packets, s->errors, s->empty,
             s->last_iso_rc, s->bytes);
        line(y++, "Samples %u (%u this tick)", s->samples, s->samples - last_samples);
        last_samples = s->samples;
        line(y++, "Driver: %s", s->msg);
        y++;

        // level, with a 1.5 s peak hold
        if (s->peak >= hold || ++hold_ticks > 15) {
            hold = s->peak;
            hold_ticks = 0;
        }
        {
            int w = 60, n = (int)(w * (db(s->peak) + 60) / 60), h = (int)(w * (db(hold) + 60) / 60);
            if (n < 0)
                n = 0;
            if (h < 0)
                h = 0;
            for (i = 0; i < w; i++)
                bar[i] = i < n ? '#' : (i == h ? '|' : '.');
            bar[w] = 0;
            line(y++, "LEVEL [%s]", bar);
            line(y++, "peak %5d (%6.1f dB)   rms %5d   hold %6.1f dB", s->peak, db(s->peak), s->rms, db(hold));
        }
        y++;

        // waveform: 64 columns, 8 rows
        for (i = 0; i < 8; i++) {
            memset(wave[i], ' ', 64);
            wave[i][64] = 0;
        }
        for (i = 0; i < 64; i++) {
            int v = s->wave[i * MICTEST_WAVE / 64];
            int r = 3 - v * 4 / 32768;
            if (r < 0)
                r = 0;
            if (r > 7)
                r = 7;
            wave[r][i] = '*';
        }
        for (i = 0; i < 8; i++)
            line(y++, "      %s%s", wave[i], i == 3 ? " 0" : "");
        y++;
        line(y++, "Speak or blow into the microphone: the bar and the wave should move. %c", "|/-\\"[tick++ & 3]);
        if (s->state == MT_WAITING)
            line(y++, "No microphone yet. Core 77 plugs one in for this disc only with the mic-test game settings.");
        else
            line(y++, "");

        line(y++, "LOOPBACK %s  (X to switch)  played %u, dropped %u samples", loopback ? "ON: you should hear it on the TV" : "off",
             played, skipped);
        line(y++, "audsrv: queued %d bytes, last play %d, rate %d, %s", last_queued, last_play, play_rate,
             audio_ok ? "format ok" : "format FAILED");
        if ((tick & 7) == 0)
            printf("mictest-ee: state %d samples %u peak %d | loopback %d played %u dropped %u queued %d last play %d\n",
                   s->state, s->samples, s->peak, loopback, played, skipped, last_queued, last_play);
        for (i = 0; i < 10; i++) {
            pump();
            usleep(10000);
        }
    }
    return 0;
}
