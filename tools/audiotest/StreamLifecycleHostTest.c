/*
 * Stream lifecycle host tests: the real runtime/src/audio/audio_android.c against a fake AAudio.
 *
 * It covers what a device run would otherwise be needed for: repeated open/close, pause/resume,
 * a resume after the device dropped the stream, the generation check that makes an old callback
 * harmless after its stream was replaced, a callback delivered after close, and the stale ring
 * reset on reopen. It does not test the actual AAudio driver, scheduling, burst size or latency.
 */
#include "vt3/vt3_audio.h"

#include <aaudio/AAudio.h>

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int checks, failures;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static vt3_audio *open_audio(void)
{
    vt3_audio_format fmt = { 48000, 2 };
    vt3_audio *a = NULL;
    int rc = vt3_audio_open(&a, fmt, 96 * 48000 / 1000 * 4);
    (void)rc;
    if (a) vt3_audio_set_playing(a, 1);   /* the mixer's start path, without DirectSoundCreate */
    return a;
}

static void test_repeated_sessions(void)
{
    int all = 1;
    for (int i = 0; i < 200; i++) {
        vt3_audio *a = open_audio();
        if (!a) { all = 0; break; }
        vt3_audio_set_playing(a, 1);
        int16_t src[480 * 2];
        memset(src, 0x11, sizeof src);
        if (vt3_audio_write(a, src, sizeof src) != sizeof src) all = 0;
        vt3_audio_close(a);
    }
    ok(all, "200 open/write/close sessions with a fresh stream each time");
    ok(aa_test_open_count() == 200, "each session opened exactly one stream");
    ok(aa_test_close_count() == 200, "each session closed its stream exactly once");
}

static void test_pause_resume(void)
{
    aa_test_reset();
    vt3_audio *a = open_audio();
    ok(a != NULL, "the output opens");
    if (!a) return;

    vt3_audio_info info;
    ok(vt3_audio_info_get(a, &info) && info.streaming, "a fresh stream is streaming");
    ok(!info.paused, "a fresh stream is not paused");

    int16_t src[240 * 2];
    for (int i = 0; i < 240 * 2; i++) src[i] = (int16_t)(i * 13);
    ok(vt3_audio_write(a, src, sizeof src) == sizeof src, "write before pause");
    int16_t out[240 * 2];
    memset(out, 0x7f, sizeof out);
    aa_test_pull(aa_test_last_stream(), out, 240);
    ok(vt3_audio_played_bytes(a) == sizeof src, "the device drained the written frames");

    vt3_audio_pause(1);
    ok(vt3_audio_info_get(a, &info) && info.paused, "pause is visible to the mixer");
    ok(vt3_audio_is_paused(a), "the mixer freezes its clocks for a pause");

    vt3_audio_pause(0);
    ok(vt3_audio_info_get(a, &info) && !info.paused, "resume is visible to the mixer");
    ok(vt3_audio_streaming(a), "resume keeps a healthy stream");
    ok(aa_test_open_count() == 1, "pause/resume does not reopen a healthy stream");

    vt3_audio_close(a);
}

static void test_lost_resume_reopens(void)
{
    aa_test_reset();
    vt3_audio *a = open_audio();
    ok(a != NULL, "the output opens");
    if (!a) return;

    vt3_audio_pause(1);                             /* backgrounded */
    aa_test_signal_error(aa_test_last_stream(), AAUDIO_ERROR_DISCONNECTED);
    ok(!vt3_audio_streaming(a), "a device error makes the output non-streaming");

    vt3_audio_pause(0);                              /* returning to the game */
    ok(!vt3_audio_is_paused(a), "a lost stream is not left paused (it must be reopenable)");
    vt3_audio_recover();                             /* immediate recovery, as the pump does */
    ok(vt3_audio_streaming(a), "recovery reopens the dropped stream");
    ok(aa_test_open_count() >= 2, "recovery opened a replacement stream");

    vt3_audio_close(a);
}

