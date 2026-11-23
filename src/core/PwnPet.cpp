#include "core/PwnPet.h"
#include "core/ConfigManager.h"
#include "core/PwnPower.h"
#include "FaceHandler.h"
#include <SD_MMC.h>
#include <ArduinoJson.h>

static uint32_t s_last_decay_ms = 0;
static uint32_t s_care_lock_until_ms = 0;
static uint32_t s_feed_lock_until_ms = 0;
static uint32_t s_play_lock_until_ms = 0;
static uint32_t s_last_care_ms = 0;
static uint32_t s_last_play_ms = 0;
static uint32_t s_last_shake_ms = 0;
static uint32_t s_last_ble_xp_ms = 0;
static int      s_care_burst = 0;
static int      s_feed_burst = 0;
static int      s_play_burst = 0;
static char     s_custom_speech[72] = {0};
static uint32_t s_custom_speech_until_ms = 0;

static const char* const kFunnySpeeches[] = {
    "» Hehehe, faz cocegas no meu chip!",
    "» Ei! Quem mexeu no meu ponteiro?!",
    "» Sonhando com pacotes WPA3 crocantes...",
    "» Bip bop! Sou 99% codigo e 1% fofura!",
    "» Se achar um Flipper, deixa eu morder?",
    "» Fazendo malabarismo com 8 bits!",
    "» Meu Wi-Fi favorito tem sabor de bacon!",
    "» To de olho nesse canal 6, hein...",
    "» Atchim! Desculpa, alergia a pacote corrompido!",
    "» Sabia que eu brilho no escuro? Olha so!",
    "» Me da um handshake quentinho vai!",
    "» Carregando modo fofura maxima... 100%!",
    "» Nao sou baixinho, sou compacto em 16MB!",
    "» Opa! Quase engoli um beacon frame!"
};

// Curva progressiva: cada nivel exige mais XP (Lv1=100, Lv2=160, Lv3=220, Lv4=280...)
static int totalXpForLevelStart(int lvl) {
    if (lvl <= 1) return 0;
    int sum = 0;
    for (int l = 1; l < lvl; l++) {
        sum += 100 + (l - 1) * 60;
    }
    return sum;
}

int PwnPet::xpForNextLevel() {
    int lvl = max(1, stats.level);
    return 100 + (lvl - 1) * 60;
}

int PwnPet::xpInCurrentLevel() {
    int start = totalXpForLevelStart(max(1, stats.level));
    return max(0, stats.xp - start);
}

void PwnPet::init() {
    stats = {};
    stats.name = "Lele";
    stats.level = 1;
    stats.xp = 0;
    stats.hunger = 78;
    stats.happiness = 75;
    stats.stage = 0;
    stats.last_feed = millis();
    s_last_decay_ms = millis();
    load();
    FaceHandler::setSkin(stats.stage);
    Serial.printf("[PwnPet] Pet inicializado: %s Lv.%d (%s)\n",
                  stats.name.c_str(), stats.level, getStageName());
}

void PwnPet::tick() {
    uint32_t now = millis();
    // Fome e humor caem gradualmente a cada 3 minutos
    if (now - stats.last_feed > 180000UL && now - s_last_decay_ms >= 180000UL) {
        s_last_decay_ms = now;
        if (stats.hunger > 0) stats.hunger = max(0, stats.hunger - 2);
        if (stats.happiness > 0) stats.happiness = max(0, stats.happiness - 2);
    }
    // Reset burst counters after 45s of rest
    if (s_care_burst > 0 && now - s_last_care_ms > 45000UL) s_care_burst = 0;
    if (s_feed_burst > 0 && now - stats.last_feed > 60000UL) s_feed_burst = 0;
    if (s_play_burst > 0 && now - s_last_play_ms > 45000UL) s_play_burst = 0;
    checkEvolution();
}

int PwnPet::getCareCooldownSec() {
    uint32_t now = millis();
    if (s_care_lock_until_ms > now) {
        return (int)((s_care_lock_until_ms - now + 999) / 1000);
    }
    return 0;
}

