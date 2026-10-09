#ifndef RED_GATE_H
#define RED_GATE_H
//
// RedGate.h — gates compartilhados das operacoes RED (laboratorio).
//
// Fail-closed, mesma regra do WpsRed: sem ARM fisico, com allowlist vazia,
// alvo fora da allowcase ou SoC quente => RECUSA + auditoria em
// /logs/red_audit.jsonl. Este header e a FONTE dos macros de ARM/termico;
// WpsRed.h espelha para WPS_ARM_GPIO/WPS_THERMAL_MAX_C.
//
// Allowlist compartilhada com o WPS RED: /sd/allowlist/bssid.txt
// (um MAC por linha, "XX:XX:.. # comentario"; vazia => tudo recusado).
//

#include <Arduino.h>

// ---- ARM fisico (jumper/chave: nivel ALTO = armado) ------------------------
#ifdef RED_ARM_GPIO
  // ja definido via build_flags
#elif defined(WPS_ARM_GPIO)
  #define RED_ARM_GPIO WPS_ARM_GPIO
#else
  #define RED_ARM_GPIO 17         // GPIO17 livre neste build (ver pin_config.h)
#endif

#ifdef RED_ARM_ACTIVE_HIGH
  // ja definido
#elif defined(WPS_ARM_ACTIVE_HIGH)
  #define RED_ARM_ACTIVE_HIGH WPS_ARM_ACTIVE_HIGH
#else
  #define RED_ARM_ACTIVE_HIGH 1
#endif

#ifdef RED_THERMAL_MAX_C
  // ja definido
#elif defined(WPS_THERMAL_MAX_C)
  #define RED_THERMAL_MAX_C WPS_THERMAL_MAX_C
#else
  #define RED_THERMAL_MAX_C 80.0f
#endif

#define RED_ALLOW_MAX 32

class RedGate {
public:
    typedef void (*StatusCb)(const char* msg, uint32_t color);

    // Configura o GPIO de ARM (chame uma vez no boot).
    static void init();

    // ---- Gates -------------------------------------------------------------
    static bool isArmed();                       // GPIO, fail-closed
    static bool thermalOk();                     // temperatura do SoC
    static int  loadAllowlist(const char* path = "/allowlist/bssid.txt");
    static int  allowlistCount();
    static bool isAllowlisted(const uint8_t mac[6]);

    // Checagem completa de um alvo. Se liberado retorna nullptr; senao retorna
    // o motivo ("REFUSED_NOT_ARMED", ...), ja gravado na auditoria.
    static const char* checkTarget(const char* op, const uint8_t mac[6]);

    // Auditoria de TODA tentativa (start/stop/refuse) em /logs/red_audit.jsonl.
    static bool audit(const char* op, const uint8_t mac[6],
                      const char* event, const char* detail);

    // Aviso para a UI (opcional).
    static void setStatusCallback(StatusCb cb);
    static void emit(const char* msg, uint32_t color);
    static const char* lastResult();
};

#endif // RED_GATE_H
