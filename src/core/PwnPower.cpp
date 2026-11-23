#include "core/PwnPower.h"
#include "core/ConfigManager.h"
#include <Wire.h>
#include <esp32-hal-cpu.h>

static uint8_t mvToChgVolEnum(int mV) {
    if (mV <= 4000) return XPOWERS_AXP2101_CHG_VOL_4V;
    if (mV <= 4100) return XPOWERS_AXP2101_CHG_VOL_4V1;
    if (mV <= 4200) return XPOWERS_AXP2101_CHG_VOL_4V2;
    return XPOWERS_AXP2101_CHG_VOL_4V35;
}

void PwnPower::init() {
    pmu_ok = false;
    is_critical_flag = false;
    last_vbus = false;
    last_charging = false;

    if (!pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, -1, -1)) {
        Serial.println("[PwnPower] ERRO: AXP2101 nao encontrado no I2C!");
        return;
    }

    pmu_ok = true;
    Serial.println("[PwnPower] AXP2101 encontrado");

    // Habilitar trilhos de potencia necessarios para AMOLED
    pmu.setALDO1Voltage(1800);  // LCD VDDI 1.8V
    pmu.setALDO2Voltage(2800);  // VCI 2.8V
    pmu.setALDO3Voltage(3000);  // VDD 3.0V
    pmu.setALDO4Voltage(3300);  // VDDIO 3.3V
    pmu.setBLDO1Voltage(1800);  // VBL 1.8V

    pmu.enableALDO1();
    pmu.enableALDO2();
    pmu.enableALDO3();
    pmu.enableALDO4();
    pmu.enableBLDO1();

    pmu.enableBattVoltageMeasure();
    pmu.enableVbusVoltageMeasure();
    pmu.enableTemperatureMeasure();

    configureCharging();

    // Carregar configuracoes persistidas
    ConfigManager* cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_battery_capacity_mah")) {
        battery_capacity_mah = constrain(cfg->getInt("pwr_battery_capacity_mah", 1500), 100, 3000);
    }
    if (cfg->has("pwr_charge_current_ma")) {
        setChargeCurrentMa(cfg->getInt("pwr_charge_current_ma", 200));
    }
    if (cfg->has("pwr_boot_count")) {
        boot_count = (uint32_t)cfg->getInt64("pwr_boot_count", 0);
    }
    if (cfg->has("pwr_cpu_freq_max")) {
        int mhz = cfg->getInt("pwr_cpu_freq_max", 240);
        if (mhz == 80 || mhz == 160 || mhz == 240) setCpuFrequencyMhz(mhz);
    }

    Serial.println("[PwnPower] PMU inicializado com sucesso");
}

void PwnPower::configureCharging() {
    if (!pmu_ok) return;
    pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_200MA);
    pmu.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
    pmu.enableCellbatteryCharge();
}

void PwnPower::setBatteryCapacity(int mah) {
    battery_capacity_mah = constrain(mah, 100, 3000);
    ConfigManager::getInstance()->set("pwr_battery_capacity_mah", (int64_t)battery_capacity_mah);
}

void PwnPower::setChargeCurrentMa(int ma) {
    if (!pmu_ok) return;
    if (ma <= 100) pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_100MA);
    else if (ma <= 150) pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_150MA);
    else if (ma <= 200) pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_200MA);
    else if (ma <= 300) pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_300MA);
    else pmu.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_400MA);
    ConfigManager::getInstance()->set("pwr_charge_current_ma", (int64_t)ma);
}

void PwnPower::setPerformanceMode(int mode) {
    int mhz = 240;
    if (mode <= 0) mhz = 80;
    else if (mode == 1) mhz = 160;
    else mhz = 240;
    setCpuFrequencyMhz(mhz);
    ConfigManager::getInstance()->set("pwr_cpu_freq_max", (int64_t)mhz);
    Serial.printf("[PwnPower] CPU ajustada para %d MHz (mode=%d)\n", mhz, mode);
}

