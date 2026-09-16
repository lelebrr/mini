#ifndef IR_REMOTE_H
#define IR_REMOTE_H
//
// IrRemote.h — subsistema IR do Mini Lele: RECEPTOR (aprendizado/cópia) e
// EMISSOR (controles pré-configurados + sinais aprendidos + ar-condicionado).
//
// Hardware (portas livres da placa — ver docs/IR.md e HARDWARE.md):
//   * Receptor IR (TSOP38238/VS1838B/TL1838)  -> IR_RX_GPIO  (default 18)
//   * Emissor IR (LED 940 nm + transistor)    -> IR_TX_GPIO  (default 47)
// Ambos configuráveis por build_flags no platformio.ini, como o WPS_ARM_GPIO.
//
// Biblioteca: crankyoldgit/IRremoteESP8266 (>=2.9.0).
//   NOTA IMPORTANTE: no ESP32 ela NÃO usa RMT — o emissor é PWM de software
//   (IRtimer/delayMicroseconds) e o receptor usa um timer de hardware + leitura
//   do GPIO. Portanto NÃO há conflito de canais RMT com o LED WS2812 (GPIO38).
//
#include <Arduino.h>
#include <IRremoteESP8266.h>
#include "IrCatalog.h"

// ---- Pinos default (mudáveis em platformio.ini) ----------------------------
#ifndef IR_RX_GPIO
#define IR_RX_GPIO        18      // receptor: OUT do TSOP/VS1838B
#endif
#ifndef IR_TX_GPIO
#define IR_TX_GPIO        47      // emissor: base do transistor do LED IR
#endif
#ifndef IR_CAPTURE_BUF
#define IR_CAPTURE_BUF    1500    // amostras de 2 us (cobre ACs longos)
#endif
#ifndef IR_TIMEOUT_MS
#define IR_TIMEOUT_MS     50      // janela de gap entre marcas (ms)
#endif

// Um sinal IR (capturado ou aprendido). O raw vive no buffer do IrRemote.
struct IrSignal {
    char          name[28];
    decode_type_t proto;
    uint64_t      value;
    uint32_t      address;
    uint32_t      command;
    uint16_t      bits;
    uint16_t      khz;
    uint16_t      repeat;
    uint16_t      raw_len;      // 0 = sem raw (só protocolo+valor)
    bool          has_value;    // protocolo conhecido (não-UNKNOWN) e sem state
    bool          is_ac;        // protocolo de AC (state[] — replay via raw)
};

class IrRemote {
public:
    static const int MAX_LEARNED  = 24;
    static const int MAX_PROFILES = 8;

    // ---- ciclo de vida -----------------------------------------------------
    static void init();                 // setup(): aloca e liga o receptor
    static void poll();                 // loop(): decode (não bloqueante)
    static void tick();                 // 1 Hz: timers/copy timeout/blast
    static bool isReady();
    static bool rxReady();
    static bool txReady();

    // ---- receptor / modo cópia --------------------------------------------
    static bool listen(bool on);
    static bool isListening();
    static void armCopy(bool on);
    static bool isCopyArmed();
    static bool hasLast();
    static const IrSignal& last();
    static String lastText();           // "NEC 32b 0x20DF10EF"
    static String lastDetail();         // dump multiline (protocolo/AC/raw)
    static uint32_t captureCount();
    static uint32_t lastCaptureMs();

    // ---- emissor -----------------------------------------------------------
    static bool sendSignal(const IrSignal& s, uint8_t repeats = 0);
    static bool replayLast();
    static bool sendKey(int brandIdx, IrKey key);
    static bool sendHex(decode_type_t proto, uint64_t value, uint16_t bits);
    static bool sendRawList(const uint16_t* buf, uint16_t len, uint16_t khz);
    static bool busy();

    // ---- sinais aprendidos (modo cópia) ------------------------------------
    static int  learnedCount();
    static const IrSignal* learned(int i);
    static int  saveLastAs(const char* name);     // -1 = erro
    static bool replayLearned(int i);
    static bool deleteLearned(int i);
    static bool bindLearned(int i, IrKey key);    // mapeia tecla -> aprendido
    static int  slotFor(IrKey key);               // -1 = não mapeado

    // ---- categoria / marca atual ------------------------------------------
    static int  category();
    static void setCategory(int cat);
    static int  brandIdx();
    static void setBrandIdx(int idx);
    static void cycleBrand(int delta);
    static const char* brandName();
    static const char* brandModel();
    static bool brandHasCodes();

    // ---- ar-condicionado ---------------------------------------------------
    static bool acOn();     static int acTemp();  static int acMode();
    static int  acFan();    static int acSwing();
    static void acSetOn(bool on);
    static void acSetTemp(int tempC);
    static void acCycleMode(int delta);
    static void acCycleFan(int delta);
    static void acCycleSwing(int delta);
    static String acStateText();

    // ---- "blast" (varredura de POWER p/ achar a marca) ---------------------
    static void blastStart(IrCategory cat);
    static void blastStop();
    static bool blastActive();
    static int  blastProgress();
    static int  blastTotal();
    static const char* blastLabel();

    // ---- persistência / console -------------------------------------------
    static bool saveProfiles();
    static bool loadProfiles();
    static void handleCommand(const String& line);   // "ir ..." no console
    static String statusText();
};

#endif // IR_REMOTE_H