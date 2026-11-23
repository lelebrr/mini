#include "core/PwnVoice.h"
#include "core/ConfigManager.h"
#include "core/PwnPet.h"
#include "core/PwnSleep.h"
#include "core/PwnUI.h"
#include "AudioHandler.h"
#include "OfflineVoice.h"
#include "WiFiTools.h"

static bool s_voice_enabled = false;

void PwnVoice::init() {
    is_listening = false;
    s_voice_enabled = ConfigManager::getInstance()->getBool("voice_enabled", false);
    OfflineVoice::init();
    if (s_voice_enabled) {
        OfflineVoice::startListening();
        is_listening = true;
    }
    Serial.printf("[PwnVoice] Inicializado (enabled=%d)\n", (int)s_voice_enabled);
}

void PwnVoice::listen() {
    if (!s_voice_enabled) return;
    if (!is_listening) {
        OfflineVoice::startListening();
        is_listening = true;
    }
    OfflineVoice::tick();
    if (OfflineVoice::hasCommand()) {
        processCommand();
    }
}

void PwnVoice::processCommand() {
    if (!OfflineVoice::hasCommand()) return;
    String cmd = OfflineVoice::getLastCommand();
    OfflineVoice::clearCommand();

    Serial.printf("[PwnVoice] Comando detectado: %s (%d silabas)\n",
                  cmd.c_str(), OfflineVoice::getSyllableCount());

    if (cmd == "wake") {
        PwnSleep::notifyActivity();
        speak("hi");
    } else if (cmd == "scan") {
        PwnSleep::notifyActivity();
        if (!WiFiTools::isSniffing()) WiFiTools::startSnifferPassive();
        PwnUI::showToast("Voz: Sniffer Wi-Fi ativo");
        speak("scan");
    } else if (cmd == "pet") {
        PwnSleep::notifyActivity();
        PwnPet::feed(10);
        PwnUI::showToast("Voz: Carinho no Pet!");
        speak("happy");
    } else if (cmd == "sleep") {
        PwnUI::showScreensaver(true);
    }
}

void PwnVoice::speak(const char* text) {
    if (!text || !text[0] || !AudioHandler::audio_ok) return;
    // Expressive cybernetic chirp sequence derived from text
    uint32_t h = 2166136261u;
    for (const char* p = text; *p; p++) {
        h ^= (uint8_t)(*p);
        h *= 16777619u;
    }
    int freqs[3];
    int durs[3];
    for (int i = 0; i < 3; i++) {
        freqs[i] = 750 + (int)((h >> (i * 8)) % 950);
        durs[i]  = 35 + (int)((h >> (i * 5 + 3)) % 35);
    }
    AudioHandler::playToneSeq(freqs, durs, 3);
}

void PwnVoice::playWav(const char* path) {
    AudioHandler::playWav(path);
}

void PwnVoice::setEnabled(bool en) {
    s_voice_enabled = en;
    ConfigManager::getInstance()->set("voice_enabled", en ? "true" : "false");
    if (en) startListening();
    else stopListening();
}

bool PwnVoice::isEnabled() {
    return s_voice_enabled;
}

void PwnVoice::startListening() {
    is_listening = true;
    OfflineVoice::startListening();
}

void PwnVoice::stopListening() {
    is_listening = false;
    OfflineVoice::stopListening();
}
