// mic-test's IOP driver: finds a USB audio device with an isochronous input (SingStar's mics, a Logitech
// headset, PCSX2's emulated ones), sets it up the way a game does (configuration, the streaming interface's
// mono alternate setting, the sampling rate through SET_CUR on the endpoint) and reads it, keeping the level
// and the newest samples for the EE (SIF RPC MICTEST_RPC_ID).
#include "irx_imports.h"
#include "../common/mictest_rpc.h"

#define MODNAME "mictest"
IRX_ID(MODNAME, 1, 1);

#define NBUF 4
#define BUFSZ 1024

static mictest_status_t st;
static u8 st_out[MICTEST_STATUS_SIZE] __attribute__((aligned(64)));
static u8 rpc_buf[64] __attribute__((aligned(64)));
static u8 iso_buf[NBUF][BUFSZ] __attribute__((aligned(64)));
static u8 ctl_data[8] __attribute__((aligned(4)));

static int sema_event = -1; // connect / disconnect
static int sema_ctl = -1;   // a control transfer finished
static volatile int ctl_rc;
static volatile int dev_new = -1, dev_cur = -1, gone = 0;
static int ctl_pipe = -1, iso_pipe = -1;
static UsbEndpointDescriptor *iso_ep;
static int wave_pos;
static int peak_acc;

// the loopback stream: every sample, until the EE takes it (RPC function 1)
#define RING 16384
static short ring[RING];
static int ring_head, ring_count, ring_dropped;
static u8 stream_out[MICTEST_STREAM_SIZE] __attribute__((aligned(64)));

static void note(const char *s)
{
    strncpy(st.msg, s, sizeof(st.msg) - 1);
    printf("mictest: %s\n", s);
}

// ---- the USB driver ----------------------------------------------------------------------------
static int has_audio_stream(int devId)
{
    void *p = NULL;
    while ((p = sceUsbdScanStaticDescriptor(devId, p, USB_DT_INTERFACE)) != NULL) {
        UsbInterfaceDescriptor *i = p;
        if (i->bInterfaceClass == USB_CLASS_AUDIO && i->bInterfaceSubClass == 2)
            return 1;
    }
    return 0;
}

static int drv_probe(int devId)
{
    st.devices++;
    if (!has_audio_stream(devId))
        return 0;
    st.audio_devices++;
    return 1;
}

static int drv_connect(int devId)
{
    dev_new = devId;
    SignalSema(sema_event);
    return 0;
}

static int drv_disconnect(int devId)
{
    if (devId == dev_cur) {
        gone = 1;
        SignalSema(sema_event);
    }
    return 0;
}

static sceUsbdLddOps driver = {NULL, NULL, "mictest", drv_probe, drv_connect, drv_disconnect, 0, 0, 0, 0, 0, NULL};

static void ctl_done(int result, int count, void *arg)
{
    (void)count;
    (void)arg;
    ctl_rc = result;
    SignalSema(sema_ctl);
}

// a control transfer, waited for: the result, or the submit error
static int ctl_wait(int rc)
{
    if (rc != USB_RC_OK)
        return rc;
    WaitSema(sema_ctl);
    return ctl_rc;
}

// ---- the stream ---------------------------------------------------------------------------------
static void iso_done(int result, int count, void *arg)
{
    int k = (int)arg;
    st.packets++;
    st.last_iso_rc = result;
    if (result != USB_RC_OK)
        st.errors++;
    if (count <= 0)
        st.empty++;
    else {
        const short *s = (const short *)iso_buf[k];
        int frames = count / (2 * (st.channels > 0 ? st.channels : 1));
        int i;
        st.bytes += count;
        for (i = 0; i < frames; i++) {
            int v = s[i * (st.channels > 0 ? st.channels : 1)];
            int a = v < 0 ? -v : v;
            if (a > peak_acc)
                peak_acc = a;
            st.wave[wave_pos] = (short)v;
            wave_pos = (wave_pos + 1) % MICTEST_WAVE;
            ring[(ring_head + ring_count) % RING] = (short)v;
            if (ring_count < RING)
                ring_count++;
            else {
                ring_head = (ring_head + 1) % RING;
                ring_dropped++;
            }
        }
        st.samples += frames;
    }
    if (gone || iso_pipe < 0)
        return;
    {
        int rc = sceUsbdIsochronousTransfer(iso_pipe, iso_buf[k], st.max_packet, 0, iso_done, (void *)k);
        if (rc != USB_RC_OK) {
            st.last_iso_rc = rc;
            st.errors++;
        }
    }
}

static void stop_stream(void)
{
    if (iso_pipe >= 0)
        sceUsbdClosePipe(iso_pipe);
    if (ctl_pipe >= 0)
        sceUsbdClosePipe(ctl_pipe);
    iso_pipe = ctl_pipe = -1;
}

