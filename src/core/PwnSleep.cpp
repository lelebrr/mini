#include "core/PwnSleep.h"
#include "core/PwnPower.h"
#include "core/PwnUI.h"
#include "core/ConfigManager.h"
#include "AudioHandler.h"
#include "esp_sleep.h"
#include <WiFi.h>
#include <esp32-hal-cpu.h>
#include <math.h>

static int s_raise_streak = 0;
static int s_lower_streak = 0;

static void setEcoCpuMode(bool eco) {
    if (eco == PwnSleep::low_power_cpu_active) return;
    PwnSleep::low_power_cpu_active = eco;
    if (eco) {
        if (getCpuFrequencyMhz() != 80) {
            setCpuFrequencyMhz(80);
        }
        WiFi.setSleep(true);
    } else {
        int target_mhz = ConfigManager::getInstance()->getInt("pwr_cpu_freq_max", 240);
        if (target_mhz != 80 && target_mhz != 160 && target_mhz != 240) target_mhz = 240;
        if ((int)getCpuFrequencyMhz() != target_mhz) {
            setCpuFrequencyMhz(target_mhz);
        }
    }
}

void PwnSleep::init(BrightnessFn fn, int brightness, int timeout_s, bool deep, int deep_s) {
    set_brightness = fn;
    full_brightness = constrain(brightness, 15, 255);
    dim_after_s = constrain(timeout_s, 5, 300);
    off_after_s = dim_after_s * 2;
    deep_after_s = max(deep_s, 30);
    deep_enabled = deep;
    wrist_wake_enabled = ConfigManager::getInstance()->getBool("pwr_wrist_wake", true);
    wrist_raised = true;
    woken_by_wrist = false;
    low_power_cpu_active = false;
    last_activity_ms = millis();
    dimmed = false;
    screen_off = false;
    WiFi.setSleep(true); // Modem sleep economiza ~45mA quando ocioso
    Serial.printf("[PwnSleep] Controle de sono inicializado (Raise-to-Wake=%s)\n",
                  wrist_wake_enabled ? "ON" : "OFF");
}

void PwnSleep::tick() {
    uint32_t elapsed_ms = millis() - last_activity_ms;
    uint32_t elapsed = elapsed_ms / 1000;

    if (screen_off) {
        setEcoCpuMode(true);
        if (deep_enabled && deep_after_s > 0 && elapsed > (uint32_t)(off_after_s + deep_after_s)) {
            enterDeep();
        }
        return;
    }

    // Se o usuario esta apenas na tela do Relogio (Tile 6) ou acordou levantando o pulso
    // sem tocar na tela, economiza bateria: reduz CPU para 80MHz apos 2s e apaga rapido (6s)
    bool on_watchface = (PwnUI::getCurrentTile() == 6);
    if ((on_watchface || woken_by_wrist) && elapsed >= 2) {
        setEcoCpuMode(true);
    }

    uint32_t effective_dim_s = dim_after_s;
    uint32_t effective_off_s = off_after_s;
    if (woken_by_wrist) {
        // Olhada rapida no pulso: escurece em 4s, apaga totalmente em 6s (ou antes se abaixar o pulso!)
        effective_dim_s = 4;
        effective_off_s = 6;
    } else if (on_watchface) {
        // Na tela do Relogio sem mexer: escurece em 5s, apaga em 8s
        effective_dim_s = (uint32_t)min(dim_after_s, 5);
        effective_off_s = (uint32_t)min(off_after_s, 8);
    }

    if (elapsed >= effective_off_s) {
        turnScreenOff();
    } else if (elapsed >= effective_dim_s) {
        if (!dimmed) {
            dimmed = true;
            setEcoCpuMode(true);
            if (set_brightness) set_brightness(max(10, full_brightness / 5));
            Serial.println("[PwnSleep] Brilho reduzido + CPU Eco 80MHz");
        }
    }
}

void PwnSleep::notifyActivity() {
    last_activity_ms = millis();
    woken_by_wrist = false; // Toque real do dedo mantem tempo normal
    setEcoCpuMode(false);
    if (screen_off || dimmed) {
        screen_off = false;
        dimmed = false;
        if (PwnUI::isScreensaverActive()) PwnUI::showScreensaver(false);
        if (set_brightness) set_brightness(full_brightness);
    }
}

void PwnSleep::notifyWristRaise() {
    last_activity_ms = millis();
    wrist_raised = true;
    if (screen_off || dimmed || PwnUI::isScreensaverActive()) {
        bool was_off = screen_off;
        screen_off = false;
        dimmed = false;
        woken_by_wrist = true;
        // Mantem CPU em 80 MHz durante a olhada de relogio para gastar quase zero bateria!
        setEcoCpuMode(true);
        if (PwnUI::isScreensaverActive()) PwnUI::showScreensaver(false);
        if (was_off) {
            // Mostra imediatamente o Relogio (Horas, Data, Bateria) ao levantar o pulso!
            PwnUI::setTile(6);
        }
        if (set_brightness) set_brightness(full_brightness);
        Serial.println("[PwnSleep] Pulso levantado -> Tela acesa no Relogio (80MHz Eco)");
    }
}

