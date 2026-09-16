# IR — Receptor e Emissor (controles remotos)

Subsistema de infravermelho do Mini Lele: **receptor** para copiar qualquer
controle e **emissor** para enviar códigos pré-configurados (TV, som,
ar-condicionado, projetor, ventilador, luz) ou sinais copiados.

Biblioteca: [`IRremoteESP8266`](https://github.com/crankyoldgit/IRremoteESP8266) **>= 2.9.0**
(precisa dessa versão: é a que suporta o Arduino ESP32 core 3.x).

> **Nota técnica importante:** no ESP32 a biblioteca **não usa RMT** — o emissor
> é PWM por software (`IRtimer`/`delayMicroseconds`) e o receptor usa **um timer
> de hardware** + leitura do GPIO. Portanto não há conflito de canais RMT com o
> LED WS2812 (GPIO38). O que a biblioteca consome: 1 GPIO RX, 1 GPIO TX e 1
> timer de hardware (o último disponível do grupo).

## 1. Mapa de pinos

### 1.1 Ocupados na placa (Waveshare ESP32-S3-Touch-AMOLED-1.8)

| GPIO | Uso | GPIO | Uso |
|---|---|---|---|
| 0 | BOOT | 19, 20 | USB D−/D+ (console) |
| 1, 2, 3 | SDMMC CMD/CLK/D0 | 21 | TP_INT |
| 4, 5, 6, 7 | LCD QSPI D0–D3 | 26–32 | Flash interna |
| 8, 9, 10 | I2S DOUT/BCLK/DIN | 33–37 | **PSRAM OPI** (`qio_opi`) |
| 11, 12 | LCD SCLK/CS | 38 | LED WS2812 |
| 14, 15 | I2C (touch/PMU/RTC/IMU/TCA9554/ES8311) | 43, 44 | UART0 |
| 16 | I2S MCLK | 45, 46 | I2S WS / PA_EN |
| 17 | ARM físico (WPS RED) | 22–25 | não existem |

### 1.2 Livres e os escolhidos

| Sinal | GPIO | Por quê |
|---|---|---|
| **Receptor IR (OUT do TSOP)** | **18** | livre, sem strapping, sem JTAG, sem USB |
| **Emissor IR (base do transistor)** | **47** | livre, sem strapping, RMT/JTAG livres |
| Alternativas | 13, 48 | também livres |
| Evitar | 39–42 | são MTCK/MTDO/MTDI/MTMS (JTAG) |

Os pinos são **configuráveis** no `platformio.ini` (mesma filosofia do
`WPS_ARM_GPIO`):

```ini
-DIR_RX_GPIO=18
-DIR_TX_GPIO=47
-DIR_CAPTURE_BUF=1500
```

## 2. Instalação do hardware (BOM + esquema)

```
                 Waveshare ESP32-S3-Touch-AMOLED-1.8
  3V3 ──┬───────────────┬──────────────── R (100Ω) ──┬──── 3V3 (filtro do receptor)
        │               │                            │
      [C 100nF]       [C 10µF]                     [C 4.7µF]  ← datasheet TSOP
        │               │                            │
  GND ──┴───────────────┴────────────────────────────┴── GND

  RECEPTOR:  TSOP38238 / VS1838B / IRM-3638T (38 kHz)
             VCC=3V3   GND   OUT ──► GPIO18 (INPUT)

  EMISSOR:   3V3 ──[47..68Ω]──►|── ──┐
                    LED IR 940nm      │ (cátodo → coletor)
             GPIO47 ──[1kΩ]── B  S8050│ (ou 2N2222/BC337/2N7002)
                                     └── GND (emissor)
             (opcional: 2º LED em paralelo para +alcance)
```

| Item | Qtd | Nota |
|---|---|---|
| TSOP38238 (38 kHz) / VS1838B | 1 | para 56 kHz seria preciso TSOP3856S |
| LED IR 940 nm 5 mm (IR333C-A/TSAL6200) | 1–2 | 1 ≈ 4–6 m; 2 em paralelo ≈ 8–10 m |
| Transistor NPN S8050/2N2222/BC337 | 1 | **obrigatório** (não ligue o LED direto no GPIO) |
| R 47–68 Ω (série LED) + R 1 kΩ (base) | 1+1 | protegem LED e GPIO |
| R 100 Ω + C 4.7–100 µF (VCC do receptor) | 1 | datasheet TSOP |
| C 100 nF + 10 µF (desacoplamento) | 1 | |

Cuidados:
1. **Barreira óptica** (ou ≥ 3 cm) entre o LED e o receptor — o firmware já
   desliga o receptor durante o TX (`mute` de 450/700 ms), mas a barreira evita
   "auto-saturação" do TSOP.
2. Confirmar com multímetro/esquema qual pad do candidato está realmente
   exposto na sua revisão da placa antes de soldar.
3. Soldar com a bateria desconectada.

## 3. Menus na tela

O tileview passou de **8 para 10 tiles**:

### Tile 8 — IR REMOTE (emissor)

```
IR REMOTE                          RX18 ON TX47 38k
┌ RECEPTOR IR ──────────────────[sw]┐
│ (decode ao vivo: NEC 32b 0x20DF…) │
└───────────────────────────────────┘
[ REPETIR ] [ COPIAR ] [ SALVAR ]
CATEGORIA: [TV][AR][SOM][PROJ][VENT][LUZ]
MARCA:  <  Samsung — TV / linha BN59 (0xE0E0)  >
[ PWR ][ V+ ][ V- ][ CH+ ][ CH- ][ MUTE ]   ← grid por categoria
[ MENU ][ OK ][  ^  ][  v  ][ <  ][  >  ]      (* = tecla ligada a sinal copiado)
[ BLAST POWER ] [PARAR]   blast 3/7 (LG)
```

* **AR-CONDICIONADO** substitui o grid por um painel de estado:
  `[PWR][TEMP-][TEMP+][MODO][VENT][SWING][SLEEP]` + linha de estado
  (`LIGADO 24C FRIO fan=AUTO swing=OFF`). O frame completo do AC é reenviado a
  cada comando (é assim que o controle real funciona) via `IRac`.
* **BLAST POWER** envia o POWER de todas as marcas da categoria, uma a cada
  700 ms — pare quando o aparelho reagir e a marca fica selecionada.
* `*` no botão = existe um **sinal copiado** ligado àquela tecla (o perfil
  aprendido tem prioridade sobre o catálogo).

### Tile 9 — IR COPIAR (receptor/aprendizado)

```
IR COPIAR
┌ Modo copia desarmado / COPIA ARMADA ─┐
│ (nada capturado) | NEC 32b 0x20DF10EF│
└──────────────────────────────────────┘
[ ARMAR COPIA ] [ REPETIR ULTIMO ]
┌ APRENDIDOS (3/24) ──────────────────┐
│   #0 TV copiado | NEC | 32b         │
│ > #1 Portao | DESCONHECIDO | 96b    │
└ [^][v][REPETIR][APAGAR] ────────────┘
┌ LIGAR TECLA AO SINAL COPIADO: ──────┐
│ tecla: POWER [ligada] [TROCAR][APL.]│
└──────────────────────────────────────┘
```

Fluxo do modo cópia: **ARMAR COPIA → apertar a tecla no controle original →
o sinal aparece na tela → SALVAR (vai para `/ir/learned/`) → BIND (liga a uma
tecla do grid) → usar normalmente pelo tile 8**.

## 4. Marcas pré-configuradas

Só entram códigos **conferidos** (linhas clássicas de cada fabricante). Tecla
sem código → a UI avisa e o modo cópia/blast resolve.

| Categoria | Marcas | Observação |
|---|---|---|
| TV | Samsung (0xE0E0), LG (0x20DF/NEC), Sony (12b), Panasonic (0x4004), Philips (RC5), JVC, Genérico NEC | teclado completo |
| Som/HT | Samsung, LG, Sony, Panasonic, Philips, Genérico | mesmas famílias das linhas de TV |
| Projetor | Samsung, LG (linhas de TV), Epson*, Genérico NEC* | *sem código conferido → use cópia |
| Ventilador | Zepeal*, Genérico NEC* | *use cópia |
| Luz/Tela | Lutron*, Elite Screens*, Genérico NEC* | *use cópia |
| **Ar-condicionado** | **70+ entradas com estado completo** via `IRac`: Samsung, LG, Daikin (64/128/152/160/176/216), Gree, Midea, Coolix, Consul/Whirlpool, Fujitsu, Hitachi (7 variantes), Mitsubishi (3 + Heavy 2), Panasonic (2), Toshiba, TCL (2), Carrier (4), Sanyo (3), Sharp, Haier (4), Hisense/Kelon (2), Electra, Vestel, Airton, York, Kelvinator, Teco, Technibel, Delonghi, Truma, Voltas, Eurom, Bosch, Bluestar, Mirage, Neoclima, Amcor, Airwell, Corona, Goodweather, Ecoclim, Trotec (2), Transcold, Rhoss, Argo | variante exótica de linha → modo cópia |

Fonte dos códigos: `src/IrCatalog.cpp` (tabelas comentadas — fácil de ampliar).

## 5. Console serial (115200)

```
ir                                    status completo
ir listen on|off                      liga/desliga o receptor
ir decode                             dump legível do último sinal
ir send <proto> <hex>                 ex.: ir send nec 0x20DF10EF
ir raw 9000,4500,560,560,... [@38]    envia timings crus
ir brand <cat> <marca>                ex.: ir brand tv samsung
ir key <tecla>                        ex.: ir key power (usa sinal copiado se houver)
ir ac on|off|temp N|mode|fan|swing    ar-condicionado
ir copy [off]                         arma/cancela o modo cópia
ir save <nome>                        salva o último sinal
ir list | ir replay N | ir del N      sinais aprendidos
ir bind N <tecla>                     liga sinal N a uma tecla
ir blast <cat|stop>                   varredura de POWER
ir profile save|load                  perfis
```

## 6. Persistência (cartão SD)

```
/ir/remotes.json          perfis: nome + binds (tecla → slot aprendido)
/ir/last.json             buffer de trabalho do último sinal capturado
/ir/learned/slotNN.json   sinais copiados (até 24)
```

```jsonc
// /ir/learned/slot00.json
{ "name": "TV copiado", "protocol": "NEC", "bits": 32, "value": "0x20DF10EF",
  "address": 32, "command": 16, "khz": 38, "repeat": 0, "raw_len": 68,
  "raw": [9000, 4500, 560, 560] }
```

Chaves novas em `/config.json`: `ir_rx_enabled`, `ir_category`, `ir_brand`,
`ir_ac_power`, `ir_ac_temp`, `ir_ac_mode`, `ir_ac_fan`, `ir_ac_swing`,
`ir_copy_timeout_ms` (salvas de forma preguiçosa, ≤ 1 escrita a cada 5 s).

## 7. Limitações honestas

1. **38 kHz** (TSOP38238): controles de 36/40 kHz funcionam; 56 kHz não.
2. IR é **linha de visão**; alcance real 4–8 m com 1 LED.
3. Sinais AC copiados são reenviados **cru** (raw) — o painel de estado do tile
   só acompanha ACs do catálogo.
4. ACs do catálogo usam o modelo padrão do vendor na biblioteca; linhas exóticas
   podem precisar do modo cópia.
5. Muitos protocolos ativos = binário maior (flash de 16 MB, com folga).
6. RX usa timer de hardware no ISR a 20 kHz; sob carga extrema (Wi-Fi + BLE +
   LVGL) pode perder amostras ocasionais — nesse caso o sinal aparece como
   "DESCONHECIDO", que o modo cópia também salva e reenvia.

## 8. Testes

Checklist na seção "IR" de [docs/DEVICE_TEST.md](DEVICE_TEST.md).

## Referências

[HARDWARE.md](../HARDWARE.md) · [docs/PINOUT_AND_REV.md](PINOUT_AND_REV.md) ·
[docs/ARQUITETURA.md](ARQUITETURA.md) · [MANUAL.md](../MANUAL.md)