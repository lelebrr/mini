#ifndef BLE_GATT_H
#define BLE_GATT_H
//
// BleGatt.h — GATT audit BLUE, SÓ allowlist. Conecta como central a um alvo
// autorizado, enumera serviços/characteristics, marca WRITE exposta e gera
// relatório gatt-<MAC>.md. Read-only: NÃO escreve em characteristic, NÃO ataca.
//
// O corpo real (Bluedroid BLEClient) compila no firmware (ARDUINO). No host de
// teste, a lógica pura (allowlist, props, relatório) é compilada e testada; a
// conexão em si não roda no host.
//

#include "BleCommon.h"

// Bits de propriedade de characteristic (BLE spec)
#define GATT_PROP_BROADCAST   0x01
#define GATT_PROP_READ        0x02
#define GATT_PROP_WRITE_NR    0x04
#define GATT_PROP_WRITE       0x08
#define GATT_PROP_NOTIFY      0x10
#define GATT_PROP_INDICATE    0x20
#define GATT_PROP_SIGNED_WR   0x40

// Structs GATT
struct GattChar {
    char    svc_uuid[40];
    char    chr_uuid[40];
    uint8_t props;
    bool    open_write;   // heuristica: writable enumeravel -> revisar
};

class BleGatt {
public:
    static const int MAX_CHARS = 64;

    static void init();

    // Allowlist (mesma /allowlist/ble.txt = enderecos autorizados).
    static int  loadAllowlist(const char* path = "/allowlist/ble.txt");
    static bool isAllowed(const uint8_t addr[6]);
    static int  allowlistCount();

    // Auditor real (central Bluedroid). Retorna numero de characteristics,
    // -1 recusado (fora da allowlist), -2 falha de conexao.
    static int  audit(const uint8_t addr[6]);

    // Acesso aos resultados da ULTIMA auditoria (cache por alvo).
    static int  count();
    static const GattChar* get(int i);
    static bool lastTargetIs(const uint8_t addr[6]);

    // ---- Puros (testáveis no host) ------------------------------------------
    static bool isOpenWrite(uint8_t props);
    static void propsString(uint8_t props, char* out, size_t cap);  // "R W Wnr N I"
    static String formatReport(const uint8_t addr[6], const GattChar* chars, int n);

    // ---- Consultas BLUE sobre o cache da ultima auditoria --------------------
    // Copia as props de cada characteristic do alvo auditado; retorna o total.
    static uint8_t getProps(const uint8_t addr[6], uint8_t out_props[MAX_CHARS]);
    static bool hasNotify(const uint8_t addr[6]);
    static bool hasIndicate(const uint8_t addr[6]);
    // Servicos (UUIDs de servico unicos) vistos na ultima auditoria.
    static bool getServiceUuids(const uint8_t addr[6], String out_uuids[8], int* n_svc);
    // Dump da ultima auditoria na serial (debug).
    static void debugReport(const uint8_t addr[6]);

private:
    static GattChar _chars[MAX_CHARS];
    static int      _n;
    static uint8_t  _last_target[6];
    static bool     _last_target_valid;
    static void _auditLog(const uint8_t addr[6], const char* event, const char* detail);
    static bool _writeReport(const uint8_t addr[6]);
};

// Helper: procurar um UUID 16-bit numa lista de service UUIDs.
static inline bool bleHasServiceUuid(uint16_t uuid16, const uint16_t* svc16, int n) {
    if (!svc16 || n <= 0) return false;
    for (int i = 0; i < n; i++) if (svc16[i] == uuid16) return true;
    return false;
}

static inline bool bleCharIsReadable(uint8_t props) {
    return (props & GATT_PROP_READ) != 0;
}
static inline bool bleCharIsWritable(uint8_t props) {
    return (props & (GATT_PROP_WRITE | GATT_PROP_WRITE_NR)) != 0;
}
static inline bool bleCharIsNotify(uint8_t props) {
    return (props & GATT_PROP_NOTIFY) != 0;
}
static inline bool bleCharIsIndicate(uint8_t props) {
    return (props & GATT_PROP_INDICATE) != 0;
}

#endif // BLE_GATT_H
