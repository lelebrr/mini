#ifndef BLE_BLUE_H
#define BLE_BLUE_H
//
// BleBlue.h — BLE BLUE (defensivo): parser de AD, classificação de vendor e
// inventário. Alimentado pelo payload cru do scan (PwnBLE / Bluedroid).
// NÃO transmite, NÃO conecta, NÃO ataca.
//
// Integracao: o callback de scan (PwnBLE) chama onAdv() com o AD cru. O parse
// e a atualização do inventário acontecem ali mesmo (barato, POD); o observer
// (BleIds) é notificado DEPOIS de soltar o lock — nunca chama código externo
// dentro de seção crítica.
//

#include "BleCommon.h"

class BleBlue {
public:
    static const int MAX_DEV = 96;

    static void init();

    // Alimentado pelo callback de scan (contexto da task BT).
    static void onAdv(const uint8_t* payload, uint16_t len,
                      const uint8_t addr[6], uint8_t addr_type, int8_t rssi);

    // Observer opcional (BleIds engancha aqui) — chamado a cada advertising.
    typedef void (*Observer)(const BleDevice* dev, const BleParsed* parsed);
    static void setObserver(Observer cb);

    // ---- Parser puro (à prova de truncar) — usado também nos testes ----------
    static bool parseAdv(const uint8_t* payload, uint16_t len, BleParsed* out);
    // Classificação de vendor a partir de um BleParsed já preenchido.
    // Delega para classifyVendor() (BleCommon.h) — fonte única de verdade.
    static BleVendor classify(const BleParsed* p);

    // ---- Inventário ----------------------------------------------------------
    static int  count();
    static const BleDevice* get(int i);
    static const BleDevice* findByAddr(const uint8_t addr[6]);
    static void clear();
    static int countHid();
    static int countVendor(BleVendor v);

    // ---- Relatório -----------------------------------------------------------
    static String reportSection();
    static bool writeReport(const char* path = "/reports/ble_inventory.md");

    // ---- Análise (BLUE, somente leitura) -------------------------------------
    // Primeiro device com RSSI >= min_rssi (sinal mais forte que o limiar).
    static const BleDevice* findByRssi(int8_t min_rssi);
    static int  countByRssi(int8_t min_rssi);
    // Resumo "vendor: n" de todos os vendors presentes no inventário.
    static String getVendorStats();
    // Seção de relatório restrita a um vendor.
    static String reportByVendor(BleVendor v);

    // Heurística de conectabilidade a partir do AD (Flags + natureza do vendor).
    static bool isConnectable(const BleDevice* dev);

    // ---- Debug / stats -------------------------------------------------------
    static uint32_t getLastScanMs();   // millis() do último advertising visto
    static int    getScanCount();      // total de advertising aceitos

private:
    static BleDevice _dev[MAX_DEV];
    static Observer _obs;
    static portMUX_TYPE _mux;
    static uint32_t _last_scan_ms;
    static int _scan_count;
    static BleDevice* _slotFor(const uint8_t addr[6]);  // acha/cria slot
};

#endif // BLE_BLUE_H
