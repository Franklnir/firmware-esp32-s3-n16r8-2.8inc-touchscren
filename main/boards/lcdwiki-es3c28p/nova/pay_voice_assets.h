#pragma once
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char* name;
    const int16_t* pcm;
    size_t len;
} PayVoiceClip;

extern const PayVoiceClip kPayVoiceClips[];
extern const size_t kPayVoiceClipCount;

#ifdef __cplusplus
}
#endif