int PwnPet::getFeedCooldownSec() {
    uint32_t now = millis();
    if (s_feed_lock_until_ms > now) {
        return (int)((s_feed_lock_until_ms - now + 999) / 1000);
    }
    return 0;
}

int PwnPet::getPlayCooldownSec() {
    uint32_t now = millis();
    if (s_play_lock_until_ms > now) {
        return (int)((s_play_lock_until_ms - now + 999) / 1000);
    }
    return 0;
}

void PwnPet::setCustomSpeech(const char* text, uint32_t duration_ms) {
    if (!text || !text[0]) {
        s_custom_speech[0] = '\0';
        s_custom_speech_until_ms = 0;
        return;
    }
    snprintf(s_custom_speech, sizeof(s_custom_speech), "%s", text);
    s_custom_speech_until_ms = millis() + duration_ms;
}

const char* PwnPet::getCustomSpeech() {
    if (s_custom_speech[0] != '\0' && millis() < s_custom_speech_until_ms) {
        return s_custom_speech;
    }
    s_custom_speech[0] = '\0';
    return nullptr;
}

const char* PwnPet::pickFunnySpeech() {
    static int s_last_idx = -1;
    int total = sizeof(kFunnySpeeches) / sizeof(kFunnySpeeches[0]);
    int idx = random(0, total);
    if (idx == s_last_idx) idx = (idx + 1) % total;
    s_last_idx = idx;
    setCustomSpeech(kFunnySpeeches[idx], 6500);
    return kFunnySpeeches[idx];
}

bool PwnPet::tryPlay(int &cooldown_sec_out) {
    uint32_t now = millis();
    cooldown_sec_out = getPlayCooldownSec();
    if (cooldown_sec_out > 0) return false;

    s_last_play_ms = now;
    s_play_burst++;
    stats.happiness = constrain(stats.happiness + 7, 0, 100);
    if (stats.hunger > 15) stats.hunger = max(10, stats.hunger - 1); // Brincar gasta 1% de energia
    stats.total_interactions++;
    addXP(3);

    if (s_play_burst >= 4) {
        s_play_burst = 0;
        s_play_lock_until_ms = now + 22000UL; // Descanso curto apos 4 brincadeiras seguidas
    }
    return true;
}

bool PwnPet::tryCare(int &cooldown_sec_out) {
    uint32_t now = millis();
    cooldown_sec_out = getCareCooldownSec();
    if (cooldown_sec_out > 0) return false;

    s_last_care_ms = now;
    s_care_burst++;
    stats.happiness = constrain(stats.happiness + 4, 0, 100);
    stats.total_interactions++;
    addXP(2); // XP reduzido e balanceado (+2 XP por carinho)

    if (s_care_burst >= 3) {
        s_care_burst = 0;
        s_care_lock_until_ms = now + 30000UL; // Trava carinho por 30s apos 3 toques
    }
    return true;
}

bool PwnPet::tryFeed(int amount, int &cooldown_sec_out, bool &is_full_out) {
    uint32_t now = millis();
    is_full_out = false;
    cooldown_sec_out = getFeedCooldownSec();
    if (cooldown_sec_out > 0) return false;

    if (stats.hunger >= 95) {
        is_full_out = true;
        stats.hunger = 100;
        return false;
    }

    stats.hunger = constrain(stats.hunger + amount, 0, 100);
    stats.happiness = constrain(stats.happiness + 3, 0, 100);
    stats.total_interactions++;
    stats.last_feed = now;
    s_last_decay_ms = now;
    s_feed_burst++;
    addXP(4); // XP balanceado (+4 XP por refeicao valida)

    if (s_feed_burst >= 2 || stats.hunger >= 95) {
        s_feed_burst = 0;
        s_feed_lock_until_ms = now + 45000UL; // Trava comida por 45s para digestao
    }
    return true;
}

void PwnPet::feed(int amount) {
    int cd = 0;
    bool full = false;
    tryFeed(amount, cd, full);
}

