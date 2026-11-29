// mic-test: what the IOP driver (iop/mictest.c) tells the EE program (ee/main.c) over SIF RPC.
#ifndef MICTEST_RPC_H
#define MICTEST_RPC_H

#define MICTEST_RPC_ID 0x4d494354 // "MICT"
#define MICTEST_WAVE 256
#define MICTEST_STATUS_SIZE 1024

enum {
    MT_WAITING = 0, // no USB microphone seen yet
    MT_SETUP = 1,   // one seen, being set up
    MT_STREAMING = 2,
    MT_FAILED = 3,  // set up failed: step / last_rc say where
    MT_GONE = 4,    // unplugged
};

typedef struct {
    int state;
    int devices;       // USB devices the driver was offered (probe calls)
    int audio_devices; // ... of which had an audio streaming interface
    int dev_id;
    unsigned short vid, pid;
    int intf, alt, channels, bits, ep, max_packet, interval;
    int freq;          // the rate asked for (SET_CUR)
    int nfreqs;
    int freqs[8];
    int step;          // the set-up step that failed: 1 config, 2 interface, 3 rate, 4 pipe, 5 transfer
    int last_rc;
    unsigned packets;  // finished isochronous transfers
    unsigned bytes;
    unsigned errors;
    unsigned empty;    // transfers that came back with no data
    int last_iso_rc;
    int peak;          // the loudest sample since the EE last asked
    int rms;           // of the newest MICTEST_WAVE samples
    unsigned samples;
    short wave[MICTEST_WAVE]; // the newest samples, oldest first
    char msg[96];
} mictest_status_t;

// RPC function 1: the samples that came in since the last call, for the loopback (oldest first)
#define MICTEST_STREAM_MAX 4096
#define MICTEST_STREAM_SIZE (16 + MICTEST_STREAM_MAX * 2 + 48) // a multiple of 64
typedef struct {
    int count;
    int rate;
    int dropped; // samples lost because the EE was late
    int pad;
    short s[MICTEST_STREAM_MAX];
} mictest_stream_t;

#endif