void PwnSleep::updateWristGesture(float ax, float ay, float az) {
    if (!wrist_wake_enabled) return;

    float mag = sqrtf(ax * ax + ay * ay + az * az);
    // Ignora picos bruscos de aceleracao (> 1.45G); avalia postura estavel do pulso (~1.0G)
    bool stable_g = (mag >= 0.72f && mag <= 1.42f);

    // Postura de olhar o relogio: tela apontada para o rosto (Z positivo dominante, pitch/roll moderados)
    bool viewing_pose = stable_g && (az >= 0.52f) && (fabsf(ax) <= 0.65f) && (ay >= -0.80f && ay <= 0.48f);

    // Postura de braco abaixado / virado para fora
    bool lowered_pose = (az <= 0.22f) || (fabsf(ax) >= 0.74f) || (ay >= 0.62f) || (ay <= -0.85f);

    if (viewing_pose) {
        s_lower_streak = 0;
        if (!wrist_raised) {
            if (++s_raise_streak >= 3) { // ~120ms sustentado na posicao de leitura
                s_raise_streak = 0;
                notifyWristRaise();
            }
        }
    } else if (lowered_pose) {
        s_raise_streak = 0;
        if (wrist_raised || !screen_off) {
            if (++s_lower_streak >= 6) { // ~240ms com pulso abaixado
                s_lower_streak = 0;
                wrist_raised = false;
                // Se esta no Relogio (Tile 6), no AOD, ou acordou pelo pulso, apaga a tela IMEDIATAMENTE ao abaixar!
                uint32_t since_touch_ms = millis() - last_activity_ms;
                if (!screen_off && (woken_by_wrist || PwnUI::getCurrentTile() == 6 || since_touch_ms > 2500)) {
                    Serial.println("[PwnSleep] Pulso abaixado -> Apagando tela AMOLED imediatamente!");
                    turnScreenOff();
                }
            }
        }
    }
}

void PwnSleep::setWristWakeEnabled(bool en) {
    wrist_wake_enabled = en;
    ConfigManager::getInstance()->set("pwr_wrist_wake", en);
}

bool PwnSleep::isWristWakeEnabled() {
    return wrist_wake_enabled;
}

bool PwnSleep::isWristRaised() {
    return wrist_raised;
}

bool PwnSleep::isScreenOff() { return screen_off; }
bool PwnSleep::isDimmed() { return dimmed; }

void PwnSleep::setDimTimeout(int s) {
    dim_after_s = constrain(s, 5, 300);
    off_after_s = dim_after_s * 2;
    ConfigManager::getInstance()->set("disp_timeout_sec", (int64_t)dim_after_s);
}

void PwnSleep::setOffTimeout(int s) {
    off_after_s = constrain(s, 10, 600);
}

void PwnSleep::setScreenOnTimeout(int s) {
    setDimTimeout(s);
}

int PwnSleep::getScreenOnTimeout() {
    return dim_after_s;
}

void PwnSleep::setDimLevelPercent(int percent) {
    percent = constrain(percent, 5, 100);
    int val = constrain((int)(255.0f * percent / 100.0f), 15, 255);
    full_brightness = val;
    if (!screen_off && set_brightness) set_brightness(val);
    ConfigManager::getInstance()->set("disp_brightness", (int64_t)val);
}

int PwnSleep::getDimLevelPercent() {
    int val = ConfigManager::getInstance()->getInt("disp_brightness", full_brightness);
    return constrain((int)(val * 100 / 255.0f), 5, 100);
}

void PwnSleep::setSleepEnable(bool en) {
    deep_enabled = en;
    ConfigManager::getInstance()->set("pwr_deep_sleep_enabled", en);
}

bool PwnSleep::isSleepEnabled() {
    ConfigManager* cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_deep_sleep_enabled")) return cfg->getBool("pwr_deep_sleep_enabled");
    return deep_enabled;
}

uint32_t PwnSleep::getLastActivityMs() {
    return last_activity_ms;
}

void PwnSleep::turnScreenOff() {
    if (!screen_off) {
        screen_off = true;
        dimmed = false;
        woken_by_wrist = false;
        if (PwnUI::isScreensaverActive()) PwnUI::showScreensaver(false);
        if (set_brightness) set_brightness(0);
        setEcoCpuMode(true);
        Serial.println("[PwnSleep] Tela AMOLED apagada (0mA) + CPU 80MHz Eco");
    }
}

void PwnSleep::enterDeep() {
    if (set_brightness) set_brightness(0);
    delay(40);
    uint32_t secs = (deep_after_s > 0) ? (uint32_t)deep_after_s : 60;
    Serial.printf("[PwnSleep] deep sleep (wakeup BOOT / %u s)...\n", secs);
    esp_sleep_enable_timer_wakeup((uint64_t)secs * 1000000ULL);
    PwnPower::enterDeepSleep();
}

void PwnSleep::setDeepEnabled(bool en) {
    setSleepEnable(en);
}
