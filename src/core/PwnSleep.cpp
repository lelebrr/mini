#include "core/PwnSleep.h"
#include "core/ConfigManager.h"
#include "esp_sleep.h"

void PwnSleep::init(BrightnessFn fn, int brightness, int timeout_s, bool deep, int deep_s) {
    set_brightness = fn;
    full_brightness = brightness;
    dim_after_s = timeout_s;
    off_after_s = timeout_s * 2;
    deep_after_s = deep_s;
    deep_enabled = deep;
    last_activity_ms = millis();
    dimmed = false;
    screen_off = false;
    Serial.println("[PwnSleep] Controle de sono inicializado");
}

void PwnSleep::tick() {
    uint32_t elapsed = (millis() - last_activity_ms) / 1000;
    if (screen_off) return;

    if (elapsed > off_after_s) {
        if (!screen_off) {
            screen_off = true;
            if (set_brightness) set_brightness(0);
            Serial.println("[PwnSleep] Tela desligada");
        }
    } else if (elapsed > dim_after_s) {
        if (!dimmed) {
            dimmed = true;
            if (set_brightness) set_brightness(full_brightness / 4);
            Serial.println("[PwnSleep] Brilho reduzido");
        }
    }
}

void PwnSleep::notifyActivity() {
    last_activity_ms = millis();
    if (screen_off) {
        screen_off = false;
        if (set_brightness) set_brightness(full_brightness);
    }
    if (dimmed) {
        dimmed = false;
        if (set_brightness) set_brightness(full_brightness);
    }
}

bool PwnSleep::isScreenOff() { return screen_off; }
bool PwnSleep::isDimmed() { return dimmed; }

void PwnSleep::setDimTimeout(int s) {
    dim_after_s = s;
    ConfigManager::getInstance()->set("disp_timeout_sec", (int64_t)s);
}

void PwnSleep::setOffTimeout(int s) {
    off_after_s = s;
}

void PwnSleep::setScreenOnTimeout(int s) {
    // Implement screen on timeout if needed
}

int PwnSleep::getScreenOnTimeout() {
    return dim_after_s;
}

void PwnSleep::setDimLevelPercent(int percent) {
    // Convert percent to brightness (0-255)
    int val = (int)(255.0 * percent / 100.0);
    if (set_brightness) set_brightness(val);
    ConfigManager::getInstance()->set("disp_brightness", (int64_t)val);
}

int PwnSleep::getDimLevelPercent() {
    int val = ConfigManager::getInstance()->getInt("disp_brightness", 200);
    return (int)(val * 100 / 255.0);
}

void PwnSleep::setSleepEnable(bool en) {
    deep_enabled = en;
    ConfigManager::getInstance()->set("pwr_deep_sleep_enabled", en);
}

bool PwnSleep::isSleepEnabled() {
    ConfigManager *cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_deep_sleep_enabled")) return cfg->getBool("pwr_deep_sleep_enabled");
    return deep_enabled;
}

uint32_t PwnSleep::getLastActivityMs() {
    return last_activity_ms;
}

void PwnSleep::turnScreenOff() {
    // Apaga a tela imediatamente (backlight 0), sem esperar o timeout
    if (!screen_off) {
        screen_off = true;
        dimmed = false;
        if (set_brightness) set_brightness(0);
        Serial.println("[PwnSleep] Tela desligada pelo botao");
    }
}

// ---------------------------------------------------------------------------
// Deep sleep: SoC dorme e acorda por timer (deep_after_s).
// A luz/AMOLED fica sem atualizacao durante o sono; a UI chama isto pelo
// menu de energia ("Desligar").
// ---------------------------------------------------------------------------
void PwnSleep::enterDeep() {
    if (set_brightness) set_brightness(0);
    delay(60);                                   // deixa o backlight apagar
    uint32_t secs = (deep_after_s > 0) ? (uint32_t)deep_after_s : 60;
    Serial.printf("[PwnSleep] deep sleep por %u s...\n", secs);
    esp_sleep_enable_timer_wakeup((uint64_t)secs * 1000000ULL);
    esp_deep_sleep_start();                      // nao retorna
}

void PwnSleep::setDeepEnabled(bool en) {
    deep_enabled = en;
    ConfigManager::getInstance()->set("pwr_deep_sleep_enabled", en);
}