static int fail(int step, int rc, const char *what)
{
    char m[96];
    st.state = MT_FAILED;
    st.step = step;
    st.last_rc = rc;
    sprintf(m, "%s failed (usbd 0x%x)", what, rc);
    note(m);
    stop_stream();
    return -1;
}

// the device's streaming interfaces: picks a mono input if there is one, else the first input
static void pick_stream(int devId, u8 *cfg_value)
{
    UsbConfigDescriptor *cfg = sceUsbdScanStaticDescriptor(devId, NULL, USB_DT_CONFIG);
    const u8 *d, *end;
    int cur_intf = -1, cur_alt = -1, streaming = 0, chans = 0, bits = 0, nf = 0, f[8];
    int best_score = -1;
    *cfg_value = cfg ? cfg->bConfigurationValue : 1;
    if (!cfg)
        return;
    d = (const u8 *)cfg;
    end = d + (d[2] | (d[3] << 8));
    while (d + 2 <= end && d[0] >= 2) {
        if (d[1] == USB_DT_INTERFACE) {
            cur_intf = d[2];
            cur_alt = d[3];
            streaming = d[5] == USB_CLASS_AUDIO && d[6] == 2;
            chans = bits = nf = 0;
        } else if (d[1] == 0x24 && streaming && d[2] == 2 && d[0] >= 8) { // FORMAT_TYPE
            int i;
            chans = d[4];
            bits = d[6];
            nf = d[7];
            for (i = 0; i < nf && i < 8 && 8 + i * 3 + 2 < d[0]; i++)
                f[i] = d[8 + i * 3] | (d[9 + i * 3] << 8) | (d[10 + i * 3] << 16);
            if (nf > 8)
                nf = 8;
        } else if (d[1] == USB_DT_ENDPOINT && streaming && (d[3] & 3) == 1 && (d[2] & 0x80)) {
            int score = chans == 1 ? 2 : 1;
            if (score > best_score) {
                int i;
                best_score = score;
                st.intf = cur_intf;
                st.alt = cur_alt;
                st.channels = chans ? chans : 1;
                st.bits = bits;
                st.ep = d[2];
                st.max_packet = d[4] | (d[5] << 8);
                st.interval = d[6];
                st.nfreqs = nf;
                for (i = 0; i < nf; i++)
                    st.freqs[i] = f[i];
                iso_ep = (UsbEndpointDescriptor *)d;
            }
        }
        d += d[0];
    }
}

static int start_stream(int devId)
{
    UsbDeviceDescriptor *dd = sceUsbdScanStaticDescriptor(devId, NULL, USB_DT_DEVICE);
    u8 cfg_value = 1;
    int rc, i, k;
    st.state = MT_SETUP;
    st.dev_id = devId;
    st.vid = dd ? dd->idVendor : 0;
    st.pid = dd ? dd->idProduct : 0;
    st.step = st.last_rc = 0;
    iso_ep = NULL;
    pick_stream(devId, &cfg_value);
    if (!iso_ep)
        return fail(4, 0, "no isochronous input endpoint");

    ctl_pipe = sceUsbdOpenPipe(devId, NULL);
    if (ctl_pipe < 0)
        return fail(1, ctl_pipe, "control pipe");
    rc = ctl_wait(sceUsbdSetConfiguration(ctl_pipe, cfg_value, ctl_done, NULL));
    if (rc != USB_RC_OK)
        return fail(1, rc, "SET_CONFIGURATION");
    rc = ctl_wait(sceUsbdSetInterface(ctl_pipe, st.intf, st.alt, ctl_done, NULL));
    if (rc != USB_RC_OK)
        return fail(2, rc, "SET_INTERFACE");

    // 48 kHz when the device has it (SingStar does), else 16 kHz, else its first rate
    st.freq = st.nfreqs ? st.freqs[0] : 48000;
    for (i = 0; i < st.nfreqs; i++)
        if (st.freqs[i] == 48000)
            st.freq = 48000;
    if (st.freq != 48000)
        for (i = 0; i < st.nfreqs; i++)
            if (st.freqs[i] == 16000)
                st.freq = 16000;
    ctl_data[0] = st.freq & 0xff;
    ctl_data[1] = (st.freq >> 8) & 0xff;
    ctl_data[2] = (st.freq >> 16) & 0xff;
    // class request, to the endpoint: SET_CUR (1), SAMPLING_FREQ_CONTROL (1 << 8)
    rc = ctl_wait(sceUsbdControlTransfer(ctl_pipe, 0x22, 0x01, 0x0100, st.ep, 3, ctl_data, ctl_done, NULL));
    if (rc != USB_RC_OK) {
        // not fatal: some devices have one fixed rate
        st.step = 3;
        st.last_rc = rc;
        note("SET_CUR sampling rate refused; reading at the device's rate");
    }

    iso_pipe = sceUsbdOpenPipe(devId, iso_ep);
    if (iso_pipe < 0)
        return fail(4, iso_pipe, "isochronous pipe");
    if (st.max_packet <= 0 || st.max_packet > BUFSZ)
        st.max_packet = BUFSZ;
    st.state = MT_STREAMING;
    for (k = 0; k < NBUF; k++) {
        rc = sceUsbdIsochronousTransfer(iso_pipe, iso_buf[k], st.max_packet, 0, iso_done, (void *)k);
        if (rc != USB_RC_OK)
            return fail(5, rc, "isochronous transfer");
    }
    {
        char m[96];
        sprintf(m, "streaming: interface %d alt %d, %d ch, %d Hz, packets of %d bytes", st.intf, st.alt, st.channels,
                st.freq, st.max_packet);
        note(m);
    }
    return 0;
}

