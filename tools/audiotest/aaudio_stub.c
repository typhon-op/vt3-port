/*
 * Host-only AAudio fake for tools/audiotest/aaudio_stub/aaudio/AAudio.h. It records what the
 * real audio_android.c does to the stream and lets the test deliver data and error callbacks
 * exactly when it wants, including after a stream was closed (the case AAudio documents: an error
 * callback already in flight can still run after AAudioStream_close() returns).
 */
#include <aaudio/AAudio.h>

#include <stdlib.h>
#include <string.h>

struct AAudioStreamBuilder {
    aaudio_direction_t direction;
    int32_t sample_rate;
    int32_t channels;
    aaudio_format_t format;
    aaudio_performance_mode_t performance;
    aaudio_sharing_mode_t sharing;
    int32_t capacity;
    AAudioStreamDataCallback data_cb;
    AAudioStreamErrorCallback error_cb;
    void *user;
};

struct AAudioStream {
    AAudioStreamDataCallback data_cb;
    AAudioStreamErrorCallback error_cb;
    void *user;
    aaudio_stream_state_t state;
    int started;
    int paused;
    int closed;
};

static int g_fail_opens;
static int g_fail_starts;
static int g_opens;
static int g_closes;
static int g_stops;
static int g_starts;
static AAudioStream *g_last;
static aaudio_stream_state_t g_before_close;

void aa_test_reset(void)
{
    g_fail_opens = 0;
    g_fail_starts = 0;
    g_opens = 0;
    g_closes = 0;
    g_stops = 0;
    g_starts = 0;
    g_last = NULL;
    g_before_close = AAUDIO_STREAM_STATE_UNINITIALIZED;
}

AAudioStream *aa_test_last_stream(void) { return g_last; }
int aa_test_open_count(void) { return g_opens; }
int aa_test_close_count(void) { return g_closes; }
int aa_test_stop_count(void) { return g_stops; }
int aa_test_start_count(void) { return g_starts; }
aaudio_stream_state_t aa_test_state_before_close(void) { return g_before_close; }

void aa_test_fail_next_open(int count) { g_fail_opens = count; }
void aa_test_fail_next_start(int count) { g_fail_starts = count; }

aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **builder)
{
    if (!builder) return AAUDIO_ERROR_INTERNAL;
    AAudioStreamBuilder *b = calloc(1, sizeof *b);
    if (!b) return AAUDIO_ERROR_INTERNAL;
    *builder = b;
    return AAUDIO_OK;
}

void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *b, aaudio_direction_t direction)
{
    if (b) b->direction = direction;
}
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *b, int32_t sample_rate)
{
    if (b) b->sample_rate = sample_rate;
}
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *b, int32_t channels)
{
    if (b) b->channels = channels;
}
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *b, aaudio_format_t format)
{
    if (b) b->format = format;
}
void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder *b, aaudio_performance_mode_t mode)
{
    if (b) b->performance = mode;
}
void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder *b, aaudio_sharing_mode_t mode)
{
    if (b) b->sharing = mode;
}
void AAudioStreamBuilder_setBufferCapacityInFrames(AAudioStreamBuilder *b, int32_t frames)
{
    if (b) b->capacity = frames;
}
void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *b, AAudioStreamDataCallback cb,
                                         void *user)
{
    if (!b) return;
    b->data_cb = cb;
    b->user = user;
}
void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *b, AAudioStreamErrorCallback cb,
                                          void *user)
{
    if (!b) return;
    b->error_cb = cb;
    b->user = user;
}

aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *b, AAudioStream **stream)
{
    if (stream) *stream = NULL;
    if (!b || !stream) return AAUDIO_ERROR_INTERNAL;
    if (g_fail_opens > 0) {
        g_fail_opens--;
        return AAUDIO_ERROR_INTERNAL;
    }
    AAudioStream *s = calloc(1, sizeof *s);
    if (!s) return AAUDIO_ERROR_INTERNAL;
    s->data_cb = b->data_cb;
    s->error_cb = b->error_cb;
    s->user = b->user;
    s->state = AAUDIO_STREAM_STATE_OPEN;
    g_opens++;
    g_last = s;
    *stream = s;
    return AAUDIO_OK;
}

void AAudioStreamBuilder_delete(AAudioStreamBuilder *b) { free(b); }

aaudio_result_t AAudioStream_requestStart(AAudioStream *s)
{
    if (!s || s->closed) return AAUDIO_ERROR_INVALID_STATE;
    if (g_fail_starts > 0) {
        g_fail_starts--;
        return AAUDIO_ERROR_INVALID_STATE;
    }
    s->started = 1;
    s->paused = 0;
    s->state = AAUDIO_STREAM_STATE_STARTED;
    g_starts++;
    return AAUDIO_OK;
}

aaudio_result_t AAudioStream_requestPause(AAudioStream *s)
{
    if (!s || s->closed) return AAUDIO_ERROR_INVALID_STATE;
    s->paused = 1;
    s->state = AAUDIO_STREAM_STATE_PAUSED;
    return AAUDIO_OK;
}

aaudio_result_t AAudioStream_requestStop(AAudioStream *s)
{
    if (!s || s->closed) return AAUDIO_ERROR_INVALID_STATE;
    s->started = 0;
    s->paused = 0;
    s->state = AAUDIO_STREAM_STATE_STOPPED;
    g_stops++;
    return AAUDIO_OK;
}

aaudio_result_t AAudioStream_close(AAudioStream *s)
{
    if (!s) return AAUDIO_ERROR_INTERNAL;
    if (s->closed) return AAUDIO_OK;
    g_before_close = s->state;
    s->closed = 1;
    s->state = AAUDIO_STREAM_STATE_CLOSED;
    g_closes++;
    return AAUDIO_OK;
}

int32_t AAudioStream_getFramesPerBurst(AAudioStream *s)
{
    (void)s;
    return 192;
}

int32_t AAudioStream_getBufferSizeInFrames(AAudioStream *s)
{
    (void)s;
    return 960;
}

aaudio_performance_mode_t AAudioStream_getPerformanceMode(AAudioStream *s)
{
    (void)s;
    return AAUDIO_PERFORMANCE_MODE_LOW_LATENCY;
}

aaudio_stream_state_t AAudioStream_getState(AAudioStream *s)
{
    return s ? s->state : AAUDIO_STREAM_STATE_CLOSED;
}

aaudio_result_t AAudioStream_waitForStateChange(AAudioStream *s, aaudio_stream_state_t input,
                                                aaudio_stream_state_t *next, int64_t timeout_nanos)
{
    (void)timeout_nanos;
    if (next) *next = input;
    if (!s) return AAUDIO_ERROR_INTERNAL;
    if (next) *next = s->state;
    return AAUDIO_OK;
}

const char *AAudio_convertResultToText(aaudio_result_t result)
{
    return result == AAUDIO_OK ? "OK" : "error";
}

/* The fake does not free a stream on close, so a test can (deliberately) deliver a callback
 * through a pointer after close: the production code must not dereference it. */
void aa_test_pull(AAudioStream *s, void *audio, int32_t num_frames)
{
    if (!s || !s->data_cb) return;
    s->data_cb(s, s->user, audio, num_frames);
}

void aa_test_signal_error(AAudioStream *s, aaudio_result_t error)
{
    if (!s || !s->error_cb) return;
    s->error_cb(s, s->user, error);
}