void PwnPower::monitor() {
    if (!pmu_ok) return;

    bool vbus = pmu.isVbusIn();
    bool charging = pmu.isCharging();

    if (vbus != last_vbus) {
        last_vbus = vbus;
        Serial.printf("[PwnPower] VBUS %s\n", vbus ? "CONECTADO" : "DESCONECTADO");
    }

    if (charging != last_charging) {
        last_charging = charging;
        Serial.printf("[PwnPower] Carregamento %s\n", charging ? "INICIOU" : "PAROU");
    }

    int pct = getBatteryPercent();
    int mv  = (int)(getBatteryVoltage() * 1000.0f);
    int low_mv = getBatteryLowThreshold();

    bool low_now = (pct <= 10) || (mv > 500 && mv <= low_mv && !charging);
    if (low_now && !is_critical_flag) {
        setCriticalFlag(true);
        Serial.println("[PwnPower] ALERTA: Bateria critica!");
        if (getRebootOnLowBatt() && !vbus && pct <= 3) {
            enterDeepSleep();
        }
    } else if (!low_now && pct > 15 && is_critical_flag) {
        setCriticalFlag(false);
    }
}

bool PwnPower::isCharging() {
    return pmu_ok && pmu.isCharging();
}

float PwnPower::getBatteryVoltage() {
    if (!pmu_ok) return 0.0f;
    return pmu.getBattVoltage() / 1000.0f;
}

int PwnPower::getBatteryPercent() {
    if (!pmu_ok) return 0;
    if (pmu.isBatteryConnect()) {
        int p = pmu.getBatteryPercent();
        if (p >= 0) return constrain(p, 0, 100);
    }
    float v = getBatteryVoltage();
    if (v <= 3.0f) return 0;
    if (v >= 4.2f) return 100;
    return constrain((int)((v - 3.0f) / 1.2f * 100.0f), 0, 100);
}

float PwnPower::getTemperature() {
    if (!pmu_ok) return 0.0f;
    return pmu.getTemperature();
}

void PwnPower::enterDeepSleep() {
    Serial.println("[PwnPower] Entrando em deep sleep...");
    if (pmu_ok) {
        pmu.disableALDO1();
        pmu.disableALDO2();
        pmu.disableALDO3();
        pmu.disableALDO4();
        pmu.disableBLDO1();
    }
    esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0); // Acorda pelo botao BOOT
    esp_deep_sleep_start();
}

void PwnPower::setCriticalFlag(bool flag) { is_critical_flag = flag; }
bool PwnPower::isCritical() { return is_critical_flag; }

void PwnPower::setBatteryLowThreshold(int mV) {
    battery_low_threshold_mV = constrain(mV, 2800, 3500);
    ConfigManager::getInstance()->set("pwr_battery_low_mv", (int64_t)battery_low_threshold_mV);
}

int PwnPower::getBatteryLowThreshold() {
    ConfigManager* cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_battery_low_mv")) return (int)cfg->getInt64("pwr_battery_low_mv", 3000);
    return battery_low_threshold_mV;
}

void PwnPower::setChargeVoltage(int mV) {
    charge_target_voltage_mV = constrain(mV, 4000, 4350);
    ConfigManager::getInstance()->set("pwr_charge_voltage_mv", (int64_t)charge_target_voltage_mV);
    if (pmu_ok) {
        pmu.setChargeTargetVoltage(mvToChgVolEnum(charge_target_voltage_mV));
    }
}

int PwnPower::getChargeVoltage() {
    ConfigManager* cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_charge_voltage_mv")) return (int)cfg->getInt64("pwr_charge_voltage_mv", 4200);
    return charge_target_voltage_mV;
}

void PwnPower::setOvercurrentProtection(bool en) {
    overcurrent_protection_en = en;
    ConfigManager::getInstance()->set("pwr_oc_protection", en);
}

bool PwnPower::getOvercurrentProtection() {
    ConfigManager* cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_oc_protection")) return cfg->getBool("pwr_oc_protection");
    return overcurrent_protection_en;
}

void PwnPower::setRebootOnLowBatt(bool en) {
    reboot_on_low_batt = en;
    ConfigManager::getInstance()->set("pwr_reboot_on_low", en);
}

bool PwnPower::getRebootOnLowBatt() {
    ConfigManager* cfg = ConfigManager::getInstance();
    if (cfg->has("pwr_reboot_on_low")) return cfg->getBool("pwr_reboot_on_low");
    return reboot_on_low_batt;
}

uint32_t PwnPower::getBootCount() { return boot_count; }

void PwnPower::incrementBootCount() {
    boot_count++;
    ConfigManager::getInstance()->set("pwr_boot_count", (int64_t)boot_count);
    rtc_save.boot_count = boot_count;
}
