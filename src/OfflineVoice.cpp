#include "OfflineVoice.h"
#include "AudioHandler.h"

static String s_last_command = "";
static int    s_syllable_count = 0;
static bool   s_has_command = false;
static bool   s_listening = false;
static int    s_threshold = 900;
static int    s_last_level = 0;

// Burst/syllable state machine
static bool     s_in_burst = false;
static int      s_bursts = 0;
static uint32_t s_last_voice_ms = 0;
static uint32_t s_burst_start_ms = 0;

void OfflineVoice::init() {
    s_last_command = "";
    s_syllable_count = 0;
    s_has_command = false;
    s_listening = false;
    s_in_burst = false;
    s_bursts = 0;
    Serial.println("[Voice] OfflineVoice VAD inicializado");
}

void OfflineVoice::startListening() {
    s_listening = true;
    s_in_burst = false;
    s_bursts = 0;
    s_has_command = false;
}

void OfflineVoice::stopListening() {
    s_listening = false;
    s_in_burst = false;
    s_bursts = 0;
}

bool OfflineVoice::isListening() {
    return s_listening;
}

int OfflineVoice::getLastLevel() {
    return s_last_level;
}

void OfflineVoice::tick() {
    if (!s_listening || !AudioHandler::audio_ok) return;

    int16_t samples[128];
    size_t got = AudioHandler::readMicSamples(samples, 128, 2);
    if (got == 0) return;

    // Mean absolute amplitude (fast integer VAD)
    uint32_t sum = 0;
    for (size_t i = 0; i < got; i++) {
        int32_t v = samples[i];
        sum += (v < 0) ? (uint32_t)(-v) : (uint32_t)v;
    }
    int level = (int)(sum / got);
    s_last_level = level;

    uint32_t now = millis();
    if (level >= s_threshold) {
        s_last_voice_ms = now;
        if (!s_in_burst) {
            s_in_burst = true;
            s_burst_start_ms = now;
        }
    } else if (s_in_burst && (now - s_last_voice_ms) > 120) {
        // End of a voice/clap burst
        s_in_burst = false;
        if ((s_last_voice_ms - s_burst_start_ms) >= 35) {
            s_bursts++;
        }
    }

    // Finalize command after 750ms of silence following at least 1 burst
    if (s_bursts > 0 && !s_in_burst && (now - s_last_voice_ms) > 750) {
        s_syllable_count = s_bursts;
        if (s_bursts == 1)      s_last_command = "wake";
        else if (s_bursts == 2) s_last_command = "scan";
        else if (s_bursts == 3) s_last_command = "pet";
        else                    s_last_command = "sleep";
        s_has_command = true;
        s_bursts = 0;
    }
}

String OfflineVoice::getLastCommand() { return s_last_command; }
int OfflineVoice::getSyllableCount() { return s_syllable_count; }
bool OfflineVoice::hasCommand() { return s_has_command; }
void OfflineVoice::clearCommand() { s_has_command = false; }
void OfflineVoice::setThreshold(int level) { s_threshold = constrain(level, 150, 8000); }
