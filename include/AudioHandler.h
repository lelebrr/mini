#ifndef AUDIOHANDLER_H
#define AUDIOHANDLER_H

#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

class AudioHandler {
public:
    static bool audio_ok;

    static void init();
    static void beep(int freq, int dur_ms);
    static void playToneSeq(const int* freqs, const int* durs, int count);
    static void playWav(const char* path);
    static void recordWav(const char* path, int duration_ms);
    static size_t readMicSamples(int16_t* out, size_t max_samples, uint32_t timeout_ms = 5);
    static void setVolume(int vol);
    static int getVolume();
    static void setAmpPower(bool on);
    static bool isAmpEnabled();
};

#endif
