#ifndef DEAUTH_H
#define DEAUTH_H
//
// Deauth.h — deauth/disassoc dirigido (RED de laboratorio).
//
// Gates (fail-closed): RedGate = ARM fisico + allowlist de BSSID + termico,
// auditoria de TODA tentativa em /logs/red_audit.jsonl.
// Limites: janela maxima de 30 s por ativacao (auto-stop), taxa limitada
// (20..2000 ms), alvo SEMPRE da allowlist (nunca coringa).
//
// Nao faz: flood ilimitado, ataque a redirecionador/PMF, ataques fora da
// allowlist, desativacao do gate.
//
// Uso:  Deauth::init() no setup;  Deauth::tick() a cada loop;
//       Deauth::startAuto()/stop() via WiFiTools::enableDeauth().
//
#include <Arduino.h>

class Deauth {
public:
    typedef void (*StatusCb)(const char* msg, uint32_t color);

    static void init();
    static void setStatusCallback(StatusCb cb);

    // Delay entre ciclos de TX (clamp 20..2000 ms).
    static void setInterval(uint32_t ms);

    // API usada pela UI (WiFiTools::enableDeauth).
    static void setEnabled(bool en);

    // Alvo: proximo BSSID do inventario que esteja na allowlist.
    static void cycleTarget();                 // so seleciona (audita se vazio)
    static bool startAuto();                   // seleciona + inicia
    static bool start(const uint8_t bssid[6], uint8_t channel);
    static void stop(const char* reason);

    static void tick();                        // chame ~1x por loop
    static bool isActive();
    static int  framesSent();
    static int  secondsRemaining();
    static int  targetIndex();
    static const char* lastResult();           // "OK" ou motivo da recusa
};

#endif // DEAUTH_H
