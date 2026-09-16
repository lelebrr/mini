#ifndef IR_CATALOG_H
#define IR_CATALOG_H
//
// IrCatalog.h — catálogo PRÉ-CONFIGURADO de controles remotos (IR).
//
// Mesma ideia dos outros catálogos do projeto (WpsBlue/BleIds): tabelas
// estáticas + nomes, sem I/O. Quem transmite é o IrRemote.
//
//   * TV / SOM / PROJETOR / VENTILADOR / LUZ -> protocolo + código por tecla
//     (só entram aqui códigos CONFERIDOS; tecla sem código = Use o modo CÓPIA)
//   * AR-CONDICIONADO -> protocolo com estado completo (IRac): o aparelho
//     recebe liga/desliga + temperatura + modo + ventilação + swing.
//
#include <Arduino.h>
#include <IRremoteESP8266.h>   // decode_type_t e constantes

// ---------------------------------------------------------------------------
// Categorias de controle
// ---------------------------------------------------------------------------
enum IrCategory {
    IR_CAT_TV = 0,
    IR_CAT_AC,
    IR_CAT_AUDIO,
    IR_CAT_PROJ,
    IR_CAT_FAN,
    IR_CAT_LIGHT,
    IR_CAT_COUNT
};

// ---------------------------------------------------------------------------
// Teclas padronizadas (ordem = ordem do grid na UI)
// ---------------------------------------------------------------------------
enum IrKey {
    IR_KEY_POWER = 0,
    IR_KEY_VOL_UP,
    IR_KEY_VOL_DOWN,
    IR_KEY_CH_UP,
    IR_KEY_CH_DOWN,
    IR_KEY_MUTE,
    IR_KEY_MENU,
    IR_KEY_OK,
    IR_KEY_UP,
    IR_KEY_DOWN,
    IR_KEY_LEFT,
    IR_KEY_RIGHT,
    IR_KEY_INPUT,
    IR_KEY_HOME,
    IR_KEY_EXIT,
    IR_KEY_PLAY,
    IR_KEY_NEXT,
    IR_KEY_PREV,
    // Teclas exclusivas de ar-condicionado (não usam tabela de códigos: o
    // estado é montado pela classe IRac no IrRemote).
    IR_KEY_TEMP_UP,
    IR_KEY_TEMP_DOWN,
    IR_KEY_MODE,
    IR_KEY_FAN_SPEED,
    IR_KEY_SWING,
    IR_KEY_SLEEP,
    IR_KEY_COUNT
};

// Mapa de códigos por tecla. 0 = tecla não mapeada para esta marca/modelo.
struct IrKeyMap {
    uint64_t power, vol_up, vol_down, ch_up, ch_down, mute;
    uint64_t menu, ok, up, down, left, right;
    uint64_t input, home, exit, play, next, prev;

    uint64_t get(IrKey k) const {
        switch (k) {
            case IR_KEY_POWER:    return power;
            case IR_KEY_VOL_UP:   return vol_up;
            case IR_KEY_VOL_DOWN: return vol_down;
            case IR_KEY_CH_UP:    return ch_up;
            case IR_KEY_CH_DOWN:  return ch_down;
            case IR_KEY_MUTE:     return mute;
            case IR_KEY_MENU:     return menu;
            case IR_KEY_OK:       return ok;
            case IR_KEY_UP:       return up;
            case IR_KEY_DOWN:     return down;
            case IR_KEY_LEFT:     return left;
            case IR_KEY_RIGHT:    return right;
            case IR_KEY_INPUT:    return input;
            case IR_KEY_HOME:     return home;
            case IR_KEY_EXIT:     return exit;
            case IR_KEY_PLAY:     return play;
            case IR_KEY_NEXT:     return next;
            case IR_KEY_PREV:     return prev;
            default:              return 0;   // TEMP/MODE/FAN/SWING/SLEEP
        }
    }
    bool any() const { return power || vol_up || vol_down || ch_up || ch_down || mute; }
};

// Marca/modelo pré-configurado.
struct IrBrand {
    const char*   name;       // "Samsung"
    const char*   model;      // "TV (linha BN59)" — dica de modelo/linha
    decode_type_t proto;      // protocolo (IRsend) ou vendor (IRac quando ac)
    uint16_t      bits;       // bits do valor enviado
    uint16_t      repeat;     // repetições do protocolo
    IrKeyMap      keys;       // códigos por tecla (vazio em AC)
    bool          ac;         // true => ar-condicionado (via IRac)
    int16_t       ac_model;   // dica de modelo p/ IRac (-1 = padrão do vendor)
};

class IrCatalog {
public:
    static int  categoryCount();
    static const char* categoryName(IrCategory cat);
    static int  brandCount(IrCategory cat);
    static const IrBrand* brand(IrCategory cat, int idx);
    static int  findBrand(IrCategory cat, const char* name);

    // Teclas mostradas no grid por categoria (retorna a quantidade).
    static int  keysForCategory(IrCategory cat, IrKey* out, int max_out);

    static const char* keyName(IrKey k);    // "POWER", "VOL+"
    static const char* keyShort(IrKey k);   // "PWR", "V+"

    // Modo swing do IRac (rótulos em pt-BR) — usados no tile de IR.
    static const char* acModeName(int mode);
    static const char* acFanName(int fan);
    static const char* acSwingName(int swing);
    static int acModeCount();
    static int acFanCount();
    static int acSwingCount();
};

#endif // IR_CATALOG_H