static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        WaitSema(sema_event);
        if (gone && dev_cur >= 0) {
            gone = 0;
            stop_stream();
            dev_cur = -1;
            st.state = MT_GONE;
            note("the microphone was unplugged");
        }
        if (dev_new >= 0 && dev_cur < 0) {
            dev_cur = dev_new;
            dev_new = -1;
            note("USB audio device connected; setting it up");
            if (start_stream(dev_cur) < 0)
                dev_cur = dev_cur; // keep it: the EE shows why
        }
    }
}

// ---- RPC ----------------------------------------------------------------------------------------
static void *rpc_handler(int fno, void *data, int size)
{
    int i, sq = 0, oldstate;
    (void)data;
    (void)size;
    if (fno == 1) {
        mictest_stream_t *o = (mictest_stream_t *)stream_out;
        int n;
        CpuSuspendIntr(&oldstate);
        n = ring_count < MICTEST_STREAM_MAX ? ring_count : MICTEST_STREAM_MAX;
        for (i = 0; i < n; i++)
            o->s[i] = ring[(ring_head + i) % RING];
        ring_head = (ring_head + n) % RING;
        ring_count -= n;
        o->count = n;
        o->rate = st.freq;
        o->dropped = ring_dropped;
        CpuResumeIntr(oldstate);
        return stream_out;
    }
    CpuSuspendIntr(&oldstate);
    st.peak = peak_acc;
    peak_acc = 0;
    for (i = 0; i < MICTEST_WAVE; i++) {
        int v = st.wave[i] / 16;
        sq += v * v;
    }
    {
        // the newest samples, oldest first
        mictest_status_t *o = (mictest_status_t *)st_out;
        memcpy(o, &st, sizeof(st));
        for (i = 0; i < MICTEST_WAVE; i++)
            o->wave[i] = st.wave[(wave_pos + i) % MICTEST_WAVE];
    }
    CpuResumeIntr(oldstate);
    {
        // integer sqrt of the mean square, back to full scale
        int ms = sq / MICTEST_WAVE, r = 0;
        while ((r + 1) * (r + 1) <= ms)
            r++;
        ((mictest_status_t *)st_out)->rms = r * 16;
    }
    return st_out;
}

static void rpc_thread(void *arg)
{
    static SifRpcDataQueue_t qd;
    static SifRpcServerData_t sd;
    (void)arg;
    sceSifInitRpc(0);
    sceSifSetRpcQueue(&qd, GetThreadId());
    sceSifRegisterRpc(&sd, MICTEST_RPC_ID, rpc_handler, rpc_buf, NULL, NULL, &qd);
    sceSifRpcLoop(&qd);
}

static int start_thread(void (*fn)(void *), int prio)
{
    iop_thread_t t;
    int id;
    memset(&t, 0, sizeof(t));
    t.attr = TH_C;
    t.thread = fn;
    t.priority = prio;
    t.stacksize = 0x1000;
    id = CreateThread(&t);
    if (id > 0)
        StartThread(id, NULL);
    return id;
}

int _start(int argc, char *argv[])
{
    iop_sema_t s;
    int rc;
    (void)argc;
    (void)argv;
    memset(&st, 0, sizeof(st));
    st.dev_id = -1;
    s.attr = 0;
    s.option = 0;
    s.initial = 0;
    s.max = 16;
    sema_event = CreateSema(&s);
    s.max = 1;
    sema_ctl = CreateSema(&s);
    start_thread(worker, 40);
    start_thread(rpc_thread, 60);
    rc = sceUsbdRegisterLdd(&driver);
    note(rc == USB_RC_OK ? "waiting for a USB microphone" : "sceUsbdRegisterLdd failed");
    return MODULE_RESIDENT_END;
}
