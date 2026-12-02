/*
 * Host-only AAudio surface. This is not Android's header: it declares exactly what
 * runtime/src/audio/audio_android.c uses, and tools/audiotest/aaudio_stub.c implements it so the
 * real audio lifecycle can run in the host suite. It must never be used in an Android build.
 */
#ifndef VT3_AAUDIO_HOST_STUB_H
#define VT3_AAUDIO_HOST_STUB_H

#include <stdint.h>

typedef struct AAudioStreamBuilder AAudioStreamBuilder;
typedef struct AAudioStream AAudioStream;

typedef int32_t aaudio_result_t;
typedef int32_t aaudio_stream_state_t;
typedef int32_t aaudio_data_callback_result_t;
typedef int32_t aaudio_direction_t;
typedef int32_t aaudio_format_t;
typedef int32_t aaudio_performance_mode_t;
typedef int32_t aaudio_sharing_mode_t;

#define AAUDIO_OK 0
#define AAUDIO_ERROR_INTERNAL (-899)
#define AAUDIO_ERROR_INVALID_STATE (-895)
#define AAUDIO_ERROR_DISCONNECTED (-899)

#define AAUDIO_CALLBACK_RESULT_CONTINUE 0

#define AAUDIO_DIRECTION_OUTPUT 0

#define AAUDIO_FORMAT_PCM_I16 1

#define AAUDIO_PERFORMANCE_MODE_LOW_LATENCY 12

#define AAUDIO_SHARING_MODE_SHARED 0

#define AAUDIO_STREAM_STATE_UNINITIALIZED 0
#define AAUDIO_STREAM_STATE_OPEN 2
#define AAUDIO_STREAM_STATE_STARTING 3
#define AAUDIO_STREAM_STATE_STARTED 4
#define AAUDIO_STREAM_STATE_PAUSING 5
#define AAUDIO_STREAM_STATE_PAUSED 6
#define AAUDIO_STREAM_STATE_STOPPING 8
#define AAUDIO_STREAM_STATE_STOPPED 9
#define AAUDIO_STREAM_STATE_CLOSING 10
#define AAUDIO_STREAM_STATE_CLOSED 11
#define AAUDIO_STREAM_STATE_DISCONNECTED 12

typedef aaudio_data_callback_result_t (*AAudioStreamDataCallback)(AAudioStream *stream, void *user,
                                                                 void *audio, int32_t num_frames);
typedef void (*AAudioStreamErrorCallback)(AAudioStream *stream, void *user, aaudio_result_t error);

aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **builder);
void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *builder, aaudio_direction_t direction);
void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *builder, int32_t sample_rate);
void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *builder, int32_t channel_count);
void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *builder, aaudio_format_t format);
void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder *builder,
                                            aaudio_performance_mode_t mode);
void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder *builder, aaudio_sharing_mode_t mode);
void AAudioStreamBuilder_setBufferCapacityInFrames(AAudioStreamBuilder *builder, int32_t frames);
void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *builder,
                                         AAudioStreamDataCallback callback, void *user);
void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *builder,
                                          AAudioStreamErrorCallback callback, void *user);
aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *builder,
                                              AAudioStream **stream);
void AAudioStreamBuilder_delete(AAudioStreamBuilder *builder);

aaudio_result_t AAudioStream_requestStart(AAudioStream *stream);
aaudio_result_t AAudioStream_requestPause(AAudioStream *stream);
aaudio_result_t AAudioStream_requestStop(AAudioStream *stream);
aaudio_result_t AAudioStream_close(AAudioStream *stream);
int32_t AAudioStream_getFramesPerBurst(AAudioStream *stream);
int32_t AAudioStream_getBufferSizeInFrames(AAudioStream *stream);
aaudio_performance_mode_t AAudioStream_getPerformanceMode(AAudioStream *stream);
aaudio_stream_state_t AAudioStream_getState(AAudioStream *stream);
aaudio_result_t AAudioStream_waitForStateChange(AAudioStream *stream,
                                                aaudio_stream_state_t input_state,
                                                aaudio_stream_state_t *next_state,
                                                int64_t timeout_nanos);
const char *AAudio_convertResultToText(aaudio_result_t result);

/* ---- test controls: not part of AAudio; used by StreamLifecycleHostTest.c ---------------- */
void aa_test_reset(void);
AAudioStream *aa_test_last_stream(void);
int aa_test_open_count(void);
int aa_test_close_count(void);
int aa_test_stop_count(void);
int aa_test_start_count(void);
aaudio_stream_state_t aa_test_state_before_close(void);
void aa_test_fail_next_open(int count);
void aa_test_fail_next_start(int count);
void aa_test_pull(AAudioStream *stream, void *audio, int32_t num_frames);
void aa_test_signal_error(AAudioStream *stream, aaudio_result_t error);

#endif