static void test_failed_resume_reopens(void)
{
    aa_test_reset();
    vt3_audio *a = open_audio();
    ok(a != NULL, "the output opens");
    if (!a) return;

    vt3_audio_pause(1);
    aa_test_fail_next_start(1);
    vt3_audio_pause(0);
    ok(!vt3_audio_is_paused(a), "a failed resume does not stay paused");
    ok(!vt3_audio_streaming(a), "a failed resume asks for a replacement stream");
    vt3_audio_recover();
    ok(vt3_audio_streaming(a), "a failed resume is recovered, not final");
    ok(aa_test_open_count() >= 2, "the failed resume opened a replacement stream");

    vt3_audio_close(a);
}

static void test_old_callback_is_ignored(void)
{
    aa_test_reset();
    vt3_audio *a = open_audio();
    ok(a != NULL, "the output opens");
    if (!a) return;
    AAudioStream *old = aa_test_last_stream();

    int16_t src[1024 * 2];
    memset(src, 0x5a, sizeof src);
    ok(vt3_audio_write(a, src, sizeof src) == sizeof src, "write before the device error");
    aa_test_signal_error(old, AAUDIO_ERROR_DISCONNECTED);
    vt3_audio_recover();

    vt3_audio_info info;
    ok(vt3_audio_info_get(a, &info) && info.streaming, "the replacement stream is streaming");
    ok(vt3_audio_info_get(a, &info) && info.ring_used_ms == 0,
       "reopen drops audio queued for the old stream");

    /* An error callback already in flight from the old stream must not mark the new one lost. */
    aa_test_signal_error(old, AAUDIO_ERROR_DISCONNECTED);
    ok(vt3_audio_streaming(a), "an old error callback does not mark the new stream lost");

    /* A data callback from the old stream must not consume or touch the new ring. */
    int16_t out[1024 * 2];
    memset(out, 0x7f, sizeof out);
    aa_test_pull(old, out, 1024);
    int silent = 1;
    for (int i = 0; i < 1024 * 2; i++) silent &= out[i] == 0;
    ok(silent, "an old data callback fills silence without touching the ring");
    ok(vt3_audio_info_get(a, &info) && info.ring_used_ms == 0,
       "an old data callback does not consume the new ring");

    vt3_audio_close(a);
}

static void test_callback_after_close(void)
{
    aa_test_reset();
    vt3_audio *a = open_audio();
    ok(a != NULL, "the output opens");
    if (!a) return;
    AAudioStream *old = aa_test_last_stream();

    vt3_audio_close(a);
    ok(aa_test_state_before_close() == AAUDIO_STREAM_STATE_STOPPED,
       "close stopped the stream before closing it");

    /* AAudio documents this: an error callback already in flight can run after close returns. */
    int16_t out[64 * 2];
    memset(out, 0x7f, sizeof out);
    aa_test_pull(old, out, 64);
    aa_test_signal_error(old, AAUDIO_ERROR_DISCONNECTED);
    int silent = 1;
    for (int i = 0; i < 64 * 2; i++) silent &= out[i] == 0;
    ok(silent, "a data callback after close only writes silence");
    ok(1, "an error callback after close is ignored without a crash");
}

static void test_reopen_stale_ring(void)
{
    aa_test_reset();
    vt3_audio *a = open_audio();
    ok(a != NULL, "the output opens");
    if (!a) return;

    int16_t src[512 * 2];
    memset(src, 0x33, sizeof src);
    ok(vt3_audio_write(a, src, sizeof src) == sizeof src, "write before the stream is lost");
    aa_test_signal_error(aa_test_last_stream(), AAUDIO_ERROR_DISCONNECTED);
    vt3_audio_recover();

    vt3_audio_info info;
    ok(vt3_audio_info_get(a, &info) && info.ring_used_ms == 0,
       "the reopened stream starts with a reset ring, not stale audio");

    vt3_audio_close(a);
}

int main(void)
{
    test_repeated_sessions();
    test_pause_resume();
    test_lost_resume_reopens();
    test_failed_resume_reopens();
    test_old_callback_is_ignored();
    test_callback_after_close();
    test_reopen_stale_ring();

    printf("%d checks, %d failure(s)\n", checks, failures);
    return failures ? 1 : 0;
}
