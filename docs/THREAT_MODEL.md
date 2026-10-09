# Modelo de Ameaças — Mini Lele v2.1

Descreve o que o firmware **atual (Arduino)** realmente detecta e faz. A visão
mais trancada (todo RED sob ARM+PIN+allowlist) é a meta da reescrita IDF.

## BLUE observa/detecta
- Scan passivo: APs e dispositivos BLE (GAP)
- Sniffer promíscuo + captura PCAP
- EAPOL **observado** (handshake capturado, **não** crackeado no chip)
- **WPS**: presença/higiene do IE WPS (WPS-ON/WPS-LOCKED); alerta quando um AP
  **conhecido** (baseline) passa a expor WPS

> IDS avançado (deauth flood, beacon flood, evil-twin, karma, probe-leak,
> AirTag/Tile, HID-over-GATT) é **planejado na visão SENTINEL-S3** e **não** está
> implementado no build Arduino atual.

## Ofensivo (o que o firmware pode fazer)
- Evil Portal (SoftAP + captura de credenciais; HTML do SD em
  `atk_portal_template`, SSID em `atk_portal_ssid`; start/stop auditados)
- Deauth/disassoc **dirigido**: alvo SEMPRE da allowlist, janela de 30 s
  (auto-stop), taxa 20–2000 ms, corta se o ARM cair ou o SoC esquentar;
  falhas de TX repetidas param o ataque (TX RAW pode não existir no driver)
- OnlineCrack (envio de handshakes a serviço externo)
- **WPS RED de laboratório**: enrollee PBC/PIN, allowlist + ARM + auditoria,
  *soft-target*, até 5 PINs e para

## Contrato de segurança — estado real
- **WPS RED** e **Deauth**: trancados pelo mesmo gate (`RedGate.h`):
  ARM físico GPIO17 + allowlist de BSSID (`/sd/allowlist/bssid.txt`) +
  térmico (SoC > 80 °C) + auditoria (`/logs/red_audit.jsonl`). Alvo coringa,
  allowlist vazia ou ARM ausente = RECUSA (fail-closed).
- **Evil Portal / OnlineCrack**: **não** trancados por ARM/PIN/allowlist
  neste firmware — diferença conhecida e deliberada vs. a visão
  SENTINEL-S3 (o portal é um AP próprio; start/stop são auditados). Cabe ao
  operador usar apenas em ambiente próprio/autorizado.

## O WPS RED NÃO faz
- Brute-force online de PIN / Reaver / registrar-brute
- Pixie Dust (sem extração de campos M1-M3 neste driver)
- DoS/lockout de WPS como recurso
- WPS por NFC/USB, ou alvo fora da allowlist (coringa)

## Fora de escopo do hardware
- Crackear WPA2/WPA3 no chip; 5 GHz; jammer; IMSI catcher; Bluetooth Classic;
  portais bancários/Apple/Google; stealer de cookies/Chrome
