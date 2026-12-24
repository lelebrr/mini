// WifiAnalyzer — site-survey 2.4 GHz read-only a partir do inventário do
// sniffer (WiFiTools). Só análise/leitura; não transmite, não ataca.
// O núcleo (WifiSurvey) é puro e testável; wifi_analysis_report() é o wrapper
// que itera WiFiTools::getAllDevices() e formata.
#ifndef WIFI_ANALYZER_H
#define WIFI_ANALYZER_H

#include <Arduino.h>
#include <stdint.h>

struct WifiSurvey {
    int total;
    int per_ch[15];     // índices 1..14 (0 não usado)
    int open_cnt;       // privacy bit 0
    int prot_cnt;       // privacy bit != 0 (robusto p/ ambos os encodings)
    int eapol_cnt;      // APs com handshake EAPOL visto
    int best_rssi;      // RSSI mais forte (-127 se vazio)
    int busiest_ch;     // canal com mais APs (0 se vazio)
};

void wifi_survey_reset(WifiSurvey& s);
// enc_privacy: 0 = aberta; qualquer outro = protegida.
void wifi_survey_add(WifiSurvey& s, int channel, int rssi, uint8_t enc_privacy, bool has_eapol);
void wifi_survey_finalize(WifiSurvey& s);

// Relatório Markdown pronto p/ serial/SD/UI (itera getAllDevices()).
String wifi_analysis_report();

#endif // WIFI_ANALYZER_H
