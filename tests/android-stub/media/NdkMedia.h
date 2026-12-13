/* Stubs SOLO de compilacion (android-check): reproducen la parte del NDK
 * media API que usa src/audio.c. No implementan nada. */
#ifndef MUSI_STUB_NDK_MEDIA_H
#define MUSI_STUB_NDK_MEDIA_H

#include <stdint.h>
#include <sys/types.h>

typedef int32_t media_status_t;
#define AMEDIA_OK 0
#define AMEDIA_ERROR_UNKNOWN (-110)

typedef struct AMediaExtractor AMediaExtractor;
typedef struct AMediaCodec AMediaCodec;
typedef struct AMediaFormat AMediaFormat;

typedef struct {
    int32_t offset;
    int32_t size;
    int64_t presentationTimeUs;
    uint32_t flags;
} AMediaCodecBufferInfo;

enum {
    AMEDIACODEC_BUFFER_FLAG_END_OF_STREAM = 4,
    AMEDIACODEC_BUFFER_FLAG_CODEC_CONFIG = 2,
};
enum {
    AMEDIACODEC_INFO_OUTPUT_FORMAT_CHANGED = -12,
};

#define AMEDIAFORMAT_KEY_MIME "mime"
#define AMEDIAFORMAT_KEY_CHANNEL_COUNT "channel-count"
#define AMEDIAFORMAT_KEY_SAMPLE_RATE "sample-rate"

AMediaExtractor *AMediaExtractor_new(void);
media_status_t AMediaExtractor_delete(AMediaExtractor *);
media_status_t AMediaExtractor_setDataSourceFd(AMediaExtractor *, int fd, off_t offset, off_t length);
size_t AMediaExtractor_getTrackCount(AMediaExtractor *);
AMediaFormat *AMediaExtractor_getTrackFormat(AMediaExtractor *, size_t idx);
media_status_t AMediaExtractor_selectTrack(AMediaExtractor *, size_t idx);
ssize_t AMediaExtractor_readSampleData(AMediaExtractor *, uint8_t *dst, size_t dst_size);
media_status_t AMediaExtractor_advance(AMediaExtractor *);
int64_t AMediaExtractor_getSampleTime(AMediaExtractor *);

AMediaFormat *AMediaFormat_new(void);
media_status_t AMediaFormat_delete(AMediaFormat *);
bool AMediaFormat_getString(AMediaFormat *, const char *key, const char **out);
bool AMediaFormat_getInt32(AMediaFormat *, const char *key, int32_t *out);
void AMediaFormat_setInt32(AMediaFormat *, const char *key, int32_t value);

AMediaCodec *AMediaCodec_createDecoderByType(const char *mime);
AMediaCodec *AMediaCodec_createCodecByName(const char *name);
media_status_t AMediaCodec_delete(AMediaCodec *);
media_status_t AMediaCodec_configure(AMediaCodec *, const AMediaFormat *fmt, void *surface, void *crypto, uint32_t flags);
media_status_t AMediaCodec_start(AMediaCodec *);
media_status_t AMediaCodec_stop(AMediaCodec *);
ssize_t AMediaCodec_dequeueInputBuffer(AMediaCodec *, int64_t timeout_us);
uint8_t *AMediaCodec_getInputBuffer(AMediaCodec *, size_t idx, size_t *out_size);
media_status_t AMediaCodec_queueInputBuffer(AMediaCodec *, size_t idx, off_t offset, size_t size, uint64_t time_us, uint32_t flags);
ssize_t AMediaCodec_dequeueOutputBuffer(AMediaCodec *, AMediaCodecBufferInfo *info, int64_t timeout_us);
uint8_t *AMediaCodec_getOutputBuffer(AMediaCodec *, size_t idx, size_t *out_size);
media_status_t AMediaCodec_releaseOutputBuffer(AMediaCodec *, size_t idx, bool render);
AMediaFormat *AMediaCodec_getOutputFormat(AMediaCodec *);

#endif
