#include "WifiAnalyzer.h"
#include "WiFiTools.h"

void wifi_survey_reset(WifiSurvey& s) {
    s.total = 0;
    for (int i = 0; i < 15; i++) s.per_ch[i] = 0;
    s.open_cnt = s.prot_cnt = s.eapol_cnt = 0;
    s.best_rssi = -127;
    s.busiest_ch = 0;
}

void wifi_survey_add(WifiSurvey& s, int channel, int rssi, uint8_t enc_privacy, bool has_eapol) {
    s.total++;
    if (channel >= 1 && channel <= 14) s.per_ch[channel]++;
    if (enc_privacy == 0) s.open_cnt++; else s.prot_cnt++;
    if (has_eapol) s.eapol_cnt++;
    if (rssi > s.best_rssi) s.best_rssi = rssi;
}

void wifi_survey_finalize(WifiSurvey& s) {
    int best = 0, bestch = 0;
    for (int c = 1; c <= 14; c++) if (s.per_ch[c] > best) { best = s.per_ch[c]; bestch = c; }
    s.busiest_ch = bestch;
}

String wifi_analysis_report() {
    WifiSurvey s; wifi_survey_reset(s);
    std::vector<SniffedDevice> devs = WiFiTools::getAllDevices();
    for (size_t i = 0; i < devs.size(); i++)
        wifi_survey_add(s, devs[i].channel, devs[i].rssi, devs[i].encryption, devs[i].has_eapol);
    wifi_survey_finalize(s);

    String r = "## WiFi site-survey (2.4 GHz, passivo)\n";
    r += "_APs: " + String(s.total) + " | abertas: " + String(s.open_cnt) +
         " | protegidas: " + String(s.prot_cnt) + " | EAPOL: " + String(s.eapol_cnt) + "_\n";
    if (s.total == 0) { r += "\n_(nenhum AP observado — rode um sniff/hop antes)_\n"; return r; }
    r += "- RSSI mais forte: " + String(s.best_rssi) + " dBm\n";
    r += "- Canal mais cheio: " + String(s.busiest_ch) + "\n\n";
    r += "### APs por canal\n";
    for (int c = 1; c <= 14; c++) {
        if (s.per_ch[c] == 0) continue;
        r += "- ch " + String(c) + ": " + String(s.per_ch[c]) + "  ";
        for (int b = 0; b < s.per_ch[c] && b < 32; b++) r += "#";
        r += "\n";
    }
    r += "\n_Nota: cifra exata (WPA2/WPA3) não vem de beacon passivo sem parse de "
         "RSN IE; aqui só aberta/protegida pelo privacy bit._\n";
    return r;
}