void PwnPet::addHandshake() {
    stats.total_handshakes++;
    stats.total_interactions++;
    stats.happiness = constrain(stats.happiness + 10, 0, 100);
    addXP(25); // Recompensa real por captura EAPOL!
}

void PwnPet::addBLE() {
    uint32_t now = millis();
    stats.total_ble++;
    if (now - s_last_ble_xp_ms >= 8000UL) {
        s_last_ble_xp_ms = now;
        stats.total_interactions++;
        addXP(2);
    }
}

void PwnPet::addXP(int amount) {
    if (amount <= 0) return;
    stats.xp += amount;
    while (xpInCurrentLevel() >= xpForNextLevel()) {
        stats.level++;
        FaceHandler::triggerLevelUp(stats.level);
        save();
    }
}

bool PwnPet::onShake() {
    uint32_t now = millis();
    if (now - s_last_shake_ms < 10000UL) return false; // Cooldown de 10s no shake
    s_last_shake_ms = now;
    stats.total_interactions++;
    stats.happiness = constrain(stats.happiness + 3, 0, 100);
    addXP(2);
    return true;
}

void PwnPet::setMood(const char* mood) {
    if (!mood) return;
    ConfigManager::getInstance()->set("pet_mood", String(mood));
}

void PwnPet::checkEvolution() {
    int new_stage = stats.stage;
    if (stats.total_interactions >= 30 || stats.level >= 3) new_stage = max(new_stage, 1);
    if (stats.total_interactions >= 120 || stats.level >= 6) new_stage = max(new_stage, 2);
    if (stats.total_interactions >= 350 || stats.level >= 12) new_stage = max(new_stage, 3);
    if (new_stage != stats.stage) {
        stats.stage = new_stage;
        FaceHandler::setSkin(stats.stage);
        FaceHandler::triggerEvolution(stats.stage);
        save();
    }
}

void PwnPet::syncRTC() {
    rtc_save.pet_level = stats.level;
    rtc_save.pet_xp = stats.xp;
    rtc_save.pet_hunger = stats.hunger;
    rtc_save.pet_happiness = stats.happiness;
}

bool PwnPet::load() {
    if (SD_MMC.cardType() == CARD_NONE) return false;
    File f = SD_MMC.open(savePath);
    if (!f) return false;
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    stats.level = max(1, (int)(doc["level"] | 1));
    stats.xp = doc["xp"] | 0;
    stats.hunger = constrain((int)(doc["hunger"] | 78), 0, 100);
    stats.happiness = constrain((int)(doc["happiness"] | 75), 0, 100);
    stats.stage = constrain((int)(doc["stage"] | 0), 0, 3);
    stats.total_interactions = doc["interactions"] | 0;
    stats.total_handshakes = doc["handshakes"] | 0;
    stats.total_ble = doc["ble"] | 0;
    stats.name = doc["name"].as<String>();
    if (stats.name.length() == 0) stats.name = "Lele";
    return true;
}

bool PwnPet::save() {
    if (SD_MMC.cardType() == CARD_NONE) return false;
    File f = SD_MMC.open(savePath, FILE_WRITE);
    if (!f) return false;
    JsonDocument doc;
    doc["level"] = stats.level;
    doc["xp"] = stats.xp;
    doc["hunger"] = stats.hunger;
    doc["happiness"] = stats.happiness;
    doc["stage"] = stats.stage;
    doc["interactions"] = stats.total_interactions;
    doc["handshakes"] = stats.total_handshakes;
    doc["ble"] = stats.total_ble;
    doc["name"] = stats.name;
    serializeJson(doc, f);
    f.close();
    return true;
}

int PwnPet::getStage() { return stats.stage; }

const char* PwnPet::getStageName() {
    switch (stats.stage) {
        case 0: return "Ovo";
        case 1: return "Filhote";
        case 2: return "Cyber";
        case 3: return "Lenda";
        default: return "Cyber";
    }
}
