#include "IrCatalog.h"
#include <strings.h>     // strcasecmp

// ---------------------------------------------------------------------------
// AVISO SOBRE OS CÓDIGOS
// ---------------------------------------------------------------------------
// Só entram nos mapas abaixo códigos CONFERIDOS (linhas clássicas de cada
// fabricante, amplamente documentadas e testadas por comunidades de IR).
// Uma tecla com valor 0 significa "não mapeada" — a UI avisa e o usuário
// resolve no modo CÓPIA (aprendendo do controle original), que funciona para
// qualquer controle, marca ou aparelho.
//
// Protocolo + bits de cada marca:
//   SAMSUNG  -> sendSAMSUNG(value, 32)     NEC(A) -> sendNEC(value, 32)
//   SONY     -> sendSony(value, 12, rep2)  PANASONIC -> sendPanasonic64(...,48)
//   RC5      -> sendRC5(value, 12)         JVC -> sendJVC(value, 16, 1)
//   ZEPEAL   -> sendZepeal(...) (ventilador)
//   AR-CONDICIONADO -> IRac (estado completo: power/mode/temp/fan/swing)
// ---------------------------------------------------------------------------

// ===========================================================================
// TV
// ===========================================================================
static const IrBrand kTv[] = {
    // Samsung — linha BN59 / TVs 0xE0E0xxxx (protocolo SAMSUNG)
    { "Samsung", "TV / linha BN59 (0xE0E0)", decode_type_t::SAMSUNG, 32, 0,
      { 0xE0E040BFULL,   // POWER
        0xE0E0E01FULL,   // VOL+
        0xE0E0D02FULL,   // VOL-
        0xE0E048B7ULL,   // CH+
        0xE0E008F7ULL,   // CH-
        0xE0E0F00FULL,   // MUTE
        0xE0E058A7ULL,   // MENU
        0xE0E016E9ULL,   // OK
        0xE0E006F9ULL,   // UP
        0xE0E08679ULL,   // DOWN
        0xE0E0A659ULL,   // LEFT
        0xE0E046B9ULL,   // RIGHT
        0, 0, 0, 0, 0, 0 }, false, -1 },

    // LG — linha 0x20DFxxxx (NEC, address 0x20)
    { "LG", "TV / linha 0x20DF (NEC)", decode_type_t::NEC, 32, 0,
      { 0x20DF10EFULL,   // POWER
        0x20DF40BFULL,   // VOL+
        0x20DFC03FULL,   // VOL-
        0x20DF00FFULL,   // CH+
        0x20DF807FULL,   // CH-
        0x20DF906FULL,   // MUTE
        0x20DFC23DULL,   // MENU (SETTINGS)
        0x20DF22DDULL,   // OK
        0x20DF02FDULL,   // UP
        0x20DF827DULL,   // DOWN
        0x20DFE01FULL,   // LEFT
        0x20DF609FULL,   // RIGHT
        0x20DFD02FULL,   // INPUT
        0, 0, 0, 0, 0 }, false, -1 },

    // Sony — 12 bits, precisa de 2 repetições (kSonyMinRepeat)
    { "Sony", "TV / 12 bits (SIRC)", decode_type_t::SONY, 12, 2,
      { 0x0A90ULL, 0x0490ULL, 0x0C90ULL, 0x0090ULL, 0x0890ULL, 0x0290ULL,
        0, 0,
        0x02F0ULL, 0x0AF0ULL, 0x02D0ULL, 0x0CD0ULL,
        0, 0, 0, 0, 0, 0 }, false, -1 },

    // Panasonic — 48 bits (address 0x4004 | subdevice 0x01)
    { "Panasonic", "TV (0x4004)", decode_type_t::PANASONIC, 48, 0,
      { 0x40040100BCBDULL,  // POWER
        0x400401000405ULL,  // VOL+
        0x400401008485ULL,  // VOL-
        0x40040100000DULL,  // CH+
        0x40040100808DULL,  // CH-
        0x4004010032CDULL,  // MUTE
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    // Philips — RC5 (address 0), 12 bits
    { "Philips", "TV (RC5, addr 0)", decode_type_t::RC5, 12, 0,
      { 0x0CULL,  // POWER
        0x10ULL,  // VOL+
        0x11ULL,  // VOL-
        0x20ULL,  // CH+
        0x21ULL,  // CH-
        0x0DULL,  // MUTE
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    // JVC — 16 bits (código do exemplo oficial da biblioteca)
    { "JVC", "TV (0xC5E8)", decode_type_t::JVC, 16, 1,
      { 0xC5E8ULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
      false, -1 },

    // Qualquer TV que responda a NEC genérico: só o modo CÓPIA / blast resolve.
    { "Generico NEC", "use o modo COPIA / blast", decode_type_t::NEC, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },
};

// ===========================================================================
// SOM / HOME THEATER / RECEIVER
// ===========================================================================
static const IrBrand kAudio[] = {
    { "Samsung", "Soundbar / linha 0xE0E0", decode_type_t::SAMSUNG, 32, 0,
      { 0xE0E040BFULL, 0xE0E0E01FULL, 0xE0E0D02FULL, 0, 0, 0xE0E0F00FULL,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "LG", "Soundbar / linha 0x20DF", decode_type_t::NEC, 32, 0,
      { 0x20DF10EFULL, 0x20DF40BFULL, 0x20DFC03FULL, 0, 0, 0x20DF906FULL,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "Sony", "Receiver / 12 bits", decode_type_t::SONY, 12, 2,
      { 0x0A90ULL, 0x0490ULL, 0x0C90ULL, 0, 0, 0x0290ULL,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "Panasonic", "Mini system (0x4004)", decode_type_t::PANASONIC, 48, 0,
      { 0x40040100BCBDULL, 0x400401000405ULL, 0x400401008485ULL, 0, 0,
        0x4004010032CDULL, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "Philips", "Micro system (RC5)", decode_type_t::RC5, 12, 0,
      { 0x0CULL, 0x10ULL, 0x11ULL, 0, 0, 0x0DULL,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "Generico NEC", "use o modo COPIA / blast", decode_type_t::NEC, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },
};

// ===========================================================================
// PROJETOR
// ===========================================================================
static const IrBrand kProj[] = {
    { "Samsung", "Projetor (linha 0xE0E0)", decode_type_t::SAMSUNG, 32, 0,
      { 0xE0E040BFULL, 0, 0, 0, 0, 0xE0E0F00FULL, 0xE0E058A7ULL, 0,
        0xE0E006F9ULL, 0xE0E08679ULL, 0xE0E0A659ULL, 0xE0E046B9ULL,
        0, 0, 0, 0, 0, 0 }, false, -1 },

    { "LG", "Projetor (linha 0x20DF)", decode_type_t::NEC, 32, 0,
      { 0x20DF10EFULL, 0, 0, 0, 0, 0x20DF906FULL, 0x20DFC23DULL, 0x20DF22DDULL,
        0x20DF02FDULL, 0x20DF827DULL, 0x20DFE01FULL, 0x20DF609FULL,
        0x20DFD02FULL, 0, 0, 0, 0, 0 }, false, -1 },

    { "Epson", "EH-TW / linha Epson (COPIA)", decode_type_t::EPSON, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "GenErico NEC", "BenQ/Optoma/Acer (COPIA)", decode_type_t::NEC, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },
};

// ===========================================================================
// VENTILADOR / AQUECEDOR (protocolos simples por tecla)
// ===========================================================================
static const IrBrand kFan[] = {
    // Zepeal — ventilador de piso DRT-A3311 (16 bits, min. 4 repetições).
    // Sem códigos públicos conferidos: use o modo CÓPIA (serve p/ qualquer
    // controle de ventilador) ou o blast POWER.
    { "Zepeal", "ventilador de piso (COPIA)", decode_type_t::ZEPEAL, 16, 4,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "GenErico NEC", "ventilador/aquecedor (COPIA)", decode_type_t::NEC, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },
};

// ===========================================================================
// LUZ / TELA ELETRICA / AUTOMACAO
// ===========================================================================
static const IrBrand kLight[] = {
    { "Lutron", "dimmer/tomada (COPIA)", decode_type_t::LUTRON, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "Tela eletrica", "Elite Screens (COPIA)", decode_type_t::ELITESCREENS, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },

    { "GenErico NEC", "luz/rele IR (COPIA)", decode_type_t::NEC, 32, 0,
      { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }, false, -1 },
};

// ===========================================================================
// AR-CONDICIONADO — via IRac (estado completo: power/mode/temp/fan/swing)
// ===========================================================================
// ac_model = -1 => modelo padrão do vendor na biblioteca. Linhas exóticas
// podem precisar de ajuste fino / modo CÓPIA (ver docs/IR.md).
#define AC_KEYS_EMPTY  { 0,0,0,0,0,0, 0,0,0,0,0,0, 0,0,0,0,0,0 }

static const IrBrand kAc[] = {
    { "Samsung", "AR / SAMSUNG_AC",        decode_type_t::SAMSUNG_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "LG",      "LG",                     decode_type_t::LG,         0, 0, AC_KEYS_EMPTY, true, -1 },
    { "LG Dual", "LG2",                    decode_type_t::LG2,        0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Daikin", "ARC433/ARC470 (176b)",    decode_type_t::DAIKIN176,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Daikin 216b", "ARC477A1",           decode_type_t::DAIKIN216,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Daikin 160b", "ARC478A1/ARC452A",   decode_type_t::DAIKIN160,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Daikin 152b", "BRC/ARC (152b)",     decode_type_t::DAIKIN152,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Daikin 128b", "ARC477A1 (128b)",    decode_type_t::DAIKIN128,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Daikin 64b",  "ARC477A1 (64b)",     decode_type_t::DAIKIN64,   0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Gree", "Elgin/Green/Comfee",        decode_type_t::GREE,       0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Midea", "Midea/MSmart",             decode_type_t::MIDEA,      0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Midea 24b", "Midea24",              decode_type_t::MIDEA24,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Midea/Coolix", "Beko/Comfee",       decode_type_t::COOLIX,     0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Consul/Whirlpool", "DG11J1",        decode_type_t::WHIRLPOOL_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Fujitsu", "AR-RAH2E/AR-DB1",        decode_type_t::FUJITSU_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi", "RAS (344b)",             decode_type_t::HITACHI_AC344, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi 224b", "R-LT0541-HTA",      decode_type_t::HITACHI_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi AC1", "R-LT0541-HTA (A/B)", decode_type_t::HITACHI_AC1, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi AC2", "HITACHI_AC2",        decode_type_t::HITACHI_AC2, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi AC3", "HITACHI_AC3",        decode_type_t::HITACHI_AC3, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi 264b", "HITACHI_AC264",     decode_type_t::HITACHI_AC264, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi 296b", "HITACHI_AC296",     decode_type_t::HITACHI_AC296, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hitachi 424b", "HITACHI_AC424",     decode_type_t::HITACHI_AC424, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Mitsubishi", "MSZ",                 decode_type_t::MITSUBISHI_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Mitsubishi 112b", "MSZ (112b)",     decode_type_t::MITSUBISHI112, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Mitsubishi 136b", "MSZ (136b)",     decode_type_t::MITSUBISHI136, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Mitsubishi Heavy 88b", "SRK (88b)", decode_type_t::MITSUBISHI_HEAVY_88, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Mitsubishi Heavy 152b", "SRK (152b)", decode_type_t::MITSUBISHI_HEAVY_152, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Panasonic", "CS / PANASONIC_AC",    decode_type_t::PANASONIC_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Panasonic 32b", "CS (32b)",         decode_type_t::PANASONIC_AC32, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Toshiba", "RAS / Seiya",            decode_type_t::TOSHIBA_AC,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "TCL 112b", "TAC (112b)",            decode_type_t::TCL112AC,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "TCL 96b", "TAC (96b)",              decode_type_t::TCL96AC,     0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Carrier", "Springer/Carrier (84b)", decode_type_t::CARRIER_AC84, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Carrier 40b", "CARRIER_AC40",       decode_type_t::CARRIER_AC40, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Carrier 64b", "CARRIER_AC64",       decode_type_t::CARRIER_AC64, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Carrier 128b", "CARRIER_AC128",     decode_type_t::CARRIER_AC128, 0, 0, AC_KEYS_EMPTY, true, -1 },

    { "Sanyo", "SAP",                       decode_type_t::SANYO_AC,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Sanyo 88b", "SANYO_AC88",            decode_type_t::SANYO_AC88,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Sanyo 152b", "SANYO_AC152",          decode_type_t::SANYO_AC152, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Sharp", "AH-X",                      decode_type_t::SHARP_AC,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Haier", "HAIER_AC",                  decode_type_t::HAIER_AC,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Haier 176b", "V9014557",             decode_type_t::HAIER_AC176, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Haier 160b", "HAIER_AC160",          decode_type_t::HAIER_AC160, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Haier YRW02", "YR-W02",              decode_type_t::HAIER_AC_YRW02, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hisense/Kelon", "KELON",             decode_type_t::KELON,       0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Hisense/Kelon168", "KELON168",       decode_type_t::KELON168,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Electra", "ELECTRA_AC",              decode_type_t::ELECTRA_AC,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Vestel", "VESTEL_AC",                decode_type_t::VESTEL_AC,   0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Airton", "RD1A1/SMVH",               decode_type_t::AIRTON,      0, 0, AC_KEYS_EMPTY, true, -1 },
    { "York", "GRYLH2A",                    decode_type_t::YORK,        0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Kelvinator", "Kelvinator",           decode_type_t::KELVINATOR,  0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Teco", "TECO",                       decode_type_t::TECO,        0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Technibel", "TECHNIBEL_AC",          decode_type_t::TECHNIBEL_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Delonghi", "DELONGHI_AC",            decode_type_t::DELONGHI_AC, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Truma", "Aventa",                    decode_type_t::TRUMA,       0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Voltas", "122LZF",                   decode_type_t::VOLTAS,      0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Eurom", "EUROM",                     decode_type_t::EUROM,       0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Bosch 144b", "CL3000i/Durastar",     decode_type_t::BOSCH144,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Bluestar Heavy", "D716LX",           decode_type_t::BLUESTARHEAVY, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Mirage", "KKG9A-C1",                 decode_type_t::MIRAGE,      0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Neoclima", "NEOCLIMA",               decode_type_t::NEOCLIMA,    0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Amcor", "TAC-444/495",               decode_type_t::AMCOR,       0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Airwell", "RC04/RC08W",              decode_type_t::AIRWELL,     0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Corona", "CORONA_AC",                decode_type_t::CORONA_AC,   0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Goodweather", "GOODWEATHER",         decode_type_t::GOODWEATHER, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Ecoclim", "ECOCLIM",                 decode_type_t::ECOCLIM,     0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Trotec", "PAC 3200",                 decode_type_t::TROTEC,      0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Trotec 3550", "PAC 3550 Pro",        decode_type_t::TROTEC_3550, 0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Transcold", "TRANSCOLD",             decode_type_t::TRANSCOLD,   0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Rhoss", "RHOSS",                     decode_type_t::RHOSS,       0, 0, AC_KEYS_EMPTY, true, -1 },
    { "Argo", "Ulisse",                     decode_type_t::ARGO,        0, 0, AC_KEYS_EMPTY, true, -1 },
};

// ===========================================================================
// Índice de categorias
// ===========================================================================
struct IrCatTable {
    const IrBrand* list;
    int count;
    IrCategory cat;
};

static const IrCatTable kCatTable[IR_CAT_COUNT] = {
    { kTv,    (int)(sizeof(kTv)    / sizeof(kTv[0])),    IR_CAT_TV    },
    { kAc,    (int)(sizeof(kAc)    / sizeof(kAc[0])),    IR_CAT_AC    },
    { kAudio, (int)(sizeof(kAudio) / sizeof(kAudio[0])), IR_CAT_AUDIO },
    { kProj,  (int)(sizeof(kProj)  / sizeof(kProj[0])),  IR_CAT_PROJ  },
    { kFan,   (int)(sizeof(kFan)   / sizeof(kFan[0])),   IR_CAT_FAN   },
    { kLight, (int)(sizeof(kLight) / sizeof(kLight[0])), IR_CAT_LIGHT },
};

int IrCatalog::categoryCount() { return IR_CAT_COUNT; }

const char* IrCatalog::categoryName(IrCategory cat) {
    switch (cat) {
        case IR_CAT_TV:    return "TV";
        case IR_CAT_AC:    return "AR-CONDICIONADO";
        case IR_CAT_AUDIO: return "SOM / HT";
        case IR_CAT_PROJ:  return "PROJETOR";
        case IR_CAT_FAN:   return "VENTILADOR";
        case IR_CAT_LIGHT: return "LUZ / TELA";
        default:           return "?";
    }
}

int IrCatalog::brandCount(IrCategory cat) {
    if (cat < 0 || cat >= IR_CAT_COUNT) return 0;
    return kCatTable[cat].count;
}

const IrBrand* IrCatalog::brand(IrCategory cat, int idx) {
    if (cat < 0 || cat >= IR_CAT_COUNT) return nullptr;
    if (idx < 0 || idx >= kCatTable[cat].count) return nullptr;
    return &kCatTable[cat].list[idx];
}

int IrCatalog::findBrand(IrCategory cat, const char* name) {
    if (!name) return -1;
    for (int i = 0; i < brandCount(cat); i++)
        if (strcasecmp(brand(cat, i)->name, name) == 0) return i;
    return -1;
}

// ---------------------------------------------------------------------------
// Grid de teclas por categoria
// ---------------------------------------------------------------------------
int IrCatalog::keysForCategory(IrCategory cat, IrKey* out, int max_out) {
    static const IrKey kTvKeys[] = {
        IR_KEY_POWER, IR_KEY_VOL_UP, IR_KEY_VOL_DOWN, IR_KEY_CH_UP, IR_KEY_CH_DOWN,
        IR_KEY_MUTE, IR_KEY_MENU, IR_KEY_OK, IR_KEY_UP, IR_KEY_DOWN,
        IR_KEY_LEFT, IR_KEY_RIGHT };
    static const IrKey kAcKeys[] = {
        IR_KEY_POWER, IR_KEY_TEMP_DOWN, IR_KEY_TEMP_UP, IR_KEY_MODE,
        IR_KEY_FAN_SPEED, IR_KEY_SWING, IR_KEY_SLEEP };
    static const IrKey kAudioKeys[] = {
        IR_KEY_POWER, IR_KEY_VOL_UP, IR_KEY_VOL_DOWN, IR_KEY_MUTE, IR_KEY_OK,
        IR_KEY_MENU, IR_KEY_PREV, IR_KEY_PLAY, IR_KEY_NEXT };
    static const IrKey kProjKeys[] = {
        IR_KEY_POWER, IR_KEY_INPUT, IR_KEY_MENU, IR_KEY_OK, IR_KEY_UP,
        IR_KEY_DOWN, IR_KEY_LEFT, IR_KEY_RIGHT };
    static const IrKey kFanKeys[] = {
        IR_KEY_POWER, IR_KEY_VOL_DOWN, IR_KEY_VOL_UP, IR_KEY_OK };
    static const IrKey kLightKeys[] = { IR_KEY_POWER, IR_KEY_OK };

    const IrKey* src = kTvKeys;
    int n = (int)(sizeof(kTvKeys) / sizeof(kTvKeys[0]));
    switch (cat) {
        case IR_CAT_AC:
            src = kAcKeys; n = (int)(sizeof(kAcKeys) / sizeof(kAcKeys[0])); break;
        case IR_CAT_AUDIO:
            src = kAudioKeys;
            n = (int)(sizeof(kAudioKeys) / sizeof(kAudioKeys[0])); break;
        case IR_CAT_PROJ:
            src = kProjKeys; n = (int)(sizeof(kProjKeys) / sizeof(kProjKeys[0])); break;
        case IR_CAT_FAN:
            src = kFanKeys; n = (int)(sizeof(kFanKeys) / sizeof(kFanKeys[0])); break;
        case IR_CAT_LIGHT:
            src = kLightKeys; n = (int)(sizeof(kLightKeys) / sizeof(kLightKeys[0])); break;
        default: break;
    }
    if (n > max_out) n = max_out;
    for (int i = 0; i < n; i++) out[i] = src[i];
    return n;
}

// ---------------------------------------------------------------------------
// Rótulos de teclas
// ---------------------------------------------------------------------------
const char* IrCatalog::keyName(IrKey k) {
    switch (k) {
        case IR_KEY_POWER:     return "POWER";
        case IR_KEY_VOL_UP:    return "VOL +";
        case IR_KEY_VOL_DOWN:  return "VOL -";
        case IR_KEY_CH_UP:     return "CH +";
        case IR_KEY_CH_DOWN:   return "CH -";
        case IR_KEY_MUTE:      return "MUTE";
        case IR_KEY_MENU:      return "MENU";
        case IR_KEY_OK:        return "OK";
        case IR_KEY_UP:        return "CIMA";
        case IR_KEY_DOWN:      return "BAIXO";
        case IR_KEY_LEFT:      return "ESQ";
        case IR_KEY_RIGHT:     return "DIR";
        case IR_KEY_INPUT:     return "INPUT";
        case IR_KEY_HOME:      return "HOME";
        case IR_KEY_EXIT:      return "EXIT";
        case IR_KEY_PLAY:      return "PLAY";
        case IR_KEY_NEXT:      return "NEXT";
        case IR_KEY_PREV:      return "PREV";
        case IR_KEY_TEMP_UP:   return "TEMP +";
        case IR_KEY_TEMP_DOWN: return "TEMP -";
        case IR_KEY_MODE:      return "MODO";
        case IR_KEY_FAN_SPEED: return "VENT";
        case IR_KEY_SWING:     return "SWING";
        case IR_KEY_SLEEP:     return "SLEEP";
        default:               return "?";
    }
}

const char* IrCatalog::keyShort(IrKey k) {
    switch (k) {
        case IR_KEY_POWER:     return "PWR";
        case IR_KEY_VOL_UP:    return "V+";
        case IR_KEY_VOL_DOWN:  return "V-";
        case IR_KEY_CH_UP:     return "CH+";
        case IR_KEY_CH_DOWN:   return "CH-";
        case IR_KEY_MUTE:      return "MUTE";
        case IR_KEY_MENU:      return "MENU";
        case IR_KEY_OK:        return "OK";
        case IR_KEY_UP:        return "^";
        case IR_KEY_DOWN:      return "v";
        case IR_KEY_LEFT:      return "<";
        case IR_KEY_RIGHT:     return ">";
        case IR_KEY_INPUT:     return "IN";
        case IR_KEY_HOME:      return "HOME";
        case IR_KEY_EXIT:      return "EXIT";
        case IR_KEY_PLAY:      return "PLAY";
        case IR_KEY_NEXT:      return ">>";
        case IR_KEY_PREV:      return "<<";
        case IR_KEY_TEMP_UP:   return "T+";
        case IR_KEY_TEMP_DOWN: return "T-";
        case IR_KEY_MODE:      return "MODE";
        case IR_KEY_FAN_SPEED: return "FAN";
        case IR_KEY_SWING:     return "SWNG";
        case IR_KEY_SLEEP:     return "SLP";
        default:               return "?";
    }
}

// ---------------------------------------------------------------------------
// Rótulos de estado do ar-condicionado (índices usados pelo IrRemote)
// ---------------------------------------------------------------------------
static const char* kAcModeNames[]  = { "AUTO", "FRIO", "CALOR", "SECO", "VENT" };
static const char* kAcFanNames[]   = { "AUTO", "MIN", "BAIXO", "MEDIO", "ALTO",
                                       "MAX", "MED+" };
static const char* kAcSwingNames[] = { "OFF", "AUTO", "MAX", "ALTO", "MEDIO",
                                       "BAIXO", "MIN" };

int IrCatalog::acModeCount()  { return 5; }
int IrCatalog::acFanCount()   { return 7; }
int IrCatalog::acSwingCount() { return 7; }

const char* IrCatalog::acModeName(int mode) {
    if (mode < 0 || mode >= acModeCount()) return "?";
    return kAcModeNames[mode];
}
const char* IrCatalog::acFanName(int fan) {
    if (fan < 0 || fan >= acFanCount()) return "?";
    return kAcFanNames[fan];
}
const char* IrCatalog::acSwingName(int swing) {
    if (swing < 0 || swing >= acSwingCount()) return "?";
    return kAcSwingNames[swing];
}