/* Bare-metal VST2 compatibility shim for compiling Airwindows MIT plugins into WaveOD .elf modules. */
#pragma once

#include <stdint.h>
#include <stddef.h>
#include "string.h"
#include "sdk/wvfx_math.h"

typedef int32_t VstInt32;
typedef int32_t VstPlugCategory;
typedef void *audioMasterCallback;

enum {
    kVstMaxProgNameLen = 24,
    kVstMaxParamStrLen = 8,
    kVstMaxProductStrLen = 64,
    kVstMaxVendorStrLen = 64,
    kPlugCategEffect = 1,
};

#ifndef RAND_MAX
#define RAND_MAX 0x7fffffff
#endif

static inline char *vst_strncpy(char *dst, const char *src, size_t maxLen)
{
    size_t i = 0;
    for (; i < maxLen && src && src[i]; i++)
        dst[i] = src[i];
    if (dst)
        dst[i] = '\0';
    return dst;
}

static inline void float2string(float, char *text, VstInt32) { if (text) text[0] = '\0'; }
static inline void int2string(VstInt32, char *text, VstInt32) { if (text) text[0] = '\0'; }
static inline void dB2string(float, char *text, VstInt32) { if (text) text[0] = '\0'; }

/* Zero-heap placement new */
inline void *operator new(size_t, void *p) noexcept { return p; }

class AudioEffect {
public:
    float _aw_sr;
    uint32_t _aw_rng;
    int _aw_noiseL;
    int _aw_noiseR;

    AudioEffect(audioMasterCallback = nullptr, VstInt32 = 0, VstInt32 = 0)
        : _aw_sr(44100.0f), _aw_rng(0x12345678u), _aw_noiseL(0), _aw_noiseR(850010) {}

    float getSampleRate() const { return _aw_sr; }
    void setSampleRate(float sr) { _aw_sr = sr; }
    void setNumInputs(VstInt32) {}
    void setNumOutputs(VstInt32) {}
    void setUniqueID(unsigned long) {}
    void canProcessReplacing(bool = true) {}
    void canDoubleReplacing(bool = true) {}
    void programsAreChunks(bool = true) {}

    /* Per-instance xorshift32 PRNG (zero mutable statics!) */
    int rand() {
        uint32_t x = _aw_rng ? _aw_rng : 0x6d2b79f5u;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        _aw_rng = x;
        return (int)(x & 0x7fffffffu);
    }
};

class AudioEffectX : public AudioEffect {
public:
    AudioEffectX(audioMasterCallback m = nullptr, VstInt32 p = 0, VstInt32 n = 0)
        : AudioEffect(m, p, n) {}
};
