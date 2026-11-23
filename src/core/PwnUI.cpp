#include "core/PwnUI.h"
#include "core/ConfigManager.h"
#include "core/PwnPower.h"
#include "core/PwnPet.h"
#include "core/PwnAttack.h"
#include "core/PwnSleep.h"
#include "core/PwnVoice.h"
#include "drivers/PwnRTC.h"
#include "WiFiTools.h"
#include "BleBlue.h"
#include "BleIds.h"
#include "BleGatt.h"
#include "WpsBlue.h"
#include "EspNowScan.h"
#include <esp_wifi.h>
#include "core/PwnBLE.h"
#include "EvilPortal.h"
#include "Deauth.h"
#include "RedGate.h"
#include "OnlineCrack.h"
#include "FaceHandler.h"
#include "AudioHandler.h"
#include "IrRemote.h"
#include <IRutils.h>
#include <SD_MMC.h>
#include <time.h>
#include <lvgl.h>

extern bool UI_getAccel(float &x, float &y, float &z);

// ============================================================================
// HYPER-AMOLED SMARTWATCH COLOR PALETTE (True-Black #000000 Base)
// ============================================================================
#define COLOR_AMOLED_BG     lv_color_hex(0x000000)
#define COLOR_CARD_BG       lv_color_hex(0x0B1120)
#define COLOR_CARD_GRAD     lv_color_hex(0x050811)
#define COLOR_CARD_BORDER   lv_color_hex(0x1E293B)
#define COLOR_CYAN          lv_color_hex(0x00F5FF)
#define COLOR_GREEN         lv_color_hex(0x00FF88)
#define COLOR_AMBER         lv_color_hex(0xFFB800)
#define COLOR_RED           lv_color_hex(0xFF2A6D)
#define COLOR_PURPLE        lv_color_hex(0xC026D3)
#define COLOR_WHITE         lv_color_hex(0xF8FAFC)
#define COLOR_GREY          lv_color_hex(0x94A3B8)
#define COLOR_DARK_GREY     lv_color_hex(0x151F34)

bool PwnUI::reset_flag = false;

static UITheme current_ui_theme = THEME_CYBERPUNK;
static int watchface_style = 0;

static lv_obj_t *screen = nullptr;
static lv_obj_t *tileview = nullptr;
static lv_obj_t *status_bar = nullptr;

// Elementos da Dynamic Island (Barra de Status Superior)
static lv_obj_t *badge_mode = nullptr;
static lv_obj_t *lbl_mode = nullptr;
static lv_obj_t *lbl_top_clock = nullptr;
static lv_obj_t *lbl_wifi = nullptr;
static lv_obj_t *lbl_ble = nullptr;
static lv_obj_t *lbl_sd = nullptr;
static lv_obj_t *lbl_battery = nullptr;
static lv_obj_t *lbl_temp = nullptr;

// Tile 0: Cyber-Pet Core
static lv_obj_t *lbl_pet_name = nullptr;
static lv_obj_t *lbl_pet_lvl = nullptr;
static lv_obj_t *lbl_pet_stage = nullptr;
static lv_obj_t *lbl_pet_speech = nullptr;
static lv_obj_t *bar_xp = nullptr;
static lv_obj_t *lbl_xp_val = nullptr;
static lv_obj_t *bar_hunger = nullptr;
static lv_obj_t *lbl_hunger_val = nullptr;
static lv_obj_t *bar_happiness = nullptr;
static lv_obj_t *lbl_happiness_val = nullptr;
static lv_obj_t *lbl_shakes_val = nullptr;
static lv_obj_t *lbl_btn_care = nullptr;
static lv_obj_t *lbl_btn_feed = nullptr;
static lv_obj_t *lbl_btn_play = nullptr;

// Tile 1: Wi-Fi Radar & Espectro
static lv_obj_t *radar_box = nullptr;
static lv_obj_t *radar_sweep_line = nullptr;
static lv_obj_t *radar_blip1 = nullptr;
static lv_obj_t *radar_blip2 = nullptr;
static lv_obj_t *radar_blip3 = nullptr;
static lv_obj_t *lbl_ap_count_big = nullptr;
static lv_obj_t *lbl_wifi_open = nullptr;
static lv_obj_t *lbl_wifi_frames = nullptr;
static lv_obj_t *lbl_wifi_eapol = nullptr;
static lv_obj_t *lbl_wifi_espnow = nullptr;
static lv_obj_t *lbl_wifi_scan_state = nullptr;
static lv_obj_t *lbl_ap_rows[4] = {nullptr};
static lv_obj_t *lbl_sniff_state = nullptr;
static lv_obj_t *spec_bars[13] = {nullptr};

// Tile 2: BLE Sonar & Foxhunt
static lv_obj_t *sonar_ring1 = nullptr;
static lv_obj_t *sonar_ring2 = nullptr;
static lv_obj_t *arc_foxhunt = nullptr;
static lv_obj_t *lbl_foxhunt_rssi = nullptr;
static lv_obj_t *lbl_ble_total = nullptr;
static lv_obj_t *lbl_ble_apple = nullptr;
static lv_obj_t *lbl_ble_flipper = nullptr;
static lv_obj_t *lbl_ble_tags = nullptr;
static lv_obj_t *lbl_ble_hid = nullptr;
static lv_obj_t *lbl_ble_rows[3] = {nullptr};

// Tile 3: Laboratorio RED & Auditoria
static lv_obj_t *card_arm_status = nullptr;
static lv_obj_t *lbl_arm_title = nullptr;
static lv_obj_t *lbl_arm_subtitle = nullptr;
static lv_obj_t *btn_portal_state = nullptr;
static lv_obj_t *lbl_portal_state = nullptr;
static lv_obj_t *lbl_deauth_state = nullptr;
static lv_obj_t *lbl_espnow_info = nullptr;
static lv_obj_t *lbl_wps_info = nullptr;
static bool deauth_on = false;

// Tile 4: Capturas & PCAP
static lv_obj_t *lbl_handshakes_big = nullptr;
static lv_obj_t *bar_sd_space = nullptr;
static lv_obj_t *lbl_sd_space = nullptr;
static lv_obj_t *lbl_pcap_console = nullptr;

// Tile 5: Hardware HUD & IMU
static lv_obj_t *arc_battery = nullptr;
static lv_obj_t *lbl_arc_battery = nullptr;
static lv_obj_t *arc_temp = nullptr;
static lv_obj_t *lbl_arc_temp = nullptr;
static lv_obj_t *arc_ram = nullptr;
static lv_obj_t *lbl_arc_ram = nullptr;
static lv_obj_t *horizon_box = nullptr;
static lv_obj_t *horizon_bubble = nullptr;
static lv_obj_t *lbl_imu_angles = nullptr;
static lv_obj_t *lbl_pmu_info = nullptr;
static lv_obj_t *lbl_cpu_mode = nullptr;
static int s_cpu_mode = 2; // 0=80MHz, 1=160MHz, 2=240MHz

// Tile 6: Hyper Smartwatch Watchface
static lv_obj_t *lbl_clock_time = nullptr;
static lv_obj_t *lbl_clock_sec_pill = nullptr;
static lv_obj_t *lbl_clock_date = nullptr;
static lv_obj_t *arc_clock_sec = nullptr;
static lv_obj_t *arc_clock_bat = nullptr;
static lv_obj_t *lbl_clock_theme_badge = nullptr;
static lv_obj_t *lbl_clock_pet_badge = nullptr;
static lv_obj_t *lbl_wf_comp_bat = nullptr;
static lv_obj_t *lbl_wf_comp_rf = nullptr;

// Tile 7: Configuracoes Otimizadas p/ Toque (Scroll Vertical)
static lv_obj_t *slider_brightness = nullptr;
static lv_obj_t *lbl_brightness_val = nullptr;
static lv_obj_t *lbl_timeout_val = nullptr;
static lv_obj_t *btn_tmo_pills[4] = {nullptr};
static lv_obj_t *lbl_cfg_rtc_preview = nullptr;
static lv_obj_t *lbl_cfg_vol_val = nullptr;
static lv_obj_t *bar_cfg_vol = nullptr;
static lv_obj_t *sw_sound = nullptr;
static lv_obj_t *sw_autoscan = nullptr;
static lv_obj_t *sw_voice = nullptr;
static lv_obj_t *sw_blescan = nullptr;
static lv_obj_t *sw_deepsleep = nullptr;
static lv_obj_t *btn_cpu_pills[3] = {nullptr};

// Tiles 8 e 9: IR (remoto + modo copia)
static lv_obj_t *lbl_ir_status = nullptr;
static lv_obj_t *lbl_ir_last = nullptr;
static lv_obj_t *lbl_ir_brand = nullptr;
static lv_obj_t *sw_ir_listen = nullptr;
static lv_obj_t *ir_cat_btns[IR_CAT_COUNT] = {nullptr};
static lv_obj_t *ir_key_btns[12] = {nullptr};
static lv_obj_t *ir_key_lbls[12] = {nullptr};
static IrKey     ir_active_keys[12] = {IR_KEY_POWER};
static lv_obj_t *ir_rx_quick_btns[3] = {nullptr};
static lv_obj_t *ir_keys_box = nullptr;
static lv_obj_t *ir_ac_box = nullptr;
static lv_obj_t *lbl_ir_ac = nullptr;
static lv_obj_t *lbl_ir_blast = nullptr;
static lv_obj_t *btn_ir_blast = nullptr;
static lv_obj_t *btn_ir_blast_stop = nullptr;
static lv_obj_t *_ir_hw_warn = nullptr;

static lv_obj_t *lbl_ir_copy_state = nullptr;
static lv_obj_t *lbl_ir_copy_last = nullptr;
static lv_obj_t *lbl_ir_list[4] = {nullptr};
static lv_obj_t *lbl_ir_list_hdr = nullptr;
static lv_obj_t *lbl_ir_bind_key = nullptr;
static int ir_sel = 0;
static int ir_page = 0;
static int ir_bind_key_idx = 0;

// Overlays
static lv_obj_t *boot_splash_box = nullptr;
static lv_obj_t *screensaver_box = nullptr;
static lv_obj_t *lbl_aod_time = nullptr;
static lv_obj_t *lbl_aod_date = nullptr;
static lv_obj_t *lbl_aod_pet = nullptr;
static bool screensaver_active = false;
static lv_obj_t *power_menu_backdrop = nullptr;
static lv_obj_t *quick_dock_backdrop = nullptr;
static lv_obj_t *torch_overlay = nullptr;
static lv_obj_t *wifi_modal_backdrop = nullptr;
static lv_obj_t *ble_modal_backdrop = nullptr;
static lv_obj_t *ir_picker_backdrop = nullptr;
static lv_obj_t *ir_picker_list_box = nullptr;
static int s_ir_picker_filter = 0; // 0=ALL, 1=A-D, 2=E-L, 3=M-R, 4=S-Z
static int s_selected_ap_idx = 0;
static int s_selected_ble_idx = 0;

static int current_tile = 0;
static int last_active_tile = -1;
static const int num_tiles = 10;
static uint32_t last_update = 0;

// Cached SD card metrics
static uint32_t s_sd_cache_ms = 0;
static uint32_t s_sd_used_mb = 0;
static uint32_t s_sd_tot_mb = 0;
static int      s_sd_pct = 0;
static bool     s_sd_ok = false;

static lv_obj_t *dots_row = nullptr;
static lv_obj_t *page_dots[num_tiles] = {nullptr};

// Sistema de tema
static lv_color_t theme_accent_color = COLOR_CYAN;
static lv_obj_t *theme_objs[160] = {nullptr};
static int theme_n = 0;
static void theme_follow(lv_obj_t *o) {
    if (o && theme_n < 160) theme_objs[theme_n++] = o;
}

static lv_obj_t *lbl_ti_wifi = nullptr;
static lv_obj_t *lbl_ti_ble = nullptr;
static lv_obj_t *lbl_ti_red = nullptr;
static lv_obj_t *lbl_ti_cap = nullptr;
static lv_obj_t *lbl_ti_hw = nullptr;
static lv_obj_t *lbl_ti_cfg = nullptr;
static lv_obj_t *lbl_ti_ir = nullptr;
static lv_obj_t *lbl_ti_ircopy = nullptr;

// Helper para estilizar cartoes glassmorficos AMOLED de altissimo contraste
static void style_glass_card(lv_obj_t *card, lv_color_t border_col, int radius = 16, int pad = 8) {
    lv_obj_set_style_bg_color(card, COLOR_CARD_BG, 0);
    lv_obj_set_style_bg_grad_color(card, COLOR_CARD_GRAD, 0);
    lv_obj_set_style_bg_grad_dir(card, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(card, border_col, 0);
    lv_obj_set_style_border_width(card, 1, 0);
    lv_obj_set_style_border_opa(card, LV_OPA_80, 0);
    lv_obj_set_style_radius(card, radius, 0);
    lv_obj_set_style_pad_all(card, pad, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
}

// Helper para botao tatil otimizado para dedo (com feedback visual de toque + ext_click_area)
static lv_obj_t* make_touch_btn(lv_obj_t *parent, const char *txt, int w, int h,
                                lv_color_t bg, lv_color_t border_col,
                                const lv_font_t *font, lv_event_cb_t cb, void *user = NULL) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_ext_click_area(b, 8);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_bg_color(b, border_col, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, border_col, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_radius(b, 12, 0);
    lv_obj_set_style_shadow_color(b, border_col, LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(b, 12, LV_STATE_PRESSED);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(l, font ? font : &lv_font_montserrat_14, 0);
    lv_obj_center(l);
    return b;
}

// Toast
static lv_obj_t *active_toast = nullptr;
static lv_timer_t *toast_timer = nullptr;
static void toast_auto_delete_cb(lv_timer_t *t) {
    (void)t;
    if (active_toast && lv_obj_is_valid(active_toast)) lv_obj_del(active_toast);
    active_toast = nullptr;
    lv_timer_del(t);
    toast_timer = nullptr;
}

// Alerta modal
static lv_obj_t *active_alert = nullptr;
static lv_timer_t *alert_timer = nullptr;
static void alert_destroy() {
    if (alert_timer) { lv_timer_del(alert_timer); alert_timer = nullptr; }
    if (active_alert && lv_obj_is_valid(active_alert)) lv_obj_del(active_alert);
    active_alert = nullptr;
}
static void alert_auto_close_cb(lv_timer_t *t) {
    (void)t;
    alert_destroy();
}
static void alert_ok_cb(lv_event_t *e) {
    (void)e;
    alert_destroy();
}

// Animacoes de Radar (Tile 1) e Sonar (Tile 2)
static void anim_radar_sweep_cb(void *var, int32_t v) {
    if (!var) return;
    lv_arc_set_angles((lv_obj_t *)var, v, (v + 40) % 360);
}

static void anim_sonar_ring_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_set_size((lv_obj_t *)var, v, v);
    lv_obj_set_style_opa((lv_obj_t *)var, (uint8_t)constrain(255 - (v * 255 / 136), 25, 255), 0);
}

static void set_tile_animations(int active_idx) {
    FaceHandler::setEnabled(active_idx == 0 && !PwnSleep::isScreenOff());

    if (radar_sweep_line) {
        lv_anim_delete(radar_sweep_line, anim_radar_sweep_cb);
        if (active_idx == 1) {
            lv_anim_t a_sweep;
            lv_anim_init(&a_sweep);
            lv_anim_set_var(&a_sweep, radar_sweep_line);
            lv_anim_set_values(&a_sweep, 0, 360);
            lv_anim_set_duration(&a_sweep, 2400);
            lv_anim_set_repeat_count(&a_sweep, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_exec_cb(&a_sweep, anim_radar_sweep_cb);
            lv_anim_start(&a_sweep);
        }
    }

    if (sonar_ring1 && sonar_ring2) {
        lv_anim_delete(sonar_ring1, anim_sonar_ring_cb);
        lv_anim_delete(sonar_ring2, anim_sonar_ring_cb);
        if (active_idx == 2) {
            lv_anim_t s1, s2;
            lv_anim_init(&s1);
            lv_anim_set_var(&s1, sonar_ring1);
            lv_anim_set_values(&s1, 20, 134);
            lv_anim_set_duration(&s1, 2000);
            lv_anim_set_repeat_count(&s1, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_exec_cb(&s1, anim_sonar_ring_cb);
            lv_anim_start(&s1);

            lv_anim_init(&s2);
            lv_anim_set_var(&s2, sonar_ring2);
            lv_anim_set_values(&s2, 62, 134);
            lv_anim_set_duration(&s2, 2000);
            lv_anim_set_repeat_count(&s2, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_exec_cb(&s2, anim_sonar_ring_cb);
            lv_anim_start(&s2);
        }
    }
}

// ============================================================================
// Lanterna AMOLED (Full-White 100% Brightness Overlay)
// ============================================================================
static void toggle_torch_overlay() {
    if (torch_overlay && lv_obj_is_valid(torch_overlay)) {
        lv_obj_del(torch_overlay);
        torch_overlay = nullptr;
        if (PwnSleep::set_brightness) PwnSleep::set_brightness(PwnSleep::full_brightness);
        return;
    }
    if (PwnSleep::set_brightness) PwnSleep::set_brightness(255);
    torch_overlay = lv_obj_create(lv_screen_active());
    lv_obj_set_size(torch_overlay, 368, 448);
    lv_obj_center(torch_overlay);
    lv_obj_set_style_bg_color(torch_overlay, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_border_width(torch_overlay, 0, 0);
    lv_obj_set_style_radius(torch_overlay, 0, 0);
    lv_obj_add_flag(torch_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *lbl = lv_label_create(torch_overlay);
    lv_label_set_text(lbl, "LANTERNA AMOLED\n\n(Toque em qualquer lugar\npara desligar)");
    lv_obj_set_style_text_color(lbl, lv_color_hex(0x1E293B), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(lbl);
    lv_obj_add_event_cb(torch_overlay, [](lv_event_t *e) {
        (void)e;
        toggle_torch_overlay();
    }, LV_EVENT_CLICKED, NULL);
}

// ============================================================================
// Quick Control Center & App Launcher Dock (abre ao tocar na Dynamic Island)
// ============================================================================
static void hide_quick_dock() {
    if (quick_dock_backdrop && lv_obj_is_valid(quick_dock_backdrop)) {
        lv_obj_del(quick_dock_backdrop);
    }
    quick_dock_backdrop = nullptr;
}

static void show_quick_dock() {
    if (quick_dock_backdrop) { hide_quick_dock(); return; }
    AudioHandler::beep(2300, 20);

    quick_dock_backdrop = lv_obj_create(lv_screen_active());
    lv_obj_set_size(quick_dock_backdrop, 368, 448);
    lv_obj_center(quick_dock_backdrop);
    lv_obj_set_style_bg_color(quick_dock_backdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(quick_dock_backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(quick_dock_backdrop, 0, 0);
    lv_obj_set_style_radius(quick_dock_backdrop, 0, 0);
    lv_obj_clear_flag(quick_dock_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(quick_dock_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(quick_dock_backdrop, [](lv_event_t *e) {
        if (lv_event_get_target(e) == quick_dock_backdrop) hide_quick_dock();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *panel = lv_obj_create(quick_dock_backdrop);
    lv_obj_set_size(panel, 352, 404);
    lv_obj_center(panel);
    style_glass_card(panel, theme_accent_color, 22, 10);
    lv_obj_set_style_border_width(panel, 2, 0);

    lv_obj_t *hdr = lv_label_create(panel);
    lv_label_set_text(hdr, LV_SYMBOL_HOME " CENTRAL RAPIDA & APPS");
    lv_obj_set_style_text_color(hdr, theme_accent_color, 0);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_14, 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 2);

    // 4 Botoes Rapidos Superiores (Grandes p/ Dedo)
    struct QuickAct { const char *label; lv_color_t col; int id; };
    static const QuickAct kActs[4] = {
        {LV_SYMBOL_EYE_OPEN " Luz",   COLOR_WHITE,  0},
        {LV_SYMBOL_REFRESH " Tema",   COLOR_CYAN,   1},
        {LV_SYMBOL_EYE_CLOSE " AOD",  COLOR_PURPLE, 2},
        {LV_SYMBOL_POWER " Pwr",      COLOR_RED,    3},
    };
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = lv_button_create(panel);
        lv_obj_set_size(b, 78, 44);
        lv_obj_set_pos(b, i * 83, 28);
        lv_obj_set_style_bg_color(b, COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(b, kActs[i].col, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_radius(b, 12, 0);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            int id = (int)(intptr_t)lv_event_get_user_data(e);
            hide_quick_dock();
            if (id == 0) toggle_torch_overlay();
            else if (id == 1) PwnUI::nextTheme();
            else if (id == 2) PwnUI::showScreensaver(true);
            else if (id == 3) PwnUI::showPowerMenu();
        }, LV_EVENT_CLICKED, (void *)(intptr_t)kActs[i].id);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, kActs[i].label);
        lv_obj_set_style_text_color(l, kActs[i].col, 0);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_center(l);
    }

    // Grid 2x5 de Apps Grandes (160x52px cada botao!)
    static const char *kTileNames[10] = {
        LV_SYMBOL_HOME "  Cyber-Pet",      LV_SYMBOL_WIFI "  Wi-Fi Radar",
        LV_SYMBOL_BLUETOOTH "  BLE Sonar", LV_SYMBOL_WARNING "  Lab RED",
        LV_SYMBOL_SD_CARD "  PCAP & SD",   LV_SYMBOL_CHARGE "  Hardware IMU",
        LV_SYMBOL_BELL "  Relogio",        LV_SYMBOL_SETTINGS "  Ajustes",
        LV_SYMBOL_PLAY "  IR Remote",      LV_SYMBOL_COPY "  IR Cloner"
    };
    for (int t = 0; t < 10; t++) {
        lv_obj_t *b = lv_button_create(panel);
        lv_obj_set_size(b, 160, 52);
        int col = t % 2;
        int row = t / 2;
        lv_obj_set_pos(b, col * 168, 82 + row * 58);
        bool is_cur = (t == current_tile);
        lv_obj_set_style_bg_color(b, is_cur ? lv_color_hex(0x162A4A) : COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(b, is_cur ? theme_accent_color : COLOR_CARD_BORDER, 0);
        lv_obj_set_style_border_width(b, is_cur ? 2 : 1, 0);
        lv_obj_set_style_radius(b, 14, 0);
        lv_obj_add_event_cb(b, [](lv_event_t *e) {
            int target = (int)(intptr_t)lv_event_get_user_data(e);
            hide_quick_dock();
            PwnUI::setTile(target);
            AudioHandler::beep(2100, 20);
        }, LV_EVENT_CLICKED, (void *)(intptr_t)t);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, kTileNames[t]);
        lv_obj_set_style_text_color(l, is_cur ? theme_accent_color : COLOR_WHITE, 0);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
        lv_obj_center(l);
    }
}

// ============================================================================
// Eventos dos botoes do Pet (Tile 0) com trava de cooldown e saciedade
// ============================================================================
static void btn_pet_feed_cb(lv_event_t *e) {
    (void)e;
    int cd = 0;
    bool full = false;
    if (!PwnPet::tryFeed(14, cd, full)) {
        FaceHandler::setFace(full ? FACE_HAPPY : FACE_SLEEPY);
        FaceHandler::triggerWiggle();
        AudioHandler::beep(1150, 30);
        char msg[64];
        if (full) {
            PwnPet::setCustomSpeech("» Buuuurp! To cheinho, nao cabe nem 1 bit!", 4500);
            snprintf(msg, sizeof(msg), "Lele ja esta cheio (%u%%)! Sem XP extra.", (unsigned)PwnPet::stats.hunger);
        } else {
            PwnPet::setCustomSpeech("» Calma ai, ainda to mastigando os bytes!", 4000);
            snprintf(msg, sizeof(msg), "Digestao em andamento! Aguarde %ds.", cd);
        }
        PwnUI::showToast(msg);
        PwnUI::updatePetStats();
        return;
    }
    FaceHandler::triggerEating();
    PwnPet::setCustomSpeech("» Nham nham! Pacote Wi-Fi quentinho e crocante! (+4 XP)", 5000);
    PwnUI::showToast("Nham! (+14% Energia, +4 XP)!");
    PwnUI::updatePetStats();
}

static void btn_pet_care_cb(lv_event_t *e) {
    (void)e;
    int cd = 0;
    if (!PwnPet::tryCare(cd)) {
        FaceHandler::wink();
        FaceHandler::triggerWiggle();
        FaceHandler::spawnParticle("♥", COLOR_PURPLE);
        AudioHandler::beep(1800, 25);
        PwnPet::setCustomSpeech("» Hehe, adoro cafune (XP recarregando)!", 4000);
        char msg[64];
        snprintf(msg, sizeof(msg), "Carinho em recarga de XP (%ds)...", cd);
        PwnUI::showToast(msg);
        PwnUI::updatePetStats();
        return;
    }
    FaceHandler::setFace(FACE_LOVE);
    FaceHandler::wink();
    FaceHandler::triggerJump();
    FaceHandler::spawnParticle("♥", COLOR_RED);
    FaceHandler::spawnParticle("★", COLOR_AMBER);
    AudioHandler::beep(2600, 30);
    PwnPet::setCustomSpeech("» Ownnn! Cafune no chassi! To ronronando em PWM! ♥", 5000);
    PwnUI::showToast("Carinho recebido! (+4% Humor, +2 XP)");
    PwnUI::updatePetStats();
}

static void btn_pet_play_cb(lv_event_t *e) {
    (void)e;
    int cd = 0;
    bool got_xp = PwnPet::tryPlay(cd);
    FaceHandler::triggerRandomTrick();
    if (got_xp) {
        PwnUI::showToast("Brincadeira Cyber! (+7% Humor, +3 XP)");
    } else {
        char msg[64];
        snprintf(msg, sizeof(msg), "Show de manobras! (XP em %ds)", cd);
        PwnUI::showToast(msg);
    }
    PwnUI::updatePetStats();
}

static void btn_pet_speech_cb(lv_event_t *e) {
    (void)e;
    PwnPet::pickFunnySpeech();
    FaceHandler::triggerBounce();
    FaceHandler::wink();
    FaceHandler::spawnParticle("♪", COLOR_CYAN);
    AudioHandler::beep(2150, 22);
    PwnUI::updatePetStats();
}

static void btn_pet_face_cb(lv_event_t *e) {
    (void)e;
    FaceHandler::cycleExpression();
    PwnPet::pickFunnySpeech();
    PwnUI::updatePetStats();
}

// ============================================================================
// Eventos de Configuracoes do Relogio (Tile 7)
// ============================================================================
static void apply_brightness_val(int val) {
    val = constrain(val, 15, 255);
    if (PwnSleep::set_brightness) {
        PwnSleep::set_brightness(val);
        PwnSleep::full_brightness = val;
    }
    if (slider_brightness) lv_slider_set_value(slider_brightness, val, LV_ANIM_ON);
    if (lbl_brightness_val) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d%%", (val * 100) / 255);
        lv_label_set_text(lbl_brightness_val, buf);
    }
    ConfigManager::getInstance()->set("disp_brightness", (int64_t)val);
}

static void slider_brightness_cb(lv_event_t *e) {
    lv_obj_t *slider = (lv_obj_t *)lv_event_get_target(e);
    apply_brightness_val((int)lv_slider_get_value(slider));
}

static void update_timeout_pills(int active_sec) {
    static const int kTmos[4] = {15, 30, 60, 120};
    for (int i = 0; i < 4; i++) {
        if (!btn_tmo_pills[i]) continue;
        bool on = (kTmos[i] == active_sec);
        lv_obj_set_style_bg_color(btn_tmo_pills[i], on ? lv_color_hex(0x281B00) : COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(btn_tmo_pills[i], on ? COLOR_AMBER : COLOR_CARD_BORDER, 0);
        lv_obj_set_style_border_width(btn_tmo_pills[i], on ? 2 : 1, 0);
    }
    if (lbl_timeout_val) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d s", active_sec);
        lv_label_set_text(lbl_timeout_val, buf);
    }
}

static void update_cpu_pills(int mode) {
    for (int i = 0; i < 3; i++) {
        if (!btn_cpu_pills[i]) continue;
        bool on = (i == mode);
        lv_obj_set_style_bg_color(btn_cpu_pills[i], on ? lv_color_hex(0x0A2636) : COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(btn_cpu_pills[i], on ? COLOR_CYAN : COLOR_CARD_BORDER, 0);
        lv_obj_set_style_border_width(btn_cpu_pills[i], on ? 2 : 1, 0);
    }
}

static void refresh_cfg_rtc_preview() {
    if (!lbl_cfg_rtc_preview) return;
    char buf[48];
    snprintf(buf, sizeof(buf), "%s  •  %s",
             PwnRTC::getShortTimeString().c_str(),
             PwnRTC::getDateString().c_str());
    lv_label_set_text(lbl_cfg_rtc_preview, buf);
}

// Ajusta hora/minuto/dia/mes diretamente no RTC PCF85063 pelo touch!
static void cfg_rtc_adjust(int dh, int dmin, int dday, int dmon) {
    time_t now = time(nullptr);
    struct tm t = {};
    localtime_r(&now, &t);
    int y   = t.tm_year + 1900;
    int mon = t.tm_mon + 1;
    int day = t.tm_mday;
    int hr  = (t.tm_hour + dh + 24) % 24;
    int mn  = (t.tm_min + dmin + 60) % 60;
    if (dday != 0) day = ((day - 1 + dday + 31) % 31) + 1;
    if (dmon != 0) mon = ((mon - 1 + dmon + 12) % 12) + 1;
    PwnRTC::setDateTime(y, mon, day, hr, mn, 0);
    refresh_cfg_rtc_preview();
    AudioHandler::beep(2100, 20);
}

static void sw_sound_cb(lv_event_t *e) {
    lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    AudioHandler::setAmpPower(on);
    ConfigManager::getInstance()->set("sys_sound_amp", on);
    if (on) AudioHandler::beep(2200, 35);
    PwnUI::showToast(on ? "Audio ES8311 ativado" : "Audio silenciado");
}

static void sw_sniffer_cb(lv_event_t *e) {
    lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    ConfigManager::getInstance()->set("atk_auto_scan", on);
    if (on) { WiFiTools::beginNewCapture(); WiFiTools::startSnifferPassive(); }
    else { WiFiTools::stopSniffer(); }
    PwnUI::showToast(on ? "Sniffer 802.11 ativo" : "Sniffer parado");
}

static void sw_voice_cb(lv_event_t *e) {
    lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    PwnVoice::setEnabled(on);
    if (on) AudioHandler::beep(2450, 30);
    PwnUI::showToast(on ? "Voz Offline VAD ligada" : "Voz Offline desligada");
}

static void btn_theme_select_cb(lv_event_t *e) {
    int th = (int)(intptr_t)lv_event_get_user_data(e);
    PwnUI::setTheme((UITheme)th);
    ConfigManager::getInstance()->set("disp_theme", (int64_t)th);
    ConfigManager::getInstance()->save();
    AudioHandler::beep(2000 + th * 250, 35);
    PwnUI::showToast("Tema visual aplicado!");
}

// ============================================================================
// Comandos Wi-Fi (Tile 1) e BLE (Tile 2) + Modais Taticos de Inspecao
// ============================================================================
static void btn_wifi_rescan_cb(lv_event_t *e) {
    (void)e;
    WiFiTools::beginNewCapture();
    WiFiTools::startSnifferPassive();
    AudioHandler::beep(2400, 35);
    PwnUI::showToast("Captura reiniciada (canais 1..13)");
}

static void btn_wifi_sniff_cb(lv_event_t *e) {
    (void)e;
    if (WiFiTools::isSniffing()) WiFiTools::stopSniffer();
    else WiFiTools::startSnifferPassive();
    AudioHandler::beep(1800, 35);
}

static void wifi_toggle_hop_cb(lv_event_t *e) {
    (void)e;
    bool next_hop = !WiFiTools::channelHopEnabled();
    if (next_hop) WiFiTools::startChannelHop(1, 13);
    else WiFiTools::stopChannelHop();
    AudioHandler::beep(next_hop ? 2350 : 1850, 30);
    PwnUI::showToast(next_hop ? "Channel Hopping 1..13 ATIVO" : "Canal Wi-Fi TRAVADO no canal atual");
}

static void show_wifi_ap_modal(int ap_idx) {
    int ap_n = WiFiTools::getAPCount();
    if (ap_idx < 0 || ap_idx >= ap_n) {
        PwnUI::showToast("Toque em Nova Captura para listar redes");
        return;
    }
    if (wifi_modal_backdrop && lv_obj_is_valid(wifi_modal_backdrop)) {
        lv_obj_del(wifi_modal_backdrop);
        wifi_modal_backdrop = nullptr;
    }
    s_selected_ap_idx = ap_idx;
    SniffedDevice ap = WiFiTools::getAP(ap_idx);

    wifi_modal_backdrop = lv_obj_create(screen);
    lv_obj_set_size(wifi_modal_backdrop, 368, 448);
    lv_obj_center(wifi_modal_backdrop);
    lv_obj_set_style_bg_color(wifi_modal_backdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(wifi_modal_backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(wifi_modal_backdrop, 0, 0);
    lv_obj_clear_flag(wifi_modal_backdrop, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *card = lv_obj_create(wifi_modal_backdrop);
    lv_obj_set_size(card, 344, 348);
    lv_obj_center(card);
    style_glass_card(card, COLOR_GREEN, 20, 12);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x08131E), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);

    lv_obj_t *hdr = lv_label_create(card);
    lv_label_set_text(hdr, LV_SYMBOL_WIFI "  INSPETOR DE REDE WI-FI");
    lv_obj_set_style_text_color(hdr, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 2);

    char info[256];
    snprintf(info, sizeof(info),
             "SSID: %s\n"
             "BSSID: %02X:%02X:%02X:%02X:%02X:%02X\n"
             "Sinal: %d dBm  |  Canal: CH %d\n"
             "Seguranca: %s  |  Pacotes: %d\n"
             "Hopping: %s  |  EAPOL: %s",
             ap.ssid.length() ? ap.ssid.c_str() : "(Rede Oculta)",
             ap.bssid[0], ap.bssid[1], ap.bssid[2], ap.bssid[3], ap.bssid[4], ap.bssid[5],
             ap.rssi, ap.channel,
             (ap.encryption == 0) ? "OPEN" : "WPA2/WPA3",
             ap.packet_count,
             WiFiTools::channelHopEnabled() ? "AUTO 1..13" : "CANAL FIXO",
             ap.has_eapol ? "CAPTURADO!" : "Aguardando");

    lv_obj_t *lbl_info = lv_label_create(card);
    lv_label_set_text(lbl_info, info);
    lv_obj_set_width(lbl_info, 316);
    lv_obj_set_style_text_color(lbl_info, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_info, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_info, LV_ALIGN_TOP_LEFT, 2, 34);

    char lock_txt[36];
    snprintf(lock_txt, sizeof(lock_txt), "Fixar Sniffer no CH %d", ap.channel);
    lv_obj_t *b_lock = make_touch_btn(card, lock_txt, 152, 46,
                                      lv_color_hex(0x0A2618), COLOR_GREEN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e;
        SniffedDevice d = WiFiTools::getAP(s_selected_ap_idx);
        int ch = constrain(d.channel, 1, 13);
        WiFiTools::stopChannelHop();
        WiFiTools::current_channel = (uint8_t)ch;
        esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
        if (!WiFiTools::isSniffing()) WiFiTools::startSnifferPassive();
        AudioHandler::beep(2450, 35);
        char msg[64];
        snprintf(msg, sizeof(msg), "Sniffer fixado no Canal %d (%s)", ch, d.ssid.c_str());
        PwnUI::showToast(msg);
        if (wifi_modal_backdrop) { lv_obj_del(wifi_modal_backdrop); wifi_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_lock, 0, 148);

    lv_obj_t *b_hop = make_touch_btn(card, "Varredura 1..13", 152, 46,
                                     lv_color_hex(0x0D2235), COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e;
        WiFiTools::startChannelHop(1, 13);
        if (!WiFiTools::isSniffing()) WiFiTools::startSnifferPassive();
        AudioHandler::beep(2200, 30);
        PwnUI::showToast("Channel Hopping 1..13 ativado!");
        if (wifi_modal_backdrop) { lv_obj_del(wifi_modal_backdrop); wifi_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_hop, 164, 148);

    lv_obj_t *b_save = make_touch_btn(card, LV_SYMBOL_SD_CARD " Exportar Redes p/ SD", 316, 46,
                                      lv_color_hex(0x261B06), COLOR_AMBER, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        WiFiTools::persistDevices();
        WiFiTools::saveDevices("/captures/networks.json");
        AudioHandler::beep(2500, 35);
        PwnUI::showToast("Lista Wi-Fi salva em /captures/networks.json");
        if (wifi_modal_backdrop) { lv_obj_del(wifi_modal_backdrop); wifi_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_save, 0, 204);

    lv_obj_t *b_close = make_touch_btn(card, "FECHAR", 316, 44,
                                       COLOR_DARK_GREY, COLOR_WHITE, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        if (wifi_modal_backdrop) { lv_obj_del(wifi_modal_backdrop); wifi_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_close, 0, 260);
}

static void wifi_row_inspect_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    AudioHandler::beep(2150, 20);
    show_wifi_ap_modal(idx);
}

static void btn_ble_scan_cb(lv_event_t *e) {
    (void)e;
    AudioHandler::beep(2200, 25);
    PwnBLE::scan(2);
    PwnPet::addBLE();
    PwnUI::showToast("Varredura BLE iniciada (2s async)...");
}

static void btn_ble_clear_cb(lv_event_t *e) {
    (void)e;
    BleBlue::clear();
    PwnBLE::clear();
    BleIds::foxhuntStop();
    AudioHandler::beep(1200, 35);
    PwnUI::showToast("Inventario BLE limpo");
}

static void show_ble_dev_modal(int row_idx) {
    const BleDevice *dv = BleBlue::get(row_idx);
    if (!dv || !dv->used) {
        PwnUI::showToast("Toque em Scan BLE para descobrir alvos");
        return;
    }
    if (ble_modal_backdrop && lv_obj_is_valid(ble_modal_backdrop)) {
        lv_obj_del(ble_modal_backdrop);
        ble_modal_backdrop = nullptr;
    }
    s_selected_ble_idx = row_idx;

    ble_modal_backdrop = lv_obj_create(screen);
    lv_obj_set_size(ble_modal_backdrop, 368, 448);
    lv_obj_center(ble_modal_backdrop);
    lv_obj_set_style_bg_color(ble_modal_backdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(ble_modal_backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(ble_modal_backdrop, 0, 0);
    lv_obj_clear_flag(ble_modal_backdrop, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *card = lv_obj_create(ble_modal_backdrop);
    lv_obj_set_size(card, 344, 356);
    lv_obj_center(card);
    style_glass_card(card, COLOR_CYAN, 20, 12);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x08131E), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);

    lv_obj_t *hdr = lv_label_create(card);
    lv_label_set_text(hdr, LV_SYMBOL_BLUETOOTH "  INSPETOR & GATT BLE");
    lv_obj_set_style_text_color(hdr, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 2);

    const char *nm = (dv->ad.has_name && dv->ad.name[0]) ? dv->ad.name : "(Sem Nome)";
    bool is_fox = BleIds::foxhuntActive() && memcmp(BleIds::foxhuntTarget(), dv->addr, 6) == 0;

    char info[256];
    snprintf(info, sizeof(info),
             "Nome: %s\n"
             "MAC: %02X:%02X:%02X:%02X:%02X:%02X\n"
             "Vendor: %s\n"
             "RSSI: %d dBm  |  UUIDs16: %u\n"
             "Flags: %s | %s | Pacotes: %u",
             nm,
             dv->addr[0], dv->addr[1], dv->addr[2], dv->addr[3], dv->addr[4], dv->addr[5],
             bleVendorName(dv->ad.vendor),
             dv->rssi, (unsigned)dv->ad.n_svc,
             BleBlue::isConnectable(dv) ? "Connectable" : "Beacon",
             dv->ad.hid ? "HID Keyb/Mouse" : "Standard",
             (unsigned)dv->seen_count);

    lv_obj_t *lbl_info = lv_label_create(card);
    lv_label_set_text(lbl_info, info);
    lv_obj_set_width(lbl_info, 316);
    lv_obj_set_style_text_color(lbl_info, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_info, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_info, LV_ALIGN_TOP_LEFT, 2, 32);

    lv_obj_t *b_fox = make_touch_btn(card, is_fox ? "Parar Foxhunt" : "Travar Foxhunt", 152, 46,
                                     lv_color_hex(0x0A2430), COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e;
        const BleDevice *d = BleBlue::get(s_selected_ble_idx);
        if (d && d->used) {
            if (BleIds::foxhuntActive() && memcmp(BleIds::foxhuntTarget(), d->addr, 6) == 0) {
                BleIds::foxhuntStop();
                AudioHandler::beep(1400, 30);
                PwnUI::showToast("Foxhunt desativado");
            } else {
                BleIds::foxhuntStart(d->addr);
                AudioHandler::beep(2500, 35);
                char msg[56];
                snprintf(msg, sizeof(msg), "Foxhunt travado em %02X:%02X:%02X",
                         d->addr[3], d->addr[4], d->addr[5]);
                PwnUI::showToast(msg);
            }
        }
        if (ble_modal_backdrop) { lv_obj_del(ble_modal_backdrop); ble_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_fox, 0, 152);

    lv_obj_t *b_gatt = make_touch_btn(card, "Auditar GATT", 152, 46,
                                      lv_color_hex(0x220D30), COLOR_PURPLE, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e;
        const BleDevice *d = BleBlue::get(s_selected_ble_idx);
        if (d && d->used) {
            PwnUI::showToast("Conectando e enumerando GATT...");
            int n_chars = BleGatt::audit(d->addr);
            AudioHandler::beep(n_chars >= 0 ? 2550 : 1200, 40);
            char msg[80];
            if (n_chars >= 0) {
                snprintf(msg, sizeof(msg), "GATT OK: %d characteristics enumeradas!", n_chars);
            } else if (n_chars == -1) {
                snprintf(msg, sizeof(msg), "GATT: MAC fora de /allowlist/ble.txt");
            } else {
                snprintf(msg, sizeof(msg), "Alvo nao aceitou conexao GATT");
            }
            PwnUI::showToast(msg);
        }
        if (ble_modal_backdrop) { lv_obj_del(ble_modal_backdrop); ble_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_gatt, 164, 152);

    lv_obj_t *b_rep = make_touch_btn(card, LV_SYMBOL_SD_CARD " Salvar Relatorio BLE", 316, 46,
                                     lv_color_hex(0x092617), COLOR_GREEN, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        bool ok = BleBlue::writeReport("/reports/ble_inventory.md");
        AudioHandler::beep(ok ? 2450 : 1250, 35);
        PwnUI::showToast(ok ? "Inventario salvo em /reports/ble_inventory.md" : "Relatorio gerado (SD ausente)");
        if (ble_modal_backdrop) { lv_obj_del(ble_modal_backdrop); ble_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_rep, 0, 208);

    lv_obj_t *b_close = make_touch_btn(card, "FECHAR", 316, 44,
                                       COLOR_DARK_GREY, COLOR_WHITE, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        if (ble_modal_backdrop) { lv_obj_del(ble_modal_backdrop); ble_modal_backdrop = nullptr; }
    });
    lv_obj_set_pos(b_close, 0, 264);
}

static void ble_row_foxhunt_cb(lv_event_t *e) {
    int row_idx = (int)(intptr_t)lv_event_get_user_data(e);
    AudioHandler::beep(2150, 20);
    show_ble_dev_modal(row_idx);
}

// ============================================================================
// Comandos RED & Auditoria (Tile 3)
// ============================================================================
static void btn_arm_check_cb(lv_event_t *e) {
    (void)e;
    RedGate::loadAllowlist();
    bool armed = RedGate::isArmed();
    bool therm = RedGate::thermalOk();
    int al_n = RedGate::allowlistCount();
    AudioHandler::beep(armed ? 1400 : 2100, 40);
    char msg[96];
    snprintf(msg, sizeof(msg), "ARM GPIO%d: %s | Allowlist: %d BSSID(s) | Termico: %s",
             RED_ARM_GPIO, armed ? "ARMADO" : "SAFE (BLUE)", al_n, therm ? "OK" : "QUENTE");
    PwnUI::showToast(msg);
}

static void btn_portal_toggle_cb(lv_event_t *e) {
    (void)e;
    bool on = !EvilPortal::isActive();
    PwnAttack::enableEvilPortal(on);
    on = EvilPortal::isActive();
    AudioHandler::beep(on ? 1500 : 1000, 45);
    if (on) {
        char b[72];
        snprintf(b, sizeof(b), "Portal ativo: %s", PwnAttack::getPortalSSID().c_str());
        PwnUI::showToast(b);
    } else {
        PwnUI::showToast("Portal Cativo desligado");
    }
}

static void btn_deauth_toggle_cb(lv_event_t *e) {
    (void)e;
    WiFiTools::enableDeauth(!Deauth::isActive());
    deauth_on = Deauth::isActive();
    AudioHandler::beep(deauth_on ? 950 : 1600, 45);
    if (!deauth_on && strcmp(Deauth::lastResult(), "OK") != 0 && strcmp(Deauth::lastResult(), "UI_OFF") != 0) {
        char b[72];
        snprintf(b, sizeof(b), "Recusado: %s", Deauth::lastResult());
        PwnUI::showToast(b);
    }
}

static void btn_espnow_report_cb(lv_event_t *e) {
    (void)e;
    bool ok = EspNowScan::writeReport("/reports/espnow_inventory.md");
    AudioHandler::beep(ok ? 2300 : 1200, 35);
    char b[72];
    snprintf(b, sizeof(b), ok ? "ESP-NOW: %d peers salvos em /reports/" : "ESP-NOW: %d peers (sem SD)",
             EspNowScan::count());
    PwnUI::showToast(b);
}

static void btn_wps_report_cb(lv_event_t *e) {
    (void)e;
    bool ok = WpsBlue::writeReport("/reports/wps_inventory.md");
    AudioHandler::beep(ok ? 2350 : 1200, 35);
    char b[72];
    snprintf(b, sizeof(b), ok ? "Relatorio WPS salvo (%d ON / %d LOCK)" : "WPS: %d ON / %d LOCK (sem SD)",
             WpsBlue::countWpsOn(), WpsBlue::countWpsLocked());
    PwnUI::showToast(b);
}

// ============================================================================
// Menu de Energia com Backdrop Full-Screen
// ============================================================================
static void power_menu_cb(lv_event_t *e) {
    int opt = (int)(intptr_t)lv_event_get_user_data(e);
    PwnUI::hidePowerMenu();
    switch (opt) {
        case 0:
            AudioHandler::beep(800, 90);
            PwnSleep::enterDeep();
            break;
        case 1:
            AudioHandler::beep(2000, 60);
            ESP.restart();
            break;
        case 2:
            AudioHandler::beep(1500, 35);
            PwnSleep::turnScreenOff();
            break;
    }
}

void PwnUI::showPowerMenu() {
    if (power_menu_backdrop) return;
    power_menu_backdrop = lv_obj_create(lv_screen_active());
    lv_obj_set_size(power_menu_backdrop, 368, 448);
    lv_obj_center(power_menu_backdrop);
    lv_obj_set_style_bg_color(power_menu_backdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(power_menu_backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(power_menu_backdrop, 0, 0);
    lv_obj_clear_flag(power_menu_backdrop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(power_menu_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(power_menu_backdrop, [](lv_event_t *e) {
        if (lv_event_get_target(e) == power_menu_backdrop) PwnUI::hidePowerMenu();
    }, LV_EVENT_CLICKED, NULL);

    lv_obj_t *card = lv_obj_create(power_menu_backdrop);
    lv_obj_set_size(card, 320, 252);
    lv_obj_center(card);
    style_glass_card(card, theme_accent_color, 20, 16);
    lv_obj_set_style_border_width(card, 2, 0);

    lv_obj_t *hdr = lv_label_create(card);
    lv_label_set_text(hdr, "CONTROLE DE ENERGIA");
    lv_obj_set_style_text_color(hdr, theme_accent_color, 0);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_MID, 0, 0);

    struct { const char *txt; const char *sym; lv_color_t c; } opts[] = {
        {"Deep Sleep (Desligar)", LV_SYMBOL_POWER,     COLOR_RED},
        {"Reiniciar Sistema",     LV_SYMBOL_REFRESH,   COLOR_AMBER},
        {"Apagar Tela AMOLED",    LV_SYMBOL_EYE_CLOSE, COLOR_CYAN},
    };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *b = lv_button_create(card);
        lv_obj_set_size(b, 284, 50);
        lv_obj_align(b, LV_ALIGN_TOP_MID, 0, 38 + i * 60);
        lv_obj_set_style_bg_color(b, COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(b, opts[i].c, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_radius(b, 14, 0);
        lv_obj_add_event_cb(b, power_menu_cb, LV_EVENT_CLICKED, (void*)(intptr_t)i);
        lv_obj_t *l = lv_label_create(b);
        char buf[40];
        snprintf(buf, sizeof(buf), "%s  %s", opts[i].sym, opts[i].txt);
        lv_label_set_text(l, buf);
        lv_obj_set_style_text_color(l, opts[i].c, 0);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
        lv_obj_center(l);
    }
}

void PwnUI::hidePowerMenu() {
    if (power_menu_backdrop && lv_obj_is_valid(power_menu_backdrop)) {
        lv_obj_del(power_menu_backdrop);
    }
    power_menu_backdrop = nullptr;
}

bool PwnUI::isPowerMenuActive() {
    return power_menu_backdrop != nullptr;
}

// ============================================================================
// TILE 0: CYBER-PET CORE (Holographic Companion Dashboard)
// ============================================================================
static void create_tile_pet(lv_obj_t *tile) {
    lv_obj_t *top_row = lv_obj_create(tile);
    lv_obj_set_size(top_row, 344, 36);
    lv_obj_align(top_row, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_set_style_bg_opa(top_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top_row, 0, 0);
    lv_obj_set_style_pad_all(top_row, 0, 0);
    lv_obj_set_flex_flow(top_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lbl_pet_name = lv_label_create(top_row);
    lv_label_set_text(lbl_pet_name, PwnPet::stats.name.c_str());
    lv_obj_set_style_text_color(lbl_pet_name, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_pet_name, &lv_font_montserrat_20, 0);
    theme_follow(lbl_pet_name);

    lv_obj_t *lvl_badge = lv_obj_create(top_row);
    lv_obj_set_size(lvl_badge, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(lvl_badge, lv_color_hex(0x241700), 0);
    lv_obj_set_style_pad_hor(lvl_badge, 12, 0);
    lv_obj_set_style_pad_ver(lvl_badge, 4, 0);
    lv_obj_set_style_radius(lvl_badge, 12, 0);
    lv_obj_set_style_border_color(lvl_badge, COLOR_AMBER, 0);
    lv_obj_set_style_border_width(lvl_badge, 1, 0);
    lv_obj_clear_flag(lvl_badge, LV_OBJ_FLAG_SCROLLABLE);
    lbl_pet_lvl = lv_label_create(lvl_badge);
    lv_label_set_text(lbl_pet_lvl, "LVL 1");
    lv_obj_set_style_text_color(lbl_pet_lvl, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_pet_lvl, &lv_font_montserrat_14, 0);

    lv_obj_t *stage_badge = lv_obj_create(top_row);
    lv_obj_set_size(stage_badge, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(stage_badge, lv_color_hex(0x1E092B), 0);
    lv_obj_set_style_pad_hor(stage_badge, 12, 0);
    lv_obj_set_style_pad_ver(stage_badge, 4, 0);
    lv_obj_set_style_radius(stage_badge, 12, 0);
    lv_obj_set_style_border_color(stage_badge, COLOR_PURPLE, 0);
    lv_obj_set_style_border_width(stage_badge, 1, 0);
    lv_obj_clear_flag(stage_badge, LV_OBJ_FLAG_SCROLLABLE);
    lbl_pet_stage = lv_label_create(stage_badge);
    lv_label_set_text(lbl_pet_stage, PwnPet::getStageName());
    lv_obj_set_style_text_color(lbl_pet_stage, COLOR_PURPLE, 0);
    lv_obj_set_style_text_font(lbl_pet_stage, &lv_font_montserrat_14, 0);

    lv_obj_t *face_w = FaceHandler::createFaceWidget(tile, 344, 130);
    lv_obj_align(face_w, LV_ALIGN_TOP_MID, 0, 46);

    lv_obj_t *balloon = lv_obj_create(tile);
    lv_obj_set_size(balloon, 344, 30);
    style_glass_card(balloon, COLOR_CARD_BORDER, 12, 4);
    lv_obj_align(balloon, LV_ALIGN_TOP_MID, 0, 182);
    lv_obj_add_flag(balloon, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(balloon, btn_pet_speech_cb, LV_EVENT_CLICKED, NULL);
    lbl_pet_speech = lv_label_create(balloon);
    lv_label_set_text(lbl_pet_speech, "» Toque em mim ou no visor p/ brincar!");
    lv_obj_set_style_text_color(lbl_pet_speech, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_pet_speech, &lv_font_montserrat_12, 0);
    lv_obj_center(lbl_pet_speech);

    lv_obj_t *xp_box = lv_obj_create(tile);
    lv_obj_set_size(xp_box, 344, 38);
    lv_obj_align(xp_box, LV_ALIGN_TOP_MID, 0, 218);
    style_glass_card(xp_box, COLOR_CARD_BORDER, 12, 6);

    lbl_xp_val = lv_label_create(xp_box);
    lv_label_set_text(lbl_xp_val, "XP: 0 / 100");
    lv_obj_set_style_text_color(lbl_xp_val, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_xp_val, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_xp_val, LV_ALIGN_TOP_LEFT, 4, -2);

    bar_xp = lv_bar_create(xp_box);
    lv_obj_set_size(bar_xp, 326, 8);
    lv_obj_align(bar_xp, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_bar_set_range(bar_xp, 0, 100);
    lv_bar_set_value(bar_xp, 0, LV_ANIM_ON);
    lv_obj_set_style_bg_color(bar_xp, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(bar_xp, COLOR_PURPLE, LV_PART_INDICATOR);

    lv_obj_t *stats_row = lv_obj_create(tile);
    lv_obj_set_size(stats_row, 344, 68);
    lv_obj_align(stats_row, LV_ALIGN_TOP_MID, 0, 262);
    style_glass_card(stats_row, COLOR_CARD_BORDER, 14, 6);
    lv_obj_set_flex_flow(stats_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(stats_row, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *c_hunger = lv_obj_create(stats_row);
    lv_obj_set_size(c_hunger, 104, 52);
    lv_obj_set_style_bg_opa(c_hunger, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(c_hunger, 0, 0);
    lv_obj_set_style_pad_all(c_hunger, 2, 0);
    lbl_hunger_val = lv_label_create(c_hunger);
    lv_label_set_text(lbl_hunger_val, "Energia: 80%");
    lv_obj_set_style_text_color(lbl_hunger_val, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_hunger_val, &lv_font_montserrat_12, 0);
    bar_hunger = lv_bar_create(c_hunger);
    lv_obj_set_size(bar_hunger, 96, 8);
    lv_obj_align(bar_hunger, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_bar_set_range(bar_hunger, 0, 100);
    lv_bar_set_value(bar_hunger, 80, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar_hunger, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(bar_hunger, COLOR_AMBER, LV_PART_INDICATOR);

    lv_obj_t *c_happy = lv_obj_create(stats_row);
    lv_obj_set_size(c_happy, 104, 52);
    lv_obj_set_style_bg_opa(c_happy, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(c_happy, 0, 0);
    lv_obj_set_style_pad_all(c_happy, 2, 0);
    lbl_happiness_val = lv_label_create(c_happy);
    lv_label_set_text(lbl_happiness_val, "Humor: 75%");
    lv_obj_set_style_text_color(lbl_happiness_val, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_happiness_val, &lv_font_montserrat_12, 0);
    bar_happiness = lv_bar_create(c_happy);
    lv_obj_set_size(bar_happiness, 96, 8);
    lv_obj_align(bar_happiness, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_bar_set_range(bar_happiness, 0, 100);
    lv_bar_set_value(bar_happiness, 75, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar_happiness, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(bar_happiness, COLOR_GREEN, LV_PART_INDICATOR);

    lv_obj_t *c_shakes = lv_obj_create(stats_row);
    lv_obj_set_size(c_shakes, 94, 52);
    lv_obj_set_style_bg_opa(c_shakes, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(c_shakes, 0, 0);
    lv_obj_set_style_pad_all(c_shakes, 2, 0);
    lv_obj_t *lbl_shk_t = lv_label_create(c_shakes);
    lv_label_set_text(lbl_shk_t, "EAPOL");
    lv_obj_set_style_text_color(lbl_shk_t, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_shk_t, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_shk_t, LV_ALIGN_TOP_MID, 0, 0);
    lbl_shakes_val = lv_label_create(c_shakes);
    lv_label_set_text(lbl_shakes_val, "0");
    lv_obj_set_style_text_color(lbl_shakes_val, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_shakes_val, &lv_font_montserrat_18, 0);
    lv_obj_align(lbl_shakes_val, LV_ALIGN_BOTTOM_MID, 0, -2);

    // 4 Botoes Interativos do Pet (82x48px cada -> cabem perfeitamente em 344px)
    lv_obj_t *btn_row = lv_obj_create(tile);
    lv_obj_set_size(btn_row, 344, 52);
    lv_obj_align(btn_row, LV_ALIGN_TOP_MID, 0, 336);
    lv_obj_set_style_bg_opa(btn_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn_row, 0, 0);
    lv_obj_set_style_pad_all(btn_row, 0, 0);
    lv_obj_set_flex_flow(btn_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *b_care = make_touch_btn(btn_row, "Carinho", 82, 48, lv_color_hex(0x0E2238), COLOR_CYAN,   &lv_font_montserrat_14, btn_pet_care_cb);
    lbl_btn_care = lv_obj_get_child(b_care, 0);
    lv_obj_t *b_feed = make_touch_btn(btn_row, "Nham",    82, 48, lv_color_hex(0x261B06), COLOR_AMBER,  &lv_font_montserrat_14, btn_pet_feed_cb);
    lbl_btn_feed = lv_obj_get_child(b_feed, 0);
    lv_obj_t *b_play = make_touch_btn(btn_row, "Brincar", 82, 48, lv_color_hex(0x0B291C), COLOR_GREEN,  &lv_font_montserrat_14, btn_pet_play_cb);
    lbl_btn_play = lv_obj_get_child(b_play, 0);
    make_touch_btn(btn_row, "Humor", 82, 48, lv_color_hex(0x220D30), COLOR_PURPLE, &lv_font_montserrat_14, btn_pet_face_cb);
}

// ============================================================================
// TILE 1: WI-FI RADAR & SPECTRUM
// ============================================================================
static void create_tile_wifi(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_WIFI " WI-FI SPECTRUM");
    lbl_ti_wifi = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    lbl_wifi_scan_state = lv_label_create(tile);
    lv_label_set_text(lbl_wifi_scan_state, "HOP 1..13");
    lv_obj_set_style_text_color(lbl_wifi_scan_state, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_wifi_scan_state, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wifi_scan_state, LV_ALIGN_TOP_RIGHT, -14, 8);
    lv_obj_set_ext_click_area(lbl_wifi_scan_state, 10);
    lv_obj_add_flag(lbl_wifi_scan_state, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lbl_wifi_scan_state, wifi_toggle_hop_cb, LV_EVENT_CLICKED, NULL);

    radar_box = lv_obj_create(tile);
    lv_obj_set_size(radar_box, 138, 138);
    lv_obj_align(radar_box, LV_ALIGN_TOP_LEFT, 12, 28);
    style_glass_card(radar_box, COLOR_GREEN, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(radar_box, 2, 0);

    lv_obj_t *r1 = lv_obj_create(radar_box);
    lv_obj_set_size(r1, 96, 96);
    lv_obj_center(r1);
    lv_obj_set_style_bg_opa(r1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(r1, COLOR_GREEN, 0);
    lv_obj_set_style_border_width(r1, 1, 0);
    lv_obj_set_style_border_opa(r1, LV_OPA_30, 0);
    lv_obj_set_style_radius(r1, LV_RADIUS_CIRCLE, 0);

    lv_obj_t *r2 = lv_obj_create(radar_box);
    lv_obj_set_size(r2, 48, 48);
    lv_obj_center(r2);
    lv_obj_set_style_bg_opa(r2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(r2, COLOR_GREEN, 0);
    lv_obj_set_style_border_width(r2, 1, 0);
    lv_obj_set_style_border_opa(r2, LV_OPA_40, 0);
    lv_obj_set_style_radius(r2, LV_RADIUS_CIRCLE, 0);

    radar_sweep_line = lv_arc_create(radar_box);
    lv_obj_set_size(radar_sweep_line, 132, 132);
    lv_obj_center(radar_sweep_line);
    lv_arc_set_rotation(radar_sweep_line, 0);
    lv_arc_set_bg_angles(radar_sweep_line, 0, 360);
    lv_arc_set_angles(radar_sweep_line, 0, 40);
    lv_obj_set_style_arc_width(radar_sweep_line, 60, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(radar_sweep_line, COLOR_GREEN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(radar_sweep_line, LV_OPA_30, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(radar_sweep_line, 0, LV_PART_MAIN);
    lv_obj_remove_style(radar_sweep_line, NULL, LV_PART_KNOB);

    radar_blip1 = lv_obj_create(radar_box);
    lv_obj_set_size(radar_blip1, 8, 8);
    lv_obj_set_style_bg_color(radar_blip1, COLOR_GREEN, 0);
    lv_obj_set_style_radius(radar_blip1, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(radar_blip1, LV_ALIGN_CENTER, 22, -16);

    radar_blip2 = lv_obj_create(radar_box);
    lv_obj_set_size(radar_blip2, 8, 8);
    lv_obj_set_style_bg_color(radar_blip2, COLOR_AMBER, 0);
    lv_obj_set_style_radius(radar_blip2, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(radar_blip2, LV_ALIGN_CENTER, -26, 22);

    radar_blip3 = lv_obj_create(radar_box);
    lv_obj_set_size(radar_blip3, 8, 8);
    lv_obj_set_style_bg_color(radar_blip3, COLOR_CYAN, 0);
    lv_obj_set_style_radius(radar_blip3, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(radar_blip3, LV_ALIGN_CENTER, -10, -36);

    lv_obj_t *info_wifi = lv_obj_create(tile);
    theme_follow(info_wifi);
    lv_obj_set_size(info_wifi, 198, 138);
    lv_obj_align(info_wifi, LV_ALIGN_TOP_RIGHT, -12, 28);
    style_glass_card(info_wifi, COLOR_CARD_BORDER, 14, 8);

    lbl_ap_count_big = lv_label_create(info_wifi);
    lv_label_set_text(lbl_ap_count_big, "APs: 0");
    lv_obj_set_style_text_color(lbl_ap_count_big, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_ap_count_big, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ap_count_big, LV_ALIGN_TOP_LEFT, 0, 0);

    lbl_wifi_open = lv_label_create(info_wifi);
    lv_label_set_text(lbl_wifi_open, "Open: 0");
    lv_obj_set_style_text_color(lbl_wifi_open, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_wifi_open, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wifi_open, LV_ALIGN_TOP_RIGHT, 0, 0);

    lbl_wifi_frames = lv_label_create(info_wifi);
    lv_label_set_text(lbl_wifi_frames, "Frames: 0");
    lv_obj_set_style_text_color(lbl_wifi_frames, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_wifi_frames, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wifi_frames, LV_ALIGN_TOP_LEFT, 0, 20);

    lbl_wifi_eapol = lv_label_create(info_wifi);
    lv_label_set_text(lbl_wifi_eapol, "EAPOL: 0");
    lv_obj_set_style_text_color(lbl_wifi_eapol, COLOR_PURPLE, 0);
    lv_obj_set_style_text_font(lbl_wifi_eapol, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wifi_eapol, LV_ALIGN_TOP_LEFT, 0, 40);

    lbl_wifi_espnow = lv_label_create(info_wifi);
    lv_label_set_text(lbl_wifi_espnow, "ESP-NOW: 0");
    lv_obj_set_style_text_color(lbl_wifi_espnow, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_wifi_espnow, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wifi_espnow, LV_ALIGN_TOP_LEFT, 0, 60);

    for (int ch = 0; ch < 13; ch++) {
        spec_bars[ch] = lv_bar_create(info_wifi);
        lv_obj_set_size(spec_bars[ch], 10, 36);
        lv_obj_set_pos(spec_bars[ch], ch * 14, 82);
        lv_bar_set_range(spec_bars[ch], 0, 10);
        lv_bar_set_value(spec_bars[ch], 1, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(spec_bars[ch], COLOR_DARK_GREY, 0);
        lv_obj_set_style_bg_color(spec_bars[ch], COLOR_CYAN, LV_PART_INDICATOR);
        lv_obj_set_style_radius(spec_bars[ch], 2, 0);
    }

    lv_obj_t *ap_list = lv_obj_create(tile);
    theme_follow(ap_list);
    lv_obj_set_size(ap_list, 344, 134);
    lv_obj_align(ap_list, LV_ALIGN_TOP_MID, 0, 174);
    style_glass_card(ap_list, COLOR_CARD_BORDER, 14, 8);

    lv_obj_t *lbl_list_hdr = lv_label_create(ap_list);
    lv_label_set_text(lbl_list_hdr, "REDES NO AR (Toque p/ Inspecionar & Fixar CH)");
    lv_obj_set_style_text_color(lbl_list_hdr, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_list_hdr, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_list_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    for (int i = 0; i < 4; i++) {
        lbl_ap_rows[i] = lv_label_create(ap_list);
        lv_label_set_text(lbl_ap_rows[i], "-");
        lv_obj_set_width(lbl_ap_rows[i], 326);
        lv_obj_set_ext_click_area(lbl_ap_rows[i], 6);
        lv_obj_set_style_text_color(lbl_ap_rows[i], COLOR_WHITE, 0);
        lv_obj_set_style_text_font(lbl_ap_rows[i], &lv_font_montserrat_12, 0);
        lv_obj_align(lbl_ap_rows[i], LV_ALIGN_TOP_LEFT, 0, 22 + i * 24);
        lv_obj_add_flag(lbl_ap_rows[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(lbl_ap_rows[i], wifi_row_inspect_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    lv_obj_t *wifi_btn_row = lv_obj_create(tile);
    lv_obj_set_size(wifi_btn_row, 344, 52);
    lv_obj_align(wifi_btn_row, LV_ALIGN_TOP_MID, 0, 316);
    lv_obj_set_style_bg_opa(wifi_btn_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(wifi_btn_row, 0, 0);
    lv_obj_set_style_pad_all(wifi_btn_row, 0, 0);
    lv_obj_set_flex_flow(wifi_btn_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(wifi_btn_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    make_touch_btn(wifi_btn_row, LV_SYMBOL_REFRESH " Nova Captura", 166, 48,
                   lv_color_hex(0x092617), COLOR_GREEN, &lv_font_montserrat_14, btn_wifi_rescan_cb);

    lv_obj_t *btn_wifi_sniff = make_touch_btn(wifi_btn_row, "Sniffer: ON", 166, 48,
                                              lv_color_hex(0x0E1F33), COLOR_CYAN, &lv_font_montserrat_14, btn_wifi_sniff_cb);
    lbl_sniff_state = lv_obj_get_child(btn_wifi_sniff, 0);
}

// ============================================================================
// TILE 2: BLE SONAR & INTERACTIVE FOXHUNT
// ============================================================================
static void create_tile_ble(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_BLUETOOTH " BLE SONAR & FOXHUNT");
    lbl_ti_ble = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    lv_obj_t *sonar_box = lv_obj_create(tile);
    theme_follow(sonar_box);
    lv_obj_set_size(sonar_box, 146, 138);
    lv_obj_align(sonar_box, LV_ALIGN_TOP_LEFT, 12, 28);
    style_glass_card(sonar_box, COLOR_CYAN, 20, 0);

    sonar_ring1 = lv_obj_create(sonar_box);
    lv_obj_set_size(sonar_ring1, 34, 34);
    lv_obj_center(sonar_ring1);
    lv_obj_set_style_bg_opa(sonar_ring1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(sonar_ring1, COLOR_CYAN, 0);
    lv_obj_set_style_border_width(sonar_ring1, 2, 0);
    lv_obj_set_style_radius(sonar_ring1, LV_RADIUS_CIRCLE, 0);

    sonar_ring2 = lv_obj_create(sonar_box);
    lv_obj_set_size(sonar_ring2, 68, 68);
    lv_obj_center(sonar_ring2);
    lv_obj_set_style_bg_opa(sonar_ring2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(sonar_ring2, COLOR_PURPLE, 0);
    lv_obj_set_style_border_width(sonar_ring2, 2, 0);
    lv_obj_set_style_radius(sonar_ring2, LV_RADIUS_CIRCLE, 0);

    lv_obj_t *bt_icon = lv_label_create(sonar_box);
    lv_label_set_text(bt_icon, LV_SYMBOL_BLUETOOTH);
    lv_obj_set_style_text_color(bt_icon, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(bt_icon, &lv_font_montserrat_24, 0);
    lv_obj_center(bt_icon);

    lv_obj_t *info_ble = lv_obj_create(tile);
    theme_follow(info_ble);
    lv_obj_set_size(info_ble, 188, 138);
    lv_obj_align(info_ble, LV_ALIGN_TOP_RIGHT, -12, 28);
    style_glass_card(info_ble, COLOR_CARD_BORDER, 14, 8);

    lbl_ble_total = lv_label_create(info_ble);
    lv_label_set_text(lbl_ble_total, "Total BLE: 0");
    lv_obj_set_style_text_color(lbl_ble_total, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_ble_total, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ble_total, LV_ALIGN_TOP_LEFT, 0, 0);

    lbl_ble_apple = lv_label_create(info_ble);
    lv_label_set_text(lbl_ble_apple, "Apple/FindMy: 0");
    lv_obj_set_style_text_color(lbl_ble_apple, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_ble_apple, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ble_apple, LV_ALIGN_TOP_LEFT, 0, 24);

    lbl_ble_flipper = lv_label_create(info_ble);
    lv_label_set_text(lbl_ble_flipper, "Flipper Zero: 0");
    lv_obj_set_style_text_color(lbl_ble_flipper, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_ble_flipper, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ble_flipper, LV_ALIGN_TOP_LEFT, 0, 48);

    lbl_ble_tags = lv_label_create(info_ble);
    lv_label_set_text(lbl_ble_tags, "Trackers/Tile: 0");
    lv_obj_set_style_text_color(lbl_ble_tags, COLOR_PURPLE, 0);
    lv_obj_set_style_text_font(lbl_ble_tags, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ble_tags, LV_ALIGN_TOP_LEFT, 0, 72);

    lbl_ble_hid = lv_label_create(info_ble);
    lv_label_set_text(lbl_ble_hid, "HID / Keyb: 0");
    lv_obj_set_style_text_color(lbl_ble_hid, COLOR_RED, 0);
    lv_obj_set_style_text_font(lbl_ble_hid, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ble_hid, LV_ALIGN_TOP_LEFT, 0, 96);

    lv_obj_t *fox_box = lv_obj_create(tile);
    theme_follow(fox_box);
    lv_obj_set_size(fox_box, 344, 62);
    lv_obj_align(fox_box, LV_ALIGN_TOP_MID, 0, 172);
    style_glass_card(fox_box, COLOR_CARD_BORDER, 14, 6);

    lv_obj_t *lbl_fox = lv_label_create(fox_box);
    lv_label_set_text(lbl_fox, "FOXHUNT RADAR:\n(Toque num alvo abaixo)");
    lv_obj_set_style_text_color(lbl_fox, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_fox, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_fox, LV_ALIGN_LEFT_MID, 4, 0);

    arc_foxhunt = lv_arc_create(fox_box);
    lv_obj_set_size(arc_foxhunt, 48, 48);
    lv_obj_align(arc_foxhunt, LV_ALIGN_RIGHT_MID, -88, 0);
    lv_arc_set_range(arc_foxhunt, 0, 100);
    lv_arc_set_value(arc_foxhunt, 0);
    lv_obj_set_style_arc_color(arc_foxhunt, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_foxhunt, COLOR_DARK_GREY, LV_PART_MAIN);
    lv_obj_remove_style(arc_foxhunt, NULL, LV_PART_KNOB);

    lbl_foxhunt_rssi = lv_label_create(fox_box);
    lv_label_set_text(lbl_foxhunt_rssi, "inativo");
    lv_obj_set_style_text_color(lbl_foxhunt_rssi, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_foxhunt_rssi, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_foxhunt_rssi, LV_ALIGN_RIGHT_MID, -6, 0);

    // Lista Interativa de Dispositivos BLE (linhas grandes c/ ext_click_area p/ dedo!)
    lv_obj_t *ble_list = lv_obj_create(tile);
    theme_follow(ble_list);
    lv_obj_set_size(ble_list, 344, 106);
    lv_obj_align(ble_list, LV_ALIGN_TOP_MID, 0, 238);
    style_glass_card(ble_list, COLOR_CARD_BORDER, 14, 6);

    lv_obj_t *lbl_ble_hdr = lv_label_create(ble_list);
    lv_label_set_text(lbl_ble_hdr, "DISPOSITIVOS BLE (Toque p/ GATT & Foxhunt)");
    lv_obj_set_style_text_color(lbl_ble_hdr, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_ble_hdr, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ble_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    for (int i = 0; i < 3; i++) {
        lbl_ble_rows[i] = lv_label_create(ble_list);
        lv_label_set_text(lbl_ble_rows[i], "-");
        lv_obj_set_width(lbl_ble_rows[i], 326);
        lv_obj_set_ext_click_area(lbl_ble_rows[i], 6);
        lv_obj_set_style_text_color(lbl_ble_rows[i], COLOR_CYAN, 0);
        lv_obj_set_style_text_font(lbl_ble_rows[i], &lv_font_montserrat_12, 0);
        lv_obj_align(lbl_ble_rows[i], LV_ALIGN_TOP_LEFT, 0, 22 + i * 25);
        lv_obj_add_flag(lbl_ble_rows[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(lbl_ble_rows[i], ble_row_foxhunt_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }

    lv_obj_t *ble_btn_row = lv_obj_create(tile);
    lv_obj_set_size(ble_btn_row, 344, 48);
    lv_obj_align(ble_btn_row, LV_ALIGN_TOP_MID, 0, 348);
    lv_obj_set_style_bg_opa(ble_btn_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(ble_btn_row, 0, 0);
    lv_obj_set_style_pad_all(ble_btn_row, 0, 0);
    lv_obj_set_flex_flow(ble_btn_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(ble_btn_row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    make_touch_btn(ble_btn_row, LV_SYMBOL_BLUETOOTH " Scan BLE", 166, 44,
                   lv_color_hex(0x0A2430), COLOR_CYAN, &lv_font_montserrat_14, btn_ble_scan_cb);
    make_touch_btn(ble_btn_row, LV_SYMBOL_TRASH " Limpar", 166, 44,
                   lv_color_hex(0x241015), COLOR_RED, &lv_font_montserrat_14, btn_ble_clear_cb);
}

// ============================================================================
// TILE 3: LABORATORIO RED & AUDITORIA
// ============================================================================
static void create_tile_red(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_WARNING " LABORATORIO & AUDITORIA");
    lbl_ti_red = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_RED, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    card_arm_status = lv_obj_create(tile);
    lv_obj_set_size(card_arm_status, 344, 68);
    lv_obj_align(card_arm_status, LV_ALIGN_TOP_MID, 0, 32);
    style_glass_card(card_arm_status, COLOR_RED, 16, 8);
    lv_obj_set_style_border_width(card_arm_status, 2, 0);
    lv_obj_add_flag(card_arm_status, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(card_arm_status, btn_arm_check_cb, LV_EVENT_CLICKED, NULL);

    lbl_arm_title = lv_label_create(card_arm_status);
    lv_label_set_text(lbl_arm_title, "GATE: MODO BLUE (Seguro)");
    lv_obj_set_style_text_color(lbl_arm_title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_arm_title, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_arm_title, LV_ALIGN_TOP_LEFT, 0, 0);

    lbl_arm_subtitle = lv_label_create(card_arm_status);
    lv_label_set_text(lbl_arm_subtitle, "Toque p/ recarregar allowlist e checar ARM");
    lv_obj_set_style_text_color(lbl_arm_subtitle, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_arm_subtitle, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_arm_subtitle, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *grid_box = lv_obj_create(tile);
    lv_obj_set_size(grid_box, 344, 214);
    lv_obj_align(grid_box, LV_ALIGN_TOP_MID, 0, 108);
    lv_obj_set_style_bg_opa(grid_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid_box, 0, 0);
    lv_obj_set_style_pad_all(grid_box, 0, 0);
    lv_obj_set_flex_flow(grid_box, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid_box, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START);

    btn_portal_state = lv_button_create(grid_box);
    lv_obj_set_size(btn_portal_state, 166, 100);
    style_glass_card(btn_portal_state, COLOR_RED, 16, 10);
    lv_obj_add_event_cb(btn_portal_state, btn_portal_toggle_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp1 = lv_label_create(btn_portal_state);
    lv_label_set_text(lp1, LV_SYMBOL_WIFI " Portal Lab\nSoftAP");
    lv_obj_set_style_text_color(lp1, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lp1, &lv_font_montserrat_14, 0);
    lv_obj_align(lp1, LV_ALIGN_TOP_LEFT, 0, 0);
    lbl_portal_state = lv_label_create(btn_portal_state);
    lv_label_set_text(lbl_portal_state, "PARADO");
    lv_obj_set_style_text_color(lbl_portal_state, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_portal_state, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_portal_state, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *b_espnow = lv_button_create(grid_box);
    lv_obj_set_size(b_espnow, 166, 100);
    style_glass_card(b_espnow, COLOR_AMBER, 16, 10);
    lv_obj_add_event_cb(b_espnow, btn_espnow_report_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp2 = lv_label_create(b_espnow);
    lv_label_set_text(lp2, LV_SYMBOL_SAVE " ESP-NOW\nExportar .MD");
    lv_obj_set_style_text_color(lp2, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lp2, &lv_font_montserrat_14, 0);
    lv_obj_align(lp2, LV_ALIGN_TOP_LEFT, 0, 0);
    lbl_espnow_info = lv_label_create(b_espnow);
    lv_label_set_text(lbl_espnow_info, "0 peers");
    lv_obj_set_style_text_color(lbl_espnow_info, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_espnow_info, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_espnow_info, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *b_deauth = lv_button_create(grid_box);
    lv_obj_set_size(b_deauth, 166, 100);
    style_glass_card(b_deauth, COLOR_RED, 16, 10);
    lv_obj_add_event_cb(b_deauth, btn_deauth_toggle_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp3 = lv_label_create(b_deauth);
    lv_label_set_text(lp3, LV_SYMBOL_CHARGE " Deauth Lab\n(Allowlist)");
    lv_obj_set_style_text_color(lp3, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lp3, &lv_font_montserrat_14, 0);
    lv_obj_align(lp3, LV_ALIGN_TOP_LEFT, 0, 0);
    lbl_deauth_state = lv_label_create(b_deauth);
    lv_label_set_text(lbl_deauth_state, "PARADO");
    lv_obj_set_style_text_color(lbl_deauth_state, COLOR_RED, 0);
    lv_obj_set_style_text_font(lbl_deauth_state, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_deauth_state, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *b_wps = lv_button_create(grid_box);
    lv_obj_set_size(b_wps, 166, 100);
    style_glass_card(b_wps, COLOR_PURPLE, 16, 10);
    lv_obj_add_event_cb(b_wps, btn_wps_report_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *lp4 = lv_label_create(b_wps);
    lv_label_set_text(lp4, LV_SYMBOL_FILE " WPS Audit\nExportar .MD");
    lv_obj_set_style_text_color(lp4, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lp4, &lv_font_montserrat_14, 0);
    lv_obj_align(lp4, LV_ALIGN_TOP_LEFT, 0, 0);
    lbl_wps_info = lv_label_create(b_wps);
    lv_label_set_text(lbl_wps_info, "0 ON / 0 LOCK");
    lv_obj_set_style_text_color(lbl_wps_info, COLOR_PURPLE, 0);
    lv_obj_set_style_text_font(lbl_wps_info, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wps_info, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    lv_obj_t *lbl_warn = lv_label_create(tile);
    lv_label_set_text(lbl_warn, "Gate Hardware: GPIO17 + /allowlist/bssid.txt");
    lv_obj_set_style_text_color(lbl_warn, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_warn, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_warn, LV_ALIGN_BOTTOM_MID, 0, -14);
}

// ============================================================================
// TILE 4: MONITOR DE CAPTURA PCAP & STORAGE
// ============================================================================
static void create_tile_capture(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_SD_CARD " TELEMETRIA PCAP & SD");
    lbl_ti_cap = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    lv_obj_t *trophy_box = lv_obj_create(tile);
    lv_obj_set_size(trophy_box, 344, 72);
    lv_obj_align(trophy_box, LV_ALIGN_TOP_MID, 0, 32);
    style_glass_card(trophy_box, COLOR_AMBER, 14, 8);
    lv_obj_set_style_border_width(trophy_box, 2, 0);

    lbl_handshakes_big = lv_label_create(trophy_box);
    lv_label_set_text(lbl_handshakes_big, "0 HANDSHAKES");
    lv_obj_set_style_text_color(lbl_handshakes_big, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_handshakes_big, &lv_font_montserrat_20, 0);
    lv_obj_align(lbl_handshakes_big, LV_ALIGN_TOP_LEFT, 2, 0);

    lv_obj_t *lbl_shk_sub = lv_label_create(trophy_box);
    lv_label_set_text(lbl_shk_sub, "Pacotes EAPOL 802.1X persistidos em /capturas/");
    lv_obj_set_style_text_color(lbl_shk_sub, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_shk_sub, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_shk_sub, LV_ALIGN_BOTTOM_LEFT, 2, 0);

    lv_obj_t *sd_box = lv_obj_create(tile);
    lv_obj_set_size(sd_box, 344, 62);
    lv_obj_align(sd_box, LV_ALIGN_TOP_MID, 0, 112);
    style_glass_card(sd_box, COLOR_CARD_BORDER, 14, 8);

    lbl_sd_space = lv_label_create(sd_box);
    lv_label_set_text(lbl_sd_space, "Cartao SD: Verificando...");
    lv_obj_set_style_text_color(lbl_sd_space, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_sd_space, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_sd_space, LV_ALIGN_TOP_LEFT, 0, 0);

    bar_sd_space = lv_bar_create(sd_box);
    lv_obj_set_size(bar_sd_space, 326, 8);
    lv_obj_align(bar_sd_space, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_bar_set_range(bar_sd_space, 0, 100);
    lv_bar_set_value(bar_sd_space, 0, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar_sd_space, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(bar_sd_space, COLOR_GREEN, LV_PART_INDICATOR);

    lv_obj_t *term_box = lv_obj_create(tile);
    lv_obj_set_size(term_box, 344, 150);
    lv_obj_align(term_box, LV_ALIGN_TOP_MID, 0, 182);
    style_glass_card(term_box, COLOR_CARD_BORDER, 14, 10);

    lbl_pcap_console = lv_label_create(term_box);
    lv_label_set_text(lbl_pcap_console, "[+] Inicializando console PCAP...");
    lv_obj_set_style_text_color(lbl_pcap_console, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_pcap_console, &lv_font_montserrat_12, 0);

    lv_obj_t *btn_new = make_touch_btn(tile, LV_SYMBOL_PLUS " Novo PCAP", 166, 46,
                                       COLOR_DARK_GREY, COLOR_GREEN, &lv_font_montserrat_14, btn_wifi_rescan_cb);
    lv_obj_align(btn_new, LV_ALIGN_TOP_LEFT, 12, 340);

    lv_obj_t *btn_up = make_touch_btn(tile, LV_SYMBOL_UPLOAD " Upload Cloud", 166, 46,
                                      COLOR_DARK_GREY, COLOR_AMBER, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        AudioHandler::beep(2100, 30);
        OnlineCrack::uploadAll();
        PwnUI::showToast("Sincronizando PCAPs com servidor...");
    });
    lv_obj_align(btn_up, LV_ALIGN_TOP_RIGHT, -12, 340);
}

// ============================================================================
// TILE 5: HARDWARE HUD, PMU & QMI8658 ARTIFICIAL HORIZON
// ============================================================================
static void create_tile_hardware(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_CHARGE " HARDWARE, PMU & IMU");
    lbl_ti_hw = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    lv_obj_t *arcs_row = lv_obj_create(tile);
    lv_obj_set_size(arcs_row, 344, 92);
    lv_obj_align(arcs_row, LV_ALIGN_TOP_MID, 0, 30);
    style_glass_card(arcs_row, COLOR_CARD_BORDER, 14, 2);
    lv_obj_set_flex_flow(arcs_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(arcs_row, LV_FLEX_ALIGN_SPACE_AROUND, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *b1 = lv_obj_create(arcs_row);
    lv_obj_set_size(b1, 86, 86);
    lv_obj_set_style_bg_opa(b1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(b1, 0, 0);
    arc_battery = lv_arc_create(b1);
    lv_obj_set_size(arc_battery, 78, 78);
    lv_obj_center(arc_battery);
    lv_arc_set_range(arc_battery, 0, 100);
    lv_arc_set_value(arc_battery, 85);
    lv_obj_set_style_arc_color(arc_battery, COLOR_GREEN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_battery, COLOR_DARK_GREY, LV_PART_MAIN);
    lv_obj_remove_style(arc_battery, NULL, LV_PART_KNOB);
    lbl_arc_battery = lv_label_create(b1);
    lv_label_set_text(lbl_arc_battery, "85%");
    lv_obj_set_style_text_color(lbl_arc_battery, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_arc_battery, &lv_font_montserrat_14, 0);
    lv_obj_center(lbl_arc_battery);

    lv_obj_t *b2 = lv_obj_create(arcs_row);
    lv_obj_set_size(b2, 86, 86);
    lv_obj_set_style_bg_opa(b2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(b2, 0, 0);
    arc_temp = lv_arc_create(b2);
    lv_obj_set_size(arc_temp, 78, 78);
    lv_obj_center(arc_temp);
    lv_arc_set_range(arc_temp, 20, 85);
    lv_arc_set_value(arc_temp, 36);
    lv_obj_set_style_arc_color(arc_temp, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_temp, COLOR_DARK_GREY, LV_PART_MAIN);
    lv_obj_remove_style(arc_temp, NULL, LV_PART_KNOB);
    lbl_arc_temp = lv_label_create(b2);
    lv_label_set_text(lbl_arc_temp, "36C");
    lv_obj_set_style_text_color(lbl_arc_temp, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_arc_temp, &lv_font_montserrat_14, 0);
    lv_obj_center(lbl_arc_temp);

    lv_obj_t *b3 = lv_obj_create(arcs_row);
    lv_obj_set_size(b3, 86, 86);
    lv_obj_set_style_bg_opa(b3, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(b3, 0, 0);
    arc_ram = lv_arc_create(b3);
    lv_obj_set_size(arc_ram, 78, 78);
    lv_obj_center(arc_ram);
    lv_arc_set_range(arc_ram, 0, 100);
    lv_arc_set_value(arc_ram, 45);
    lv_obj_set_style_arc_color(arc_ram, COLOR_PURPLE, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_ram, COLOR_DARK_GREY, LV_PART_MAIN);
    lv_obj_remove_style(arc_ram, NULL, LV_PART_KNOB);
    lbl_arc_ram = lv_label_create(b3);
    lv_label_set_text(lbl_arc_ram, "RAM");
    lv_obj_set_style_text_color(lbl_arc_ram, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_arc_ram, &lv_font_montserrat_14, 0);
    lv_obj_center(lbl_arc_ram);

    horizon_box = lv_obj_create(tile);
    theme_follow(horizon_box);
    lv_obj_set_size(horizon_box, 344, 146);
    lv_obj_align(horizon_box, LV_ALIGN_TOP_MID, 0, 128);
    style_glass_card(horizon_box, COLOR_CYAN, 14, 6);

    lv_obj_t *lbl_hz = lv_label_create(horizon_box);
    lv_label_set_text(lbl_hz, "QMI8658 6-AXIS GYRO HORIZON");
    lv_obj_set_style_text_color(lbl_hz, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_hz, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_hz, LV_ALIGN_TOP_MID, 0, 0);

    lv_obj_t *hz_ring_outer = lv_obj_create(horizon_box);
    lv_obj_set_size(hz_ring_outer, 88, 88);
    lv_obj_align(hz_ring_outer, LV_ALIGN_CENTER, 0, -2);
    lv_obj_set_style_bg_opa(hz_ring_outer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(hz_ring_outer, COLOR_CYAN, 0);
    lv_obj_set_style_border_opa(hz_ring_outer, LV_OPA_30, 0);
    lv_obj_set_style_border_width(hz_ring_outer, 1, 0);
    lv_obj_set_style_radius(hz_ring_outer, LV_RADIUS_CIRCLE, 0);

    lv_obj_t *hz_ring = lv_obj_create(horizon_box);
    lv_obj_set_size(hz_ring, 52, 52);
    lv_obj_align(hz_ring, LV_ALIGN_CENTER, 0, -2);
    lv_obj_set_style_bg_opa(hz_ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(hz_ring, COLOR_CYAN, 0);
    lv_obj_set_style_border_width(hz_ring, 1, 0);
    lv_obj_set_style_radius(hz_ring, LV_RADIUS_CIRCLE, 0);

    horizon_bubble = lv_obj_create(horizon_box);
    lv_obj_set_size(horizon_bubble, 16, 16);
    lv_obj_set_style_bg_color(horizon_bubble, COLOR_AMBER, 0);
    lv_obj_set_style_shadow_color(horizon_bubble, COLOR_AMBER, 0);
    lv_obj_set_style_shadow_width(horizon_bubble, 10, 0);
    lv_obj_set_style_border_width(horizon_bubble, 0, 0);
    lv_obj_set_style_radius(horizon_bubble, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(horizon_bubble, LV_ALIGN_CENTER, 0, -2);

    lbl_imu_angles = lv_label_create(horizon_box);
    lv_label_set_text(lbl_imu_angles, "PITCH: +0°   ROLL: +0°");
    lv_obj_set_style_text_color(lbl_imu_angles, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_imu_angles, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_imu_angles, LV_ALIGN_BOTTOM_MID, 0, 0);

    lv_obj_t *pmu_box = lv_obj_create(tile);
    theme_follow(pmu_box);
    lv_obj_set_size(pmu_box, 344, 102);
    lv_obj_align(pmu_box, LV_ALIGN_TOP_MID, 0, 280);
    style_glass_card(pmu_box, COLOR_CARD_BORDER, 14, 8);

    lv_obj_t *lbl_pmu_hdr = lv_label_create(pmu_box);
    lv_label_set_text(lbl_pmu_hdr, "AXP2101 PMU & ESP32-S3 CLOCK");
    lv_obj_set_style_text_color(lbl_pmu_hdr, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_pmu_hdr, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_pmu_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    lbl_pmu_info = lv_label_create(pmu_box);
    lv_label_set_text(lbl_pmu_info, "-- V • --");
    lv_obj_set_style_text_color(lbl_pmu_info, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_pmu_info, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_pmu_info, LV_ALIGN_TOP_LEFT, 0, 20);

    lv_obj_t *btn_cpu = make_touch_btn(pmu_box, "CPU: 240 MHz (TURBO MAX)", 324, 38,
                                       COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e;
        s_cpu_mode = (s_cpu_mode + 1) % 3;
        PwnPower::setPerformanceMode(s_cpu_mode);
        update_cpu_pills(s_cpu_mode);
        AudioHandler::beep(1800 + s_cpu_mode * 300, 30);
        static const char *kModes[3] = {
            "CPU: 80 MHz (ECO BATTERY)",
            "CPU: 160 MHz (BALANCED)",
            "CPU: 240 MHz (TURBO MAX)"
        };
        if (lbl_cpu_mode) lv_label_set_text(lbl_cpu_mode, kModes[s_cpu_mode]);
        PwnUI::showToast(kModes[s_cpu_mode]);
    });
    lv_obj_align(btn_cpu, LV_ALIGN_BOTTOM_MID, 0, 0);
    lbl_cpu_mode = lv_obj_get_child(btn_cpu, 0);
}

// ============================================================================
// TILE 6: HYPER SMARTWATCH WATCHFACE (Chrono Dual-Ring + 48pt Digits)
// ============================================================================
static void btn_watchface_tap_cb(lv_event_t *e) {
    (void)e;
    watchface_style = ((int)current_ui_theme + 1) % 4;
    PwnUI::setTheme((UITheme)watchface_style);
    PwnUI::saveThemeToConfig();
    ConfigManager::getInstance()->save();
    AudioHandler::beep(2200, 25);
    PwnUI::showToast("Tema da Watchface alterado!");
}

static void create_tile_clock(lv_obj_t *tile) {
    lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tile, btn_watchface_tap_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *top_box = lv_obj_create(tile);
    lv_obj_set_size(top_box, 344, 28);
    lv_obj_align(top_box, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_set_style_bg_opa(top_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(top_box, 0, 0);
    lv_obj_set_style_pad_all(top_box, 0, 0);
    lv_obj_clear_flag(top_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(top_box, LV_OBJ_FLAG_SCROLLABLE);

    lbl_clock_theme_badge = lv_label_create(top_box);
    lv_label_set_text(lbl_clock_theme_badge, "CHRONO :: CYBER");
    lv_obj_set_style_text_color(lbl_clock_theme_badge, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_clock_theme_badge, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_clock_theme_badge, LV_ALIGN_LEFT_MID, 0, 0);

    lv_obj_t *lbl_tap_hint = lv_label_create(top_box);
    lv_label_set_text(lbl_tap_hint, "TOQUE P/ TEMA");
    lv_obj_set_style_text_color(lbl_tap_hint, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_tap_hint, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_tap_hint, LV_ALIGN_RIGHT_MID, 0, 0);

    arc_clock_sec = lv_arc_create(tile);
    lv_obj_set_size(arc_clock_sec, 250, 250);
    lv_obj_align(arc_clock_sec, LV_ALIGN_CENTER, 0, -28);
    lv_arc_set_rotation(arc_clock_sec, 270);
    lv_arc_set_bg_angles(arc_clock_sec, 0, 360);
    lv_arc_set_angles(arc_clock_sec, 0, 180);
    lv_obj_set_style_arc_width(arc_clock_sec, 8, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_clock_sec, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_clock_sec, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc_clock_sec, COLOR_DARK_GREY, LV_PART_MAIN);
    lv_obj_remove_style(arc_clock_sec, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(arc_clock_sec, LV_OBJ_FLAG_CLICKABLE);

    arc_clock_bat = lv_arc_create(tile);
    lv_obj_set_size(arc_clock_bat, 222, 222);
    lv_obj_align(arc_clock_bat, LV_ALIGN_CENTER, 0, -28);
    lv_arc_set_rotation(arc_clock_bat, 270);
    lv_arc_set_bg_angles(arc_clock_bat, 0, 360);
    lv_arc_set_range(arc_clock_bat, 0, 100);
    lv_arc_set_value(arc_clock_bat, 85);
    lv_obj_set_style_arc_width(arc_clock_bat, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc_clock_bat, COLOR_GREEN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc_clock_bat, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc_clock_bat, lv_color_hex(0x0B1220), LV_PART_MAIN);
    lv_obj_remove_style(arc_clock_bat, NULL, LV_PART_KNOB);
    lv_obj_clear_flag(arc_clock_bat, LV_OBJ_FLAG_CLICKABLE);

    lbl_clock_date = lv_label_create(tile);
    lv_label_set_text(lbl_clock_date, PwnRTC::getDateString().c_str());
    lv_obj_set_style_text_color(lbl_clock_date, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_clock_date, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_clock_date, LV_ALIGN_CENTER, 0, -78);

    lbl_clock_time = lv_label_create(tile);
    lv_label_set_text(lbl_clock_time, "12:00");
    lv_obj_set_style_text_color(lbl_clock_time, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_clock_time, &lv_font_montserrat_48, 0);
    lv_obj_align(lbl_clock_time, LV_ALIGN_CENTER, 0, -32);

    lbl_clock_sec_pill = lv_label_create(tile);
    lv_label_set_text(lbl_clock_sec_pill, ":00 • 240MHz");
    lv_obj_set_style_text_color(lbl_clock_sec_pill, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_clock_sec_pill, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_clock_sec_pill, LV_ALIGN_CENTER, 0, 12);

    lbl_wf_comp_bat = lv_label_create(tile);
    lv_label_set_text(lbl_wf_comp_bat, "BAT 100%");
    lv_obj_set_style_text_color(lbl_wf_comp_bat, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_wf_comp_bat, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wf_comp_bat, LV_ALIGN_CENTER, 0, 34);

    lbl_wf_comp_rf = lv_label_create(tile);
    lv_label_set_text(lbl_wf_comp_rf, "AP:0  BLE:0  EAPOL:0");
    lv_obj_set_style_text_color(lbl_wf_comp_rf, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_wf_comp_rf, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_wf_comp_rf, LV_ALIGN_CENTER, 0, 52);

    // Card inferior clicavel p/ abrir Ajustes do Relogio!
    lv_obj_t *stat_card = lv_obj_create(tile);
    theme_follow(stat_card);
    lv_obj_set_size(stat_card, 344, 58);
    lv_obj_align(stat_card, LV_ALIGN_BOTTOM_MID, 0, -16);
    style_glass_card(stat_card, COLOR_CARD_BORDER, 16, 6);
    lv_obj_add_flag(stat_card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(stat_card, [](lv_event_t *e) {
        (void)e;
        AudioHandler::beep(2300, 25);
        PwnUI::setTile(7); // Vai direto p/ Configuracoes do Relogio!
    }, LV_EVENT_CLICKED, NULL);

    lbl_clock_pet_badge = lv_label_create(stat_card);
    lv_label_set_text(lbl_clock_pet_badge, "LELE: ( ^ _ ^ ) • Toque p/ Ajustes do Relogio");
    lv_obj_set_style_text_color(lbl_clock_pet_badge, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_clock_pet_badge, &lv_font_montserrat_12, 0);
    lv_obj_center(lbl_clock_pet_badge);
}

// ============================================================================
// TILE 7: CONFIGURACOES DO RELOGIO (Scroll Vertical, Botoes Grandes p/ Dedo!)
// ============================================================================
static void create_tile_settings(lv_obj_t *tile) {
    // Habilita scroll vertical suave no tile de configuracoes para cards amplos e tateis!
    lv_obj_add_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(tile, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(tile, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_set_style_pad_hor(tile, 12, 0);
    lv_obj_set_style_pad_top(tile, 8, 0);
    lv_obj_set_style_pad_bottom(tile, 28, 0);
    lv_obj_set_style_pad_row(tile, 10, 0);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Header
    lv_obj_t *hdr_row = lv_obj_create(tile);
    lv_obj_set_size(hdr_row, 344, 28);
    lv_obj_set_style_bg_opa(hdr_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(hdr_row, 0, 0);
    lv_obj_set_style_pad_all(hdr_row, 0, 0);
    lv_obj_clear_flag(hdr_row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(hdr_row);
    lv_label_set_text(title, LV_SYMBOL_SETTINGS " CONFIGURACOES DO RELOGIO");
    lbl_ti_cfg = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 2, 0);

    // ------------------------------------------------------------------------
    // CARD 1: BRILHO AMOLED (Botoes Grandes - / + e Slider Largo)
    // ------------------------------------------------------------------------
    lv_obj_t *bright_box = lv_obj_create(tile);
    theme_follow(bright_box);
    lv_obj_set_size(bright_box, 344, 96);
    style_glass_card(bright_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_b_title = lv_label_create(bright_box);
    lv_label_set_text(lbl_b_title, LV_SYMBOL_EYE_OPEN "  BRILHO DA TELA AMOLED");
    lv_obj_set_style_text_color(lbl_b_title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_b_title, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_b_title, LV_ALIGN_TOP_LEFT, 0, 0);

    int init_br = constrain(ConfigManager::getInstance()->getInt("disp_brightness", 200), 15, 255);
    char bbuf[16];
    snprintf(bbuf, sizeof(bbuf), "%d%%", (init_br * 100) / 255);
    lbl_brightness_val = lv_label_create(bright_box);
    lv_label_set_text(lbl_brightness_val, bbuf);
    lv_obj_set_style_text_color(lbl_brightness_val, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_brightness_val, &lv_font_montserrat_16, 0);
    lv_obj_align(lbl_brightness_val, LV_ALIGN_TOP_RIGHT, 0, 0);

    lv_obj_t *btn_br_m = make_touch_btn(bright_box, LV_SYMBOL_MINUS, 54, 44,
                                        COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_16, [](lv_event_t *e) {
        (void)e;
        int cur = slider_brightness ? (int)lv_slider_get_value(slider_brightness) : 200;
        apply_brightness_val(cur - 25);
        AudioHandler::beep(1800, 20);
    });
    lv_obj_align(btn_br_m, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    slider_brightness = lv_slider_create(bright_box);
    lv_obj_set_size(slider_brightness, 196, 18);
    lv_obj_set_ext_click_area(slider_brightness, 14);
    lv_obj_align(slider_brightness, LV_ALIGN_BOTTOM_MID, 0, -13);
    lv_slider_set_range(slider_brightness, 15, 255);
    lv_slider_set_value(slider_brightness, init_br, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(slider_brightness, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(slider_brightness, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider_brightness, COLOR_WHITE, LV_PART_KNOB);
    lv_obj_add_event_cb(slider_brightness, slider_brightness_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *btn_br_p = make_touch_btn(bright_box, LV_SYMBOL_PLUS, 54, 44,
                                        COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_16, [](lv_event_t *e) {
        (void)e;
        int cur = slider_brightness ? (int)lv_slider_get_value(slider_brightness) : 200;
        apply_brightness_val(cur + 25);
        AudioHandler::beep(2200, 20);
    });
    lv_obj_align(btn_br_p, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    // ------------------------------------------------------------------------
    // CARD 2: TIMEOUT DE TELA (4 Botoes Grandes 15s / 30s / 60s / 120s)
    // ------------------------------------------------------------------------
    lv_obj_t *timeout_box = lv_obj_create(tile);
    theme_follow(timeout_box);
    lv_obj_set_size(timeout_box, 344, 92);
    style_glass_card(timeout_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_t_title = lv_label_create(timeout_box);
    lv_label_set_text(lbl_t_title, LV_SYMBOL_BELL "  TEMPO DE TELA ACESA");
    lv_obj_set_style_text_color(lbl_t_title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_t_title, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_t_title, LV_ALIGN_TOP_LEFT, 0, 0);

    int tmo = constrain(ConfigManager::getInstance()->getInt("disp_timeout_sec", 30), 5, 120);
    lbl_timeout_val = lv_label_create(timeout_box);
    char tbuf[16];
    snprintf(tbuf, sizeof(tbuf), "%d s", tmo);
    lv_label_set_text(lbl_timeout_val, tbuf);
    lv_obj_set_style_text_color(lbl_timeout_val, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_timeout_val, &lv_font_montserrat_16, 0);
    lv_obj_align(lbl_timeout_val, LV_ALIGN_TOP_RIGHT, 0, 0);

    static const int kTmos[4] = {15, 30, 60, 120};
    static const char *kTmoLbls[4] = {"15s", "30s", "60s", "120s"};
    for (int i = 0; i < 4; i++) {
        btn_tmo_pills[i] = make_touch_btn(timeout_box, kTmoLbls[i], 76, 44,
                                          COLOR_DARK_GREY, COLOR_AMBER, &lv_font_montserrat_14, [](lv_event_t *e) {
            int sec = (int)(intptr_t)lv_event_get_user_data(e);
            PwnSleep::setDimTimeout(sec);
            PwnSleep::setOffTimeout(sec * 2);
            PwnSleep::notifyActivity();
            update_timeout_pills(sec);
            AudioHandler::beep(2100, 25);
        }, (void *)(intptr_t)kTmos[i]);
        lv_obj_set_pos(btn_tmo_pills[i], i * 82, 30);
    }
    update_timeout_pills(tmo);

    // ------------------------------------------------------------------------
    // CARD 3: TEMA VISUAL & WATCHFACE (Grid 2x2 de Botoes Grandes 156x46px)
    // ------------------------------------------------------------------------
    lv_obj_t *theme_box = lv_obj_create(tile);
    theme_follow(theme_box);
    lv_obj_set_size(theme_box, 344, 146);
    style_glass_card(theme_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_th = lv_label_create(theme_box);
    lv_label_set_text(lbl_th, LV_SYMBOL_IMAGE "  ESTILO & TEMA DO RELOGIO");
    lv_obj_set_style_text_color(lbl_th, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_th, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_th, LV_ALIGN_TOP_LEFT, 0, 0);

    const char *th_names[] = {"◈ CYBER NEON", "◈ MATRIX", "◈ SOLAR ULTRA", "◈ STEALTH"};
    lv_color_t th_colors[] = {COLOR_CYAN, COLOR_GREEN, COLOR_AMBER, COLOR_WHITE};
    for (int t = 0; t < 4; t++) {
        lv_obj_t *b = make_touch_btn(theme_box, th_names[t], 156, 46,
                                     COLOR_DARK_GREY, th_colors[t], &lv_font_montserrat_14,
                                     btn_theme_select_cb, (void *)(intptr_t)t);
        lv_obj_set_pos(b, (t % 2) * 166, 28 + (t / 2) * 52);
        lv_obj_t *l = lv_obj_get_child(b, 0);
        if (l) lv_obj_set_style_text_color(l, th_colors[t], 0);
    }

    // ------------------------------------------------------------------------
    // CARD 4: AJUSTE DE HORA & DATA DO RELOGIO (RTC PCF85063 Direto na Tela!)
    // ------------------------------------------------------------------------
    lv_obj_t *rtc_box = lv_obj_create(tile);
    theme_follow(rtc_box);
    lv_obj_set_size(rtc_box, 344, 152);
    style_glass_card(rtc_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_rtc_hdr = lv_label_create(rtc_box);
    lv_label_set_text(lbl_rtc_hdr, LV_SYMBOL_REFRESH "  ACERTAR HORA & DATA (RTC)");
    lv_obj_set_style_text_color(lbl_rtc_hdr, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_rtc_hdr, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_rtc_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    lbl_cfg_rtc_preview = lv_label_create(rtc_box);
    lv_obj_set_style_text_color(lbl_cfg_rtc_preview, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_cfg_rtc_preview, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_cfg_rtc_preview, LV_ALIGN_TOP_LEFT, 0, 24);
    refresh_cfg_rtc_preview();

    // 4 Botoes Grandes p/ Ajustar Hora, Minuto, Dia, Mes
    lv_obj_t *b_hr = make_touch_btn(rtc_box, "HORA +", 76, 42, COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e; cfg_rtc_adjust(1, 0, 0, 0);
    });
    lv_obj_set_pos(b_hr, 0, 50);

    lv_obj_t *b_mn = make_touch_btn(rtc_box, "MIN +", 76, 42, COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e; cfg_rtc_adjust(0, 1, 0, 0);
    });
    lv_obj_set_pos(b_mn, 82, 50);

    lv_obj_t *b_dy = make_touch_btn(rtc_box, "DIA +", 76, 42, COLOR_DARK_GREY, COLOR_AMBER, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e; cfg_rtc_adjust(0, 0, 1, 0);
    });
    lv_obj_set_pos(b_dy, 164, 50);

    lv_obj_t *b_mo = make_touch_btn(rtc_box, "MES +", 76, 42, COLOR_DARK_GREY, COLOR_AMBER, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e; cfg_rtc_adjust(0, 0, 0, 1);
    });
    lv_obj_set_pos(b_mo, 246, 50);

    lv_obj_t *b_ntp = make_touch_btn(rtc_box, LV_SYMBOL_WIFI " Sincronizar Relogio via NTP Wi-Fi", 322, 36,
                                     COLOR_DARK_GREY, COLOR_GREEN, &lv_font_montserrat_12, [](lv_event_t *e) {
        (void)e;
        ConfigManager *cfg = ConfigManager::getInstance();
        bool ok = PwnRTC::syncNTP(cfg->getString("sys_ntp_server", "pool.ntp.org").c_str(),
                                  cfg->getInt("sys_timezone", -3));
        refresh_cfg_rtc_preview();
        AudioHandler::beep(ok ? 2400 : 1200, 35);
        PwnUI::showToast(ok ? "Relogio sincronizado via NTP!" : "Conecte o Wi-Fi STA p/ usar NTP");
    });
    lv_obj_set_pos(b_ntp, 0, 98);

    // ------------------------------------------------------------------------
    // CARD 5: AUDIO ES8311, VOLUME & VOZ OFFLINE
    // ------------------------------------------------------------------------
    lv_obj_t *audio_box = lv_obj_create(tile);
    theme_follow(audio_box);
    lv_obj_set_size(audio_box, 344, 154);
    style_glass_card(audio_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_aud_hdr = lv_label_create(audio_box);
    lv_label_set_text(lbl_aud_hdr, LV_SYMBOL_VOLUME_MAX "  SOM ES8311 & VOZ OFFLINE");
    lv_obj_set_style_text_color(lbl_aud_hdr, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_aud_hdr, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_aud_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    char vbuf[16];
    snprintf(vbuf, sizeof(vbuf), "%d%%", AudioHandler::getVolume());
    lbl_cfg_vol_val = lv_label_create(audio_box);
    lv_label_set_text(lbl_cfg_vol_val, vbuf);
    lv_obj_set_style_text_color(lbl_cfg_vol_val, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_cfg_vol_val, &lv_font_montserrat_16, 0);
    lv_obj_align(lbl_cfg_vol_val, LV_ALIGN_TOP_RIGHT, 0, 0);

    lv_obj_t *b_vm = make_touch_btn(audio_box, "VOL -", 68, 42, COLOR_DARK_GREY, COLOR_GREEN, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        int v = constrain(AudioHandler::getVolume() - 15, 0, 100);
        AudioHandler::setVolume(v);
        if (bar_cfg_vol) lv_bar_set_value(bar_cfg_vol, v, LV_ANIM_ON);
        if (lbl_cfg_vol_val) {
            char b[12]; snprintf(b, sizeof(b), "%d%%", v);
            lv_label_set_text(lbl_cfg_vol_val, b);
        }
        AudioHandler::beep(1900, 25);
    });
    lv_obj_set_pos(b_vm, 0, 28);

    bar_cfg_vol = lv_bar_create(audio_box);
    lv_obj_set_size(bar_cfg_vol, 168, 14);
    lv_obj_set_pos(bar_cfg_vol, 78, 42);
    lv_bar_set_range(bar_cfg_vol, 0, 100);
    lv_bar_set_value(bar_cfg_vol, AudioHandler::getVolume(), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar_cfg_vol, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(bar_cfg_vol, COLOR_GREEN, LV_PART_INDICATOR);

    lv_obj_t *b_vp = make_touch_btn(audio_box, "VOL +", 68, 42, COLOR_DARK_GREY, COLOR_GREEN, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        int v = constrain(AudioHandler::getVolume() + 15, 0, 100);
        AudioHandler::setVolume(v);
        if (bar_cfg_vol) lv_bar_set_value(bar_cfg_vol, v, LV_ANIM_ON);
        if (lbl_cfg_vol_val) {
            char b[12]; snprintf(b, sizeof(b), "%d%%", v);
            lv_label_set_text(lbl_cfg_vol_val, b);
        }
        AudioHandler::beep(2300, 25);
    });
    lv_obj_set_pos(b_vp, 254, 28);

    // Switches Grandes de Som e Voz (52x28px c/ ext_click_area)
    lv_obj_t *lbl_sw1 = lv_label_create(audio_box);
    lv_label_set_text(lbl_sw1, "Amplificador de Audio");
    lv_obj_set_style_text_color(lbl_sw1, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_sw1, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_sw1, 2, 82);

    bool sound_on = ConfigManager::getInstance()->getBool("sys_sound_amp", true);
    sw_sound = lv_switch_create(audio_box);
    lv_obj_set_size(sw_sound, 52, 26);
    lv_obj_set_ext_click_area(sw_sound, 10);
    lv_obj_set_pos(sw_sound, 270, 78);
    if (sound_on) lv_obj_add_state(sw_sound, LV_STATE_CHECKED);
    AudioHandler::setAmpPower(sound_on);
    lv_obj_add_event_cb(sw_sound, sw_sound_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *lbl_sw3 = lv_label_create(audio_box);
    lv_label_set_text(lbl_sw3, "Comandos de Voz (VAD)");
    lv_obj_set_style_text_color(lbl_sw3, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_sw3, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_sw3, 2, 114);

    sw_voice = lv_switch_create(audio_box);
    lv_obj_set_size(sw_voice, 52, 26);
    lv_obj_set_ext_click_area(sw_voice, 10);
    lv_obj_set_pos(sw_voice, 270, 110);
    if (PwnVoice::isEnabled()) lv_obj_add_state(sw_voice, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_voice, sw_voice_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // ------------------------------------------------------------------------
    // CARD 6: RADIO, ENERGIA & CPU PERFORMANCE
    // ------------------------------------------------------------------------
    lv_obj_t *pwr_box = lv_obj_create(tile);
    theme_follow(pwr_box);
    lv_obj_set_size(pwr_box, 344, 218);
    style_glass_card(pwr_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_pwr_hdr = lv_label_create(pwr_box);
    lv_label_set_text(lbl_pwr_hdr, LV_SYMBOL_CHARGE "  PERFORMANCE CPU & RADIOS");
    lv_obj_set_style_text_color(lbl_pwr_hdr, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_pwr_hdr, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_pwr_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    static const char *kCpuLbls[3] = {"ECO 80M", "BAL 160M", "MAX 240M"};
    for (int i = 0; i < 3; i++) {
        btn_cpu_pills[i] = make_touch_btn(pwr_box, kCpuLbls[i], 102, 42,
                                          COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *e) {
            int mode = (int)(intptr_t)lv_event_get_user_data(e);
            s_cpu_mode = mode;
            PwnPower::setPerformanceMode(mode);
            update_cpu_pills(mode);
            AudioHandler::beep(1800 + mode * 300, 25);
        }, (void *)(intptr_t)i);
        lv_obj_set_pos(btn_cpu_pills[i], i * 110, 26);
    }
    update_cpu_pills(s_cpu_mode);

    // Sniffer Auto-Start Switch
    lv_obj_t *lbl_sw2 = lv_label_create(pwr_box);
    lv_label_set_text(lbl_sw2, "Sniffer Wi-Fi Ativo");
    lv_obj_set_style_text_color(lbl_sw2, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_sw2, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_sw2, 2, 78);

    sw_autoscan = lv_switch_create(pwr_box);
    lv_obj_set_size(sw_autoscan, 52, 26);
    lv_obj_set_ext_click_area(sw_autoscan, 10);
    lv_obj_set_pos(sw_autoscan, 270, 74);
    if (ConfigManager::getInstance()->getBool("atk_auto_scan", true))
        lv_obj_add_state(sw_autoscan, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_autoscan, sw_sniffer_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // BLE Auto-Scan Switch
    lv_obj_t *lbl_sw4 = lv_label_create(pwr_box);
    lv_label_set_text(lbl_sw4, "Scan BLE Periodico");
    lv_obj_set_style_text_color(lbl_sw4, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_sw4, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_sw4, 2, 110);

    sw_blescan = lv_switch_create(pwr_box);
    lv_obj_set_size(sw_blescan, 52, 26);
    lv_obj_set_ext_click_area(sw_blescan, 10);
    lv_obj_set_pos(sw_blescan, 270, 106);
    if (ConfigManager::getInstance()->getBool("atk_ble_scan", true))
        lv_obj_add_state(sw_blescan, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_blescan, [](lv_event_t *e) {
        lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
        bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
        ConfigManager::getInstance()->set("atk_ble_scan", on);
        AudioHandler::beep(on ? 2300 : 1700, 25);
        PwnUI::showToast(on ? "Scan BLE periodico ligado" : "Scan BLE periodico desligado");
    }, LV_EVENT_VALUE_CHANGED, NULL);

    // Deep Sleep Automatico Switch
    lv_obj_t *lbl_sw5 = lv_label_create(pwr_box);
    lv_label_set_text(lbl_sw5, "Deep Sleep Auto");
    lv_obj_set_style_text_color(lbl_sw5, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_sw5, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_sw5, 2, 142);

    sw_deepsleep = lv_switch_create(pwr_box);
    lv_obj_set_size(sw_deepsleep, 52, 26);
    lv_obj_set_ext_click_area(sw_deepsleep, 10);
    lv_obj_set_pos(sw_deepsleep, 270, 138);
    if (PwnSleep::isSleepEnabled()) lv_obj_add_state(sw_deepsleep, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_deepsleep, [](lv_event_t *e) {
        lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
        bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
        PwnSleep::setDeepEnabled(on);
        AudioHandler::beep(on ? 2300 : 1700, 25);
        PwnUI::showToast(on ? "Deep Sleep automatico ativado" : "Deep Sleep automatico desativado");
    }, LV_EVENT_VALUE_CHANGED, NULL);

    // Raise-to-Wake / Lower-to-Sleep (Levantar o Pulso p/ Ver Hora e Apagar ao Abaixar)
    lv_obj_t *lbl_sw6 = lv_label_create(pwr_box);
    lv_label_set_text(lbl_sw6, "Levantar Pulso (Hora)");
    lv_obj_set_style_text_color(lbl_sw6, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_sw6, &lv_font_montserrat_14, 0);
    lv_obj_set_pos(lbl_sw6, 2, 174);

    lv_obj_t *sw_wrist = lv_switch_create(pwr_box);
    lv_obj_set_size(sw_wrist, 52, 26);
    lv_obj_set_ext_click_area(sw_wrist, 10);
    lv_obj_set_pos(sw_wrist, 270, 170);
    if (PwnSleep::isWristWakeEnabled()) lv_obj_add_state(sw_wrist, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_wrist, [](lv_event_t *e) {
        lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
        bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
        PwnSleep::setWristWakeEnabled(on);
        AudioHandler::beep(on ? 2450 : 1650, 25);
        PwnUI::showToast(on ? "Gesto de pulso ATIVO (Levantar acende / Abaixar apaga)"
                            : "Gesto de pulso desativado");
    }, LV_EVENT_VALUE_CHANGED, NULL);

    // ------------------------------------------------------------------------
    // CARD 7: UTILITARIOS RAPIDOS & RESET (Grid 2x2 de Botoes Grandes 156x46px)
    // ------------------------------------------------------------------------
    lv_obj_t *util_box = lv_obj_create(tile);
    theme_follow(util_box);
    lv_obj_set_size(util_box, 344, 146);
    style_glass_card(util_box, COLOR_CARD_BORDER, 16, 10);

    lv_obj_t *lbl_ut = lv_label_create(util_box);
    lv_label_set_text(lbl_ut, LV_SYMBOL_POWER "  UTILITARIOS & SISTEMA");
    lv_obj_set_style_text_color(lbl_ut, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_ut, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_ut, LV_ALIGN_TOP_LEFT, 0, 0);

    lv_obj_t *b_aod = make_touch_btn(util_box, LV_SYMBOL_EYE_CLOSE " Modo AOD", 156, 46,
                                     COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e; PwnUI::showScreensaver(true);
    });
    lv_obj_set_pos(b_aod, 0, 28);

    lv_obj_t *b_tor = make_touch_btn(util_box, LV_SYMBOL_EYE_OPEN " Lanterna", 156, 46,
                                     COLOR_DARK_GREY, COLOR_WHITE, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e; toggle_torch_overlay();
    });
    lv_obj_set_pos(b_tor, 166, 28);

    lv_obj_t *b_pwr = make_touch_btn(util_box, LV_SYMBOL_POWER " Energia", 156, 46,
                                     COLOR_DARK_GREY, COLOR_AMBER, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e; PwnUI::showPowerMenu();
    });
    lv_obj_set_pos(b_pwr, 0, 80);

    lv_obj_t *b_rst = make_touch_btn(util_box, LV_SYMBOL_REFRESH " Reset Fab.", 156, 46,
                                     lv_color_hex(0x240D14), COLOR_RED, &lv_font_montserrat_14, [](lv_event_t *e) {
        (void)e;
        PwnUI::resetToDefaults();
        AudioHandler::beep(1400, 50);
        PwnUI::showToast("Configuracoes restauradas!");
    });
    lv_obj_set_pos(b_rst, 166, 80);
}

// ============================================================================
// TILES 8 & 9: SUBSISTEMA IR (Otimizado p/ Dedo + 100% Bug-Free)
// ============================================================================
static lv_obj_t *ir_make_btn(lv_obj_t *parent, const char *txt, int x, int y,
                             int w, int h, lv_event_cb_t cb, void *user) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_ext_click_area(b, 6);
    lv_obj_set_style_bg_color(b, COLOR_DARK_GREY, 0);
    lv_obj_set_style_bg_color(b, theme_accent_color, LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, theme_accent_color, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_pad_all(b, 2, 0);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
    lv_obj_center(l);
    return b;
}

static int ir_nth_slot(int vis_idx) {
    int count = 0;
    for (int i = 0; i < IrRemote::MAX_LEARNED; i++) {
        if (IrRemote::learned(i)) {
            if (count == vis_idx) return i;
            count++;
        }
    }
    return -1;
}

static int ir_learned_count() {
    int count = 0;
    for (int i = 0; i < IrRemote::MAX_LEARNED; i++)
        if (IrRemote::learned(i)) count++;
    return count;
}

static void ir_sw_listen_cb(lv_event_t *e) {
    lv_obj_t *sw = (lv_obj_t *)lv_event_get_target(e);
    bool on = lv_obj_has_state(sw, LV_STATE_CHECKED);
    IrRemote::listen(on);
    AudioHandler::beep(on ? 2400 : 1800, 25);
    PwnUI::showToast(on ? "Receptor IR ligado" : "Receptor IR desligado");
}

static void ir_btn_replay_cb(lv_event_t *e) {
    (void)e;
    bool ok = IrRemote::replayLast();
    AudioHandler::beep(ok ? 2400 : 1200, 25);
    PwnUI::showToast(ok ? "Sinal IR reenviado!" : "Nenhum sinal capturado");
}

static void ir_btn_save_cb(lv_event_t *e) {
    (void)e;
    if (!IrRemote::hasLast()) { PwnUI::showToast("Nada capturado ainda"); return; }
    char nm[28];
    snprintf(nm, sizeof(nm), "%s copiado",
             IrCatalog::categoryName((IrCategory)IrRemote::category()));
    int slot = IrRemote::saveLastAs(nm);
    if (slot < 0) {
        PwnUI::showToast("Falha ao salvar no SD");
        AudioHandler::beep(1200, 35);
        return;
    }
    int total = ir_learned_count();
    ir_sel = max(0, total - 1);
    ir_page = ir_sel / 4;
    char buf[56];
    snprintf(buf, sizeof(buf), "Salvo no slot #%d ('%s')", slot, nm);
    PwnUI::showToast(buf);
    AudioHandler::beep(2600, 35);
}

static void ir_btn_copy_cb(lv_event_t *e) {
    (void)e;
    IrRemote::armCopy(true);
    PwnUI::setTile(9);
    AudioHandler::beep(2200, 35);
    PwnUI::showToast("Modo copia: aponte o controle para GPIO18");
}

static void ir_btn_cat_cb(lv_event_t *e) {
    int cat = (int)(intptr_t)lv_event_get_user_data(e);
    IrRemote::setCategory(cat);
    AudioHandler::beep(2000, 20);
}

static void ir_btn_brand_prev_cb(lv_event_t *e) {
    (void)e;
    IrRemote::cycleBrand(-1);
    AudioHandler::beep(1900, 20);
}

static void ir_btn_brand_next_cb(lv_event_t *e) {
    (void)e;
    IrRemote::cycleBrand(1);
    AudioHandler::beep(2100, 20);
}

static void ir_update_labels();
static lv_obj_t *s_ir_filter_btns[5] = {nullptr};

static bool ir_brand_matches_filter(const char *name, int filter) {
    if (!name || !name[0] || filter == 0) return true;
    char c = name[0];
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (filter == 1) return (c >= 'A' && c <= 'D');
    if (filter == 2) return (c >= 'E' && c <= 'L');
    if (filter == 3) return (c >= 'M' && c <= 'R');
    if (filter == 4) return (c >= 'S' && c <= 'Z');
    return true;
}

static void populate_ir_brand_grid(int filter) {
    s_ir_picker_filter = filter;
    for (int f = 0; f < 5; f++) {
        if (!s_ir_filter_btns[f] || !lv_obj_is_valid(s_ir_filter_btns[f])) continue;
        bool on = (f == filter);
        lv_obj_set_style_bg_color(s_ir_filter_btns[f], on ? lv_color_hex(0x0D273A) : COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(s_ir_filter_btns[f], on ? COLOR_CYAN : COLOR_CARD_BORDER, 0);
        lv_obj_set_style_border_width(s_ir_filter_btns[f], on ? 2 : 1, 0);
    }
    if (!ir_picker_list_box || !lv_obj_is_valid(ir_picker_list_box)) return;
    lv_obj_clean(ir_picker_list_box);

    IrCategory cat = (IrCategory)IrRemote::category();
    int total = IrCatalog::brandCount(cat);
    int cur_idx = IrRemote::brandIdx();

    for (int i = 0; i < total; i++) {
        const IrBrand *b = IrCatalog::brand(cat, i);
        if (!b) continue;
        if (!ir_brand_matches_filter(b->name, filter)) continue;

        bool selected = (i == cur_idx);
        lv_obj_t *btn = lv_button_create(ir_picker_list_box);
        lv_obj_set_size(btn, 148, 48);
        lv_obj_set_style_bg_color(btn, selected ? lv_color_hex(0x0D2C20) : COLOR_DARK_GREY, 0);
        lv_obj_set_style_border_color(btn, selected ? COLOR_GREEN : COLOR_CARD_BORDER, 0);
        lv_obj_set_style_border_width(btn, selected ? 2 : 1, 0);
        lv_obj_set_style_radius(btn, 12, 0);
        lv_obj_set_style_pad_all(btn, 4, 0);

        char label_txt[48];
        snprintf(label_txt, sizeof(label_txt), "%s\n%s", b->name, b->model);
        lv_obj_t *lbl = lv_label_create(btn);
        lv_label_set_text(lbl, label_txt);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_width(lbl, 138);
        lv_obj_set_style_text_color(lbl, selected ? COLOR_GREEN : COLOR_WHITE, 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(lbl);

        lv_obj_add_event_cb(btn, [](lv_event_t *e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            IrRemote::setBrandIdx(idx);
            AudioHandler::beep(2450, 30);
            ir_update_labels();
            const IrBrand *sb = IrCatalog::brand((IrCategory)IrRemote::category(), idx);
            if (sb) {
                char msg[64];
                snprintf(msg, sizeof(msg), "Selecionado: %s (%s)", sb->name, sb->model);
                PwnUI::showToast(msg);
            }
            if (ir_picker_backdrop && lv_obj_is_valid(ir_picker_backdrop)) {
                lv_obj_del(ir_picker_backdrop);
                ir_picker_backdrop = nullptr;
                ir_picker_list_box = nullptr;
            }
        }, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    }
}

static void show_ir_brand_picker(lv_event_t *e) {
    (void)e;
    AudioHandler::beep(2250, 25);
    if (ir_picker_backdrop && lv_obj_is_valid(ir_picker_backdrop)) {
        lv_obj_del(ir_picker_backdrop);
        ir_picker_backdrop = nullptr;
        ir_picker_list_box = nullptr;
    }

    ir_picker_backdrop = lv_obj_create(screen);
    lv_obj_set_size(ir_picker_backdrop, 368, 448);
    lv_obj_center(ir_picker_backdrop);
    lv_obj_set_style_bg_color(ir_picker_backdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(ir_picker_backdrop, LV_OPA_80, 0);
    lv_obj_set_style_border_width(ir_picker_backdrop, 0, 0);
    lv_obj_clear_flag(ir_picker_backdrop, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *card = lv_obj_create(ir_picker_backdrop);
    lv_obj_set_size(card, 352, 412);
    lv_obj_center(card);
    style_glass_card(card, COLOR_CYAN, 20, 10);
    lv_obj_set_style_bg_color(card, lv_color_hex(0x07111C), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    IrCategory cat = (IrCategory)IrRemote::category();
    char hdr_buf[64];
    snprintf(hdr_buf, sizeof(hdr_buf), LV_SYMBOL_LIST " MARCAS: %s (%d modelos)",
             IrCatalog::categoryName(cat), IrCatalog::brandCount(cat));
    lv_obj_t *hdr = lv_label_create(card);
    lv_label_set_text(hdr, hdr_buf);
    lv_obj_set_style_text_color(hdr, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(hdr, &lv_font_montserrat_14, 0);
    lv_obj_align(hdr, LV_ALIGN_TOP_LEFT, 4, 2);

    // Abas de Filtro Alfabetico Rapido (TODAS, A-D, E-L, M-R, S-Z)
    static const char *kFilterLbls[5] = {"TODAS", "A-D", "E-L", "M-R", "S-Z"};
    for (int f = 0; f < 5; f++) {
        s_ir_filter_btns[f] = make_touch_btn(card, kFilterLbls[f], 62, 34,
                                             COLOR_DARK_GREY, COLOR_CYAN, &lv_font_montserrat_12, [](lv_event_t *ev) {
            int flt = (int)(intptr_t)lv_event_get_user_data(ev);
            AudioHandler::beep(2050 + flt * 80, 20);
            populate_ir_brand_grid(flt);
        }, (void *)(intptr_t)f);
        lv_obj_set_pos(s_ir_filter_btns[f], f * 66, 26);
    }

    // Container Scrollable em Grid 2 Colunas (dedo-friendly!)
    ir_picker_list_box = lv_obj_create(card);
    lv_obj_set_size(ir_picker_list_box, 330, 280);
    lv_obj_set_pos(ir_picker_list_box, 0, 66);
    lv_obj_set_style_bg_color(ir_picker_list_box, lv_color_hex(0x040A12), 0);
    lv_obj_set_style_border_color(ir_picker_list_box, COLOR_CARD_BORDER, 0);
    lv_obj_set_style_border_width(ir_picker_list_box, 1, 0);
    lv_obj_set_style_radius(ir_picker_list_box, 12, 0);
    lv_obj_set_style_pad_all(ir_picker_list_box, 8, 0);
    lv_obj_set_style_pad_row(ir_picker_list_box, 8, 0);
    lv_obj_set_style_pad_column(ir_picker_list_box, 10, 0);
    lv_obj_set_flex_flow(ir_picker_list_box, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_scroll_dir(ir_picker_list_box, LV_DIR_VER);

    populate_ir_brand_grid(0);

    lv_obj_t *b_close = make_touch_btn(card, "FECHAR SELETOR", 330, 42,
                                       COLOR_DARK_GREY, COLOR_WHITE, &lv_font_montserrat_14, [](lv_event_t *ev) {
        (void)ev;
        if (ir_picker_backdrop && lv_obj_is_valid(ir_picker_backdrop)) {
            lv_obj_del(ir_picker_backdrop);
            ir_picker_backdrop = nullptr;
            ir_picker_list_box = nullptr;
        }
    });
    lv_obj_set_pos(b_close, 0, 352);
}

static void ir_btn_grid_cell_cb(lv_event_t *e) {
    int cell = (int)(intptr_t)lv_event_get_user_data(e);
    if (cell < 0 || cell >= 12) return;
    IrKey k = ir_active_keys[cell];
    int slot = IrRemote::slotFor(k);
    bool ok = (slot >= 0) ? IrRemote::replayLearned(slot)
                          : IrRemote::sendKey(IrRemote::brandIdx(), k);
    if (!ok) {
        AudioHandler::beep(1200, 35);
        PwnUI::showToast("Tecla sem codigo — use COPIAR ou BLAST");
    } else {
        AudioHandler::beep(2400, 20);
    }
}

static void ir_btn_ac_key_cb(lv_event_t *e) {
    IrKey k = (IrKey)(int)(intptr_t)lv_event_get_user_data(e);
    int slot = IrRemote::slotFor(k);
    bool ok = (slot >= 0) ? IrRemote::replayLearned(slot)
                          : IrRemote::sendKey(IrRemote::brandIdx(), k);
    AudioHandler::beep(ok ? 2400 : 1200, 25);
}

static void ir_btn_blast_cb(lv_event_t *e) {
    (void)e;
    if (IrRemote::blastActive()) {
        IrRemote::blastStop();
        PwnUI::showToast("Blast parado");
        return;
    }
    IrRemote::blastStart((IrCategory)IrRemote::category());
    PwnUI::showToast("Blast iniciado: pare quando o aparelho reagir");
}

static void ir_btn_blast_stop_cb(lv_event_t *e) {
    (void)e;
    IrRemote::blastStop();
    PwnUI::showToast("Blast parado (marca selecionada)");
}

static void ir_btn_arm_cb(lv_event_t *e) {
    (void)e;
    bool armed = !IrRemote::isCopyArmed();
    IrRemote::armCopy(armed);
    AudioHandler::beep(armed ? 2400 : 1600, 35);
    PwnUI::showToast(armed ? "Copia ARMADA: aperte a tecla do controle"
                           : "Modo copia desarmado");
}

static void ir_list_nav(int delta) {
    int n = ir_learned_count();
    if (!n) { ir_sel = 0; ir_page = 0; return; }
    ir_sel += delta;
    if (ir_sel < 0)  ir_sel = n - 1;
    if (ir_sel >= n) ir_sel = 0;
    ir_page = ir_sel / 4;
}

static void ir_btn_up_cb(lv_event_t *e) { (void)e; ir_list_nav(-1); AudioHandler::beep(1900, 20); }
static void ir_btn_down_cb(lv_event_t *e) { (void)e; ir_list_nav(1); AudioHandler::beep(2100, 20); }

static void ir_btn_replay_sel_cb(lv_event_t *e) {
    (void)e;
    int raw_slot = ir_nth_slot(ir_sel);
    bool ok = (raw_slot >= 0) && IrRemote::replayLearned(raw_slot);
    AudioHandler::beep(ok ? 2400 : 1200, 25);
    char buf[44];
    snprintf(buf, sizeof(buf), ok ? "Transmitindo slot #%d" : "Nenhum slot selecionado", raw_slot);
    PwnUI::showToast(buf);
}

static void ir_btn_del_sel_cb(lv_event_t *e) {
    (void)e;
    int raw_slot = ir_nth_slot(ir_sel);
    if (raw_slot < 0) { PwnUI::showToast("Lista vazia"); return; }
    IrRemote::deleteLearned(raw_slot);
    int n = ir_learned_count();
    if (ir_sel >= n) ir_sel = max(0, n - 1);
    ir_page = ir_sel / 4;
    AudioHandler::beep(1500, 30);
    PwnUI::showToast("Sinal removido do SD");
}

static void ir_btn_bindkey_cb(lv_event_t *e) {
    (void)e;
    IrKey keys[12];
    int n = IrCatalog::keysForCategory((IrCategory)IrRemote::category(), keys, 12);
    if (!n) return;
    ir_bind_key_idx = (ir_bind_key_idx + 1) % n;
    AudioHandler::beep(2100, 20);
}

static void ir_btn_bind_apply_cb(lv_event_t *e) {
    (void)e;
    int raw_slot = ir_nth_slot(ir_sel);
    if (raw_slot < 0) { PwnUI::showToast("Selecione um sinal aprendido"); return; }
    IrKey keys[12];
    int n = IrCatalog::keysForCategory((IrCategory)IrRemote::category(), keys, 12);
    if (!n) { PwnUI::showToast("Sem teclas nesta categoria"); return; }
    IrKey k = keys[ir_bind_key_idx % n];
    bool ok = IrRemote::bindLearned(raw_slot, k);
    AudioHandler::beep(ok ? 2600 : 1200, 35);
    PwnUI::showToast(ok ? "Tecla vinculada ao sinal copiado!" : "Falha ao vincular tecla");
}

static void create_tile_ir_remote(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_PLAY " IR UNIVERSAL REMOTE");
    lbl_ti_ir = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    lbl_ir_status = lv_label_create(tile);
    lv_label_set_text(lbl_ir_status, "RX18 TX47 38k");
    lv_obj_set_style_text_color(lbl_ir_status, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_ir_status, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_status, LV_ALIGN_TOP_RIGHT, -12, 8);

    lv_obj_t *rx = lv_obj_create(tile);
    theme_follow(rx);
    lv_obj_set_size(rx, 344, 58);
    lv_obj_align(rx, LV_ALIGN_TOP_MID, 0, 28);
    style_glass_card(rx, COLOR_CARD_BORDER, 12, 6);

    lv_obj_t *lbl_rx_hdr = lv_label_create(rx);
    lv_label_set_text(lbl_rx_hdr, "RECEPTOR IR (38 kHz)");
    lv_obj_set_style_text_color(lbl_rx_hdr, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_rx_hdr, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_rx_hdr, LV_ALIGN_TOP_LEFT, 2, 0);

    lbl_ir_last = lv_label_create(rx);
    lv_label_set_text(lbl_ir_last, "(aguardando sinal IR)");
    lv_label_set_long_mode(lbl_ir_last, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl_ir_last, 275);
    lv_obj_set_style_text_color(lbl_ir_last, IrRemote::rxReady() ? COLOR_GREEN : COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_ir_last, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_last, LV_ALIGN_BOTTOM_LEFT, 2, 0);

    sw_ir_listen = lv_switch_create(rx);
    lv_obj_set_size(sw_ir_listen, 44, 22);
    lv_obj_set_ext_click_area(sw_ir_listen, 10);
    lv_obj_align(sw_ir_listen, LV_ALIGN_TOP_RIGHT, -2, 0);
    if (IrRemote::isListening()) lv_obj_add_state(sw_ir_listen, LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw_ir_listen, ir_sw_listen_cb, LV_EVENT_VALUE_CHANGED, NULL);

    _ir_hw_warn = lv_label_create(rx);
    lv_label_set_text(_ir_hw_warn, "");
    lv_obj_set_style_text_color(_ir_hw_warn, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(_ir_hw_warn, &lv_font_montserrat_12, 0);
    lv_obj_align(_ir_hw_warn, LV_ALIGN_BOTTOM_RIGHT, -2, 0);

    ir_rx_quick_btns[0] = ir_make_btn(tile, "REPETIR", 12,  92, 108, 34, ir_btn_replay_cb, NULL);
    ir_rx_quick_btns[1] = ir_make_btn(tile, "COPIAR",  126, 92, 108, 34, ir_btn_copy_cb,   NULL);
    ir_rx_quick_btns[2] = ir_make_btn(tile, "SALVAR",  240, 92, 116, 34, ir_btn_save_cb,   NULL);

    static const char *cats[IR_CAT_COUNT] = {"TV", "AR", "SOM", "PROJ", "VENT", "LUZ"};
    for (int c = 0; c < IR_CAT_COUNT; c++) {
        ir_cat_btns[c] = ir_make_btn(tile, cats[c], 12 + c * 58, 130, 54, 30,
                                     ir_btn_cat_cb, (void *)(intptr_t)c);
    }

    lv_obj_t *brand_box = lv_obj_create(tile);
    theme_follow(brand_box);
    lv_obj_set_size(brand_box, 344, 36);
    lv_obj_align(brand_box, LV_ALIGN_TOP_MID, 0, 164);
    style_glass_card(brand_box, COLOR_CYAN, 10, 2);

    ir_make_btn(brand_box, "<", 2, 2, 38, 30, ir_btn_brand_prev_cb, NULL);
    ir_make_btn(brand_box, ">", 302, 2, 38, 30, ir_btn_brand_next_cb, NULL);
    lbl_ir_brand = lv_label_create(brand_box);
    lv_label_set_text(lbl_ir_brand, "--");
    lv_label_set_long_mode(lbl_ir_brand, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl_ir_brand, 254);
    lv_obj_set_ext_click_area(lbl_ir_brand, 10);
    lv_obj_set_style_text_color(lbl_ir_brand, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_ir_brand, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_align(lbl_ir_brand, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(lbl_ir_brand, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(lbl_ir_brand, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(lbl_ir_brand, show_ir_brand_picker, LV_EVENT_CLICKED, NULL);

    ir_keys_box = lv_obj_create(tile);
    theme_follow(ir_keys_box);
    lv_obj_set_size(ir_keys_box, 344, 136);
    lv_obj_align(ir_keys_box, LV_ALIGN_TOP_MID, 0, 204);
    style_glass_card(ir_keys_box, COLOR_CARD_BORDER, 12, 2);
    for (int i = 0; i < 12; i++) {
        int cx = 3 + (i % 4) * 85;
        int cy = 3 + (i / 4) * 44;
        ir_key_btns[i] = ir_make_btn(ir_keys_box, "?", cx, cy, 80, 40,
                                     ir_btn_grid_cell_cb, (void *)(intptr_t)i);
        ir_key_lbls[i] = (lv_obj_t *)lv_obj_get_child(ir_key_btns[i], 0);
    }

    ir_ac_box = lv_obj_create(tile);
    theme_follow(ir_ac_box);
    lv_obj_set_size(ir_ac_box, 344, 136);
    lv_obj_align(ir_ac_box, LV_ALIGN_TOP_MID, 0, 204);
    style_glass_card(ir_ac_box, COLOR_AMBER, 12, 2);
    lv_obj_add_flag(ir_ac_box, LV_OBJ_FLAG_HIDDEN);

    struct AcBtn { const char *txt; IrKey key; int cell; };
    static const AcBtn ac_btns[7] = {
        {"PWR",   IR_KEY_POWER,      0},
        {"TEMP-", IR_KEY_TEMP_DOWN,  1},
        {"TEMP+", IR_KEY_TEMP_UP,    2},
        {"MODO",  IR_KEY_MODE,       3},
        {"VENT",  IR_KEY_FAN_SPEED,  4},
        {"SWING", IR_KEY_SWING,      5},
        {"SLEEP", IR_KEY_SLEEP,      6},
    };
    for (int i = 0; i < 7; i++) {
        int cx = 3 + (ac_btns[i].cell % 4) * 85;
        int cy = 3 + (ac_btns[i].cell / 4) * 44;
        ir_make_btn(ir_ac_box, ac_btns[i].txt, cx, cy, 80, 40, ir_btn_ac_key_cb,
                    (void *)(intptr_t)ac_btns[i].key);
    }
    lbl_ir_ac = lv_label_create(ir_ac_box);
    lv_label_set_text(lbl_ir_ac, "AC: --");
    lv_obj_set_width(lbl_ir_ac, 326);
    lv_obj_set_style_text_color(lbl_ir_ac, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_ir_ac, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_ac, LV_ALIGN_BOTTOM_LEFT, 4, -2);

    btn_ir_blast = ir_make_btn(tile, "BLAST POWER", 12, 344, 128, 34, ir_btn_blast_cb, NULL);
    btn_ir_blast_stop = ir_make_btn(tile, "PARAR", 146, 344, 72, 34, ir_btn_blast_stop_cb, NULL);
    lbl_ir_blast = lv_label_create(tile);
    lv_label_set_text(lbl_ir_blast, "");
    lv_label_set_long_mode(lbl_ir_blast, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl_ir_blast, 130);
    lv_obj_set_style_text_color(lbl_ir_blast, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_ir_blast, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_blast, LV_ALIGN_TOP_RIGHT, -12, 350);
}

static void create_tile_ir_copy(lv_obj_t *tile) {
    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, LV_SYMBOL_COPY " IR CLONER & BINDER");
    lbl_ti_ircopy = title;
    theme_follow(title);
    lv_obj_set_style_text_color(title, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 14, 6);

    lv_obj_t *st = lv_obj_create(tile);
    theme_follow(st);
    lv_obj_set_size(st, 344, 66);
    lv_obj_align(st, LV_ALIGN_TOP_MID, 0, 28);
    style_glass_card(st, COLOR_CARD_BORDER, 12, 6);

    lbl_ir_copy_state = lv_label_create(st);
    lv_label_set_text(lbl_ir_copy_state, "Modo copia desarmado");
    lv_obj_set_width(lbl_ir_copy_state, 326);
    lv_obj_set_style_text_color(lbl_ir_copy_state, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_ir_copy_state, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_copy_state, LV_ALIGN_TOP_LEFT, 2, 0);

    lbl_ir_copy_last = lv_label_create(st);
    lv_label_set_text(lbl_ir_copy_last, "(nada capturado)");
    lv_label_set_long_mode(lbl_ir_copy_last, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl_ir_copy_last, 326);
    lv_obj_set_style_text_color(lbl_ir_copy_last, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_ir_copy_last, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_copy_last, LV_ALIGN_BOTTOM_LEFT, 2, 0);

    ir_make_btn(tile, "ARMAR COPIA", 12, 98, 138, 36, ir_btn_arm_cb, NULL);
    ir_make_btn(tile, "REPETIR ULTIMO", 156, 98, 200, 36, ir_btn_replay_cb, NULL);

    lv_obj_t *lst = lv_obj_create(tile);
    theme_follow(lst);
    lv_obj_set_size(lst, 344, 138);
    lv_obj_align(lst, LV_ALIGN_TOP_MID, 0, 140);
    style_glass_card(lst, COLOR_CARD_BORDER, 12, 6);

    lbl_ir_list_hdr = lv_label_create(lst);
    lv_label_set_text(lbl_ir_list_hdr, "APRENDIDOS (0/24)");
    lv_obj_set_style_text_color(lbl_ir_list_hdr, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_ir_list_hdr, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_list_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    for (int i = 0; i < 4; i++) {
        lbl_ir_list[i] = lv_label_create(lst);
        lv_label_set_text(lbl_ir_list[i], "");
        lv_label_set_long_mode(lbl_ir_list[i], LV_LABEL_LONG_DOT);
        lv_obj_set_width(lbl_ir_list[i], 326);
        lv_obj_set_style_text_color(lbl_ir_list[i], COLOR_WHITE, 0);
        lv_obj_set_style_text_font(lbl_ir_list[i], &lv_font_montserrat_12, 0);
        lv_obj_align(lbl_ir_list[i], LV_ALIGN_TOP_LEFT, 0, 18 + i * 19);
    }

    ir_make_btn(lst, "^",       2,   96, 46, 30, ir_btn_up_cb,         NULL);
    ir_make_btn(lst, "v",       52,  96, 46, 30, ir_btn_down_cb,       NULL);
    ir_make_btn(lst, "ENVIAR",  104, 96, 108, 30, ir_btn_replay_sel_cb, NULL);
    ir_make_btn(lst, "APAGAR",  218, 96, 108, 30, ir_btn_del_sel_cb,    NULL);

    lv_obj_t *bind_box = lv_obj_create(tile);
    theme_follow(bind_box);
    lv_obj_set_size(bind_box, 344, 96);
    lv_obj_align(bind_box, LV_ALIGN_TOP_MID, 0, 284);
    style_glass_card(bind_box, COLOR_CARD_BORDER, 12, 6);

    lv_obj_t *lbl_bind_hdr = lv_label_create(bind_box);
    lv_label_set_text(lbl_bind_hdr, "VINCULAR TECLA AO SLOT SELECIONADO:");
    lv_obj_set_style_text_color(lbl_bind_hdr, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_bind_hdr, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_bind_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    lbl_ir_bind_key = lv_label_create(bind_box);
    lv_label_set_text(lbl_ir_bind_key, "tecla: --");
    lv_label_set_long_mode(lbl_ir_bind_key, LV_LABEL_LONG_DOT);
    lv_obj_set_width(lbl_ir_bind_key, 144);
    lv_obj_set_style_text_color(lbl_ir_bind_key, COLOR_AMBER, 0);
    lv_obj_set_style_text_font(lbl_ir_bind_key, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_ir_bind_key, LV_ALIGN_TOP_LEFT, 0, 24);

    ir_make_btn(bind_box, "TECLA >", 148, 18, 100, 32, ir_btn_bindkey_cb, NULL);
    ir_make_btn(bind_box, "VINCULAR", 254, 18, 76, 32, ir_btn_bind_apply_cb, NULL);

    lv_obj_t *lbl_bind_hint = lv_label_create(bind_box);
    lv_label_set_text(lbl_bind_hint, "Teclas vinculadas exibem '*' no controle IR Remote.");
    lv_obj_set_style_text_color(lbl_bind_hint, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_bind_hint, &lv_font_montserrat_12, 0);
    lv_obj_align(lbl_bind_hint, LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

static void ir_update_labels() {
    char buf[128];
    IrCategory cat = (IrCategory)IrRemote::category();
    const IrBrand *cb = IrCatalog::brand(cat, IrRemote::brandIdx());
    bool is_ac = cb && cb->ac;
    bool rx_ok = IrRemote::rxReady();
    bool tx_ok = IrRemote::txReady();

    if (lbl_ir_status) {
        snprintf(buf, sizeof(buf), "RX:%s TX:%s 38k",
                 rx_ok ? (IrRemote::isListening() ? "ON" : "IDLE") : "OFF",
                 tx_ok ? "ON" : "OFF");
        lv_label_set_text(lbl_ir_status, buf);
    }
    if (_ir_hw_warn) {
        if (!rx_ok && !tx_ok) lv_label_set_text(_ir_hw_warn, "[Sem HW IR]");
        else if (!rx_ok)      lv_label_set_text(_ir_hw_warn, "[Sem RX18]");
        else if (!tx_ok)      lv_label_set_text(_ir_hw_warn, "[Sem TX47]");
        else                  lv_label_set_text(_ir_hw_warn, "");
    }
    if (lbl_ir_last) lv_label_set_text(lbl_ir_last, IrRemote::lastText().c_str());
    if (lbl_ir_brand && cb) {
        snprintf(buf, sizeof(buf), LV_SYMBOL_LIST " %s — %s", cb->name, cb->model);
        lv_label_set_text(lbl_ir_brand, buf);
    }

    for (int c = 0; c < IR_CAT_COUNT; c++) {
        if (!ir_cat_btns[c]) continue;
        bool on = (c == IrRemote::category());
        lv_obj_set_style_border_color(ir_cat_btns[c], on ? theme_accent_color : COLOR_CARD_BORDER, 0);
        lv_obj_set_style_bg_color(ir_cat_btns[c], on ? COLOR_DARK_GREY : COLOR_CARD_BG, 0);
        lv_obj_t *l = lv_obj_get_child(ir_cat_btns[c], 0);
        if (l) lv_obj_set_style_text_color(l, on ? theme_accent_color : COLOR_GREY, 0);
    }

    if (ir_keys_box) {
        if (is_ac) lv_obj_add_flag(ir_keys_box, LV_OBJ_FLAG_HIDDEN);
        else       lv_obj_clear_flag(ir_keys_box, LV_OBJ_FLAG_HIDDEN);
    }
    if (ir_ac_box) {
        if (is_ac) lv_obj_clear_flag(ir_ac_box, LV_OBJ_FLAG_HIDDEN);
        else       lv_obj_add_flag(ir_ac_box, LV_OBJ_FLAG_HIDDEN);
    }

    if (!is_ac) {
        IrKey keys[12];
        int n = IrCatalog::keysForCategory(cat, keys, 12);
        for (int i = 0; i < 12; i++) {
            if (!ir_key_lbls[i] || !ir_key_btns[i]) continue;
            if (i < n) {
                ir_active_keys[i] = keys[i];
                const char *txt = IrCatalog::keyShort(keys[i]);
                int slot = IrRemote::slotFor(keys[i]);
                char line[20];
                snprintf(line, sizeof(line), "%s%s", txt, (slot >= 0) ? " *" : "");
                lv_label_set_text(ir_key_lbls[i], line);
                lv_obj_clear_flag(ir_key_btns[i], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(ir_key_btns[i], LV_OBJ_FLAG_HIDDEN);
            }
        }
    } else if (lbl_ir_ac) {
        snprintf(buf, sizeof(buf), "%s • %d°C • %s • Fan:%s • Swing:%s",
                 IrRemote::acOn() ? "ON" : "OFF", IrRemote::acTemp(),
                 IrCatalog::acModeName(IrRemote::acMode()),
                 IrCatalog::acFanName(IrRemote::acFan()),
                 IrCatalog::acSwingName(IrRemote::acSwing()));
        lv_label_set_text(lbl_ir_ac, buf);
    }

    if (lbl_ir_blast) {
        if (IrRemote::blastActive()) {
            snprintf(buf, sizeof(buf), "%d/%d %s", IrRemote::blastProgress(),
                     IrRemote::blastTotal(), IrRemote::blastLabel());
            lv_label_set_text(lbl_ir_blast, buf);
        } else {
            lv_label_set_text(lbl_ir_blast, "");
        }
    }
    if (btn_ir_blast_stop) {
        if (IrRemote::blastActive()) lv_obj_clear_flag(btn_ir_blast_stop, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(btn_ir_blast_stop, LV_OBJ_FLAG_HIDDEN);
    }

    if (lbl_ir_copy_state) {
        if (IrRemote::isCopyArmed())
            lv_label_set_text(lbl_ir_copy_state, "COPIA ARMADA — aponte o controle e aperte a tecla");
        else if (IrRemote::hasLast())
            lv_label_set_text(lbl_ir_copy_state, "Sinal capturado e pronto!");
        else
            lv_label_set_text(lbl_ir_copy_state, "Modo copia aguardando");
    }
    if (lbl_ir_copy_last) lv_label_set_text(lbl_ir_copy_last, IrRemote::lastText().c_str());

    int total_learned = ir_learned_count();
    if (lbl_ir_list_hdr) {
        snprintf(buf, sizeof(buf), "APRENDIDOS (%d/%d)", total_learned, IrRemote::MAX_LEARNED);
        lv_label_set_text(lbl_ir_list_hdr, buf);
    }
    if (lbl_ir_list[0]) {
        int shown = 0;
        int page_start = ir_page * 4;
        int vis_idx = 0;
        for (int i = 0; i < IrRemote::MAX_LEARNED && shown < 4; i++) {
            const IrSignal *s = IrRemote::learned(i);
            if (!s) continue;
            if (vis_idx >= page_start && vis_idx < page_start + 4) {
                char line[96];
                bool sel = (vis_idx == ir_sel);
                snprintf(line, sizeof(line), "%s#%d %s | %s (%ub)",
                         sel ? "» " : "   ", i, s->name,
                         typeToString(s->proto).c_str(), (unsigned)s->bits);
                lv_label_set_text(lbl_ir_list[shown], line);
                lv_obj_set_style_text_color(lbl_ir_list[shown], sel ? COLOR_GREEN : COLOR_WHITE, 0);
                shown++;
            }
            vis_idx++;
        }
        for (; shown < 4; shown++) lv_label_set_text(lbl_ir_list[shown], "");
    }
    if (lbl_ir_bind_key) {
        IrKey keys[12];
        int n = IrCatalog::keysForCategory(cat, keys, 12);
        if (n > 0) {
            int ki = ir_bind_key_idx % n;
            int slot = IrRemote::slotFor(keys[ki]);
            snprintf(buf, sizeof(buf), "tecla: %s%s", IrCatalog::keyName(keys[ki]),
                     (slot >= 0) ? " [*]" : "");
            lv_label_set_text(lbl_ir_bind_key, buf);
        }
    }
}

// ============================================================================
// Boot Splash Real & Always-On Display (AOD) Screensaver
// ============================================================================
void PwnUI::showBootSplash() {
    boot_splash_box = lv_obj_create(screen);
    lv_obj_set_size(boot_splash_box, 368, 448);
    lv_obj_set_style_bg_color(boot_splash_box, COLOR_AMOLED_BG, 0);
    lv_obj_set_style_border_width(boot_splash_box, 0, 0);
    lv_obj_center(boot_splash_box);

    lv_obj_t *ring = lv_arc_create(boot_splash_box);
    lv_obj_set_size(ring, 180, 180);
    lv_obj_align(ring, LV_ALIGN_TOP_MID, 0, 32);
    lv_arc_set_bg_angles(ring, 0, 360);
    lv_arc_set_angles(ring, 0, 270);
    lv_obj_set_style_arc_width(ring, 6, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(ring, COLOR_CYAN, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(ring, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(ring, COLOR_DARK_GREY, LV_PART_MAIN);
    lv_obj_remove_style(ring, NULL, LV_PART_KNOB);

    lv_obj_t *logo = lv_label_create(boot_splash_box);
    lv_label_set_text(logo, "MINI LELE");
    lv_obj_set_style_text_color(logo, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(logo, &lv_font_montserrat_24, 0);
    lv_obj_align(logo, LV_ALIGN_TOP_MID, 0, 96);

    lv_obj_t *sub = lv_label_create(boot_splash_box);
    lv_label_set_text(sub, "HYPER-AMOLED OS 3.0");
    lv_obj_set_style_text_color(sub, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_12, 0);
    lv_obj_align(sub, LV_ALIGN_TOP_MID, 0, 128);

    char post_buf[256];
    snprintf(post_buf, sizeof(post_buf),
             "[OK] SH8601 368x448 AMOLED QSPI\n"
             "[%s] AXP2101 PMU POWER RAILS\n"
             "[%s] PCF85063 HARDWARE RTC\n"
             "[%s] ES8311 I2S AUDIO CODEC\n"
             "[%s] SD_MMC STORAGE VOLUME",
             PwnPower::pmu_ok ? "OK" : "--",
             PwnRTC::ok ? "OK" : "--",
             AudioHandler::audio_ok ? "OK" : "--",
             (SD_MMC.cardType() != CARD_NONE) ? "OK" : "--");

    lv_obj_t *diag = lv_label_create(boot_splash_box);
    lv_label_set_text(diag, post_buf);
    lv_obj_set_style_text_color(diag, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(diag, &lv_font_montserrat_12, 0);
    lv_obj_align(diag, LV_ALIGN_CENTER, 0, 62);

    lv_obj_t *pbar = lv_bar_create(boot_splash_box);
    lv_obj_set_size(pbar, 260, 8);
    lv_obj_align(pbar, LV_ALIGN_BOTTOM_MID, 0, -42);
    lv_bar_set_range(pbar, 0, 100);
    lv_bar_set_value(pbar, 100, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(pbar, COLOR_CYAN, LV_PART_INDICATOR);

    static const int kBootFreqs[3] = {1760, 2200, 2793};
    static const int kBootDurs[3]  = {35, 45, 70};
    AudioHandler::playToneSeq(kBootFreqs, kBootDurs, 3);

    lv_timer_create([](lv_timer_t *t) {
        if (boot_splash_box && lv_obj_is_valid(boot_splash_box)) {
            lv_obj_del(boot_splash_box);
        }
        boot_splash_box = nullptr;
        lv_timer_del(t);
    }, 1500, NULL);
}

void PwnUI::showScreensaver(bool en) {
    screensaver_active = en;
    if (en) {
        if (!screensaver_box) {
            screensaver_box = lv_obj_create(screen);
            lv_obj_set_size(screensaver_box, 368, 448);
            lv_obj_set_style_bg_color(screensaver_box, lv_color_hex(0x000000), 0);
            lv_obj_set_style_border_width(screensaver_box, 0, 0);
            lv_obj_center(screensaver_box);
            lv_obj_clear_flag(screensaver_box, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_add_flag(screensaver_box, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(screensaver_box, [](lv_event_t* e) {
                (void)e;
                PwnUI::showScreensaver(false);
                PwnSleep::notifyActivity();
            }, LV_EVENT_CLICKED, NULL);

            lbl_aod_time = lv_label_create(screensaver_box);
            lv_label_set_text(lbl_aod_time, PwnRTC::getShortTimeString().c_str());
            lv_obj_set_style_text_color(lbl_aod_time, theme_accent_color, 0);
            lv_obj_set_style_text_opa(lbl_aod_time, LV_OPA_70, 0);
            lv_obj_set_style_text_font(lbl_aod_time, &lv_font_montserrat_48, 0);
            lv_obj_align(lbl_aod_time, LV_ALIGN_CENTER, 0, -36);

            lbl_aod_date = lv_label_create(screensaver_box);
            lv_label_set_text(lbl_aod_date, PwnRTC::getDateString().c_str());
            lv_obj_set_style_text_color(lbl_aod_date, COLOR_GREY, 0);
            lv_obj_set_style_text_font(lbl_aod_date, &lv_font_montserrat_14, 0);
            lv_obj_align(lbl_aod_date, LV_ALIGN_CENTER, 0, 12);

            lbl_aod_pet = lv_label_create(screensaver_box);
            lv_label_set_text(lbl_aod_pet, "( - _ - ) zZz");
            lv_obj_set_style_text_color(lbl_aod_pet, COLOR_CYAN, 0);
            lv_obj_set_style_text_opa(lbl_aod_pet, LV_OPA_60, 0);
            lv_obj_set_style_text_font(lbl_aod_pet, &lv_font_montserrat_20, 0);
            lv_obj_align(lbl_aod_pet, LV_ALIGN_CENTER, 0, 56);
        }
        if (lbl_aod_time) {
            lv_label_set_text(lbl_aod_time, PwnRTC::getShortTimeString().c_str());
            lv_obj_set_style_text_color(lbl_aod_time, theme_accent_color, 0);
        }
        if (lbl_aod_date) lv_label_set_text(lbl_aod_date, PwnRTC::getDateString().c_str());
        lv_obj_clear_flag(screensaver_box, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (screensaver_box) lv_obj_add_flag(screensaver_box, LV_OBJ_FLAG_HIDDEN);
    }
}

bool PwnUI::isScreensaverActive() {
    return screensaver_active;
}

// ============================================================================
// Temas & Inicializacao Principal
// ============================================================================
void PwnUI::setTheme(UITheme theme) {
    current_ui_theme = theme;
    if (theme == THEME_MATRIX)       theme_accent_color = COLOR_GREEN;
    else if (theme == THEME_AMBER)   theme_accent_color = COLOR_AMBER;
    else if (theme == THEME_STEALTH) theme_accent_color = COLOR_WHITE;
    else { theme_accent_color = COLOR_CYAN; current_ui_theme = THEME_CYBERPUNK; }

    lv_color_t p = theme_accent_color;
    const char *th_name = (current_ui_theme == THEME_MATRIX)  ? "MATRIX"
                        : (current_ui_theme == THEME_AMBER)   ? "SOLAR ULTRA"
                        : (current_ui_theme == THEME_STEALTH) ? "STEALTH" : "CYBER NEON";

    FaceHandler::setColor(p);

    for (int i = 0; i < theme_n; i++) {
        lv_obj_t *o = theme_objs[i];
        if (!o || !lv_obj_is_valid(o)) continue;
        lv_obj_set_style_text_color(o, p, 0);
        lv_obj_set_style_border_color(o, p, 0);
    }

    if (arc_clock_sec) lv_obj_set_style_arc_color(arc_clock_sec, p, LV_PART_INDICATOR);
    if (slider_brightness) lv_obj_set_style_bg_color(slider_brightness, p, LV_PART_INDICATOR);
    if (lbl_clock_theme_badge) {
        char buf[36];
        snprintf(buf, sizeof(buf), "CHRONO :: %s", th_name);
        lv_label_set_text(lbl_clock_theme_badge, buf);
        lv_obj_set_style_text_color(lbl_clock_theme_badge, p, 0);
    }
    if (lbl_clock_date) lv_obj_set_style_text_color(lbl_clock_date, p, 0);
}

UITheme PwnUI::getTheme() { return current_ui_theme; }

void PwnUI::loadThemeFromConfig() {
    int saved_th = ConfigManager::getInstance()->getInt("disp_theme", (int)THEME_CYBERPUNK);
    if (saved_th < 0 || saved_th > 3) saved_th = 0;
    PwnUI::setTheme((UITheme)saved_th);
}

void PwnUI::saveThemeToConfig() {
    ConfigManager::getInstance()->set("disp_theme", (int64_t)current_ui_theme);
}

void PwnUI::nextTheme() {
    int th = ((int)current_ui_theme + 1) % 4;
    PwnUI::setTheme((UITheme)th);
    PwnUI::saveThemeToConfig();
    ConfigManager::getInstance()->save();
    AudioHandler::beep(2000 + th * 250, 35);
}

UITheme PwnUI::getNextTheme() {
    return (UITheme)(((int)current_ui_theme + 1) % 4);
}

void PwnUI::resetToDefaults() {
    ConfigManager::getInstance()->loadDefaults();
    ConfigManager::getInstance()->save();
    PwnUI::setTheme(THEME_CYBERPUNK);
    PwnPower::setBatteryCapacity(1500);
    PwnPower::setChargeCurrentMa(200);
    PwnPower::setPerformanceMode(2);
    PwnSleep::setDimTimeout(30);
    PwnSleep::setOffTimeout(60);
    PwnSleep::setDeepEnabled(true);
    PwnAttack::setAutoScan(false);
    PwnAttack::setScanInterval(10);
    PwnAttack::setPortalSSID("SENTINEL-LAB");
    BleBlue::clear();
    PwnBLE::clear();
    AudioHandler::setAmpPower(true);
    apply_brightness_val(200);
    update_timeout_pills(30);
    update_cpu_pills(2);
    PwnUI::reset_flag = true;
}

bool PwnUI::resetInProgress() {
    return PwnUI::reset_flag;
}

void PwnUI::init() {
    screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, COLOR_AMOLED_BG, 0);

    // Dynamic Island Floating Status Pill (354x34 @ y=2, Clicavel c/ ext_click_area)
    status_bar = lv_obj_create(screen);
    theme_follow(status_bar);
    lv_obj_set_size(status_bar, 354, 34);
    lv_obj_set_ext_click_area(status_bar, 8);
    lv_obj_align(status_bar, LV_ALIGN_TOP_MID, 0, 2);
    style_glass_card(status_bar, COLOR_CARD_BORDER, 17, 4);
    lv_obj_set_style_pad_hor(status_bar, 10, 0);
    lv_obj_set_flex_flow(status_bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(status_bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(status_bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(status_bar, [](lv_event_t *e) {
        (void)e;
        show_quick_dock();
    }, LV_EVENT_CLICKED, NULL);

    badge_mode = lv_obj_create(status_bar);
    theme_follow(badge_mode);
    lv_obj_set_size(badge_mode, 48, 22);
    lv_obj_set_style_bg_color(badge_mode, lv_color_hex(0x051E2E), 0);
    lv_obj_set_style_border_color(badge_mode, COLOR_CYAN, 0);
    lv_obj_set_style_border_width(badge_mode, 1, 0);
    lv_obj_set_style_radius(badge_mode, 11, 0);
    lv_obj_set_style_pad_all(badge_mode, 0, 0);
    lv_obj_clear_flag(badge_mode, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(badge_mode, LV_OBJ_FLAG_SCROLLABLE);
    lbl_mode = lv_label_create(badge_mode);
    lv_label_set_text(lbl_mode, "BLUE");
    lv_obj_set_style_text_color(lbl_mode, COLOR_CYAN, 0);
    lv_obj_set_style_text_font(lbl_mode, &lv_font_montserrat_12, 0);
    theme_follow(lbl_mode);
    lv_obj_center(lbl_mode);

    lbl_top_clock = lv_label_create(status_bar);
    lv_label_set_text(lbl_top_clock, "12:00");
    lv_obj_set_style_text_color(lbl_top_clock, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_top_clock, &lv_font_montserrat_14, 0);

    lbl_wifi = lv_label_create(status_bar);
    lv_label_set_text(lbl_wifi, LV_SYMBOL_WIFI " 0");
    lv_obj_set_style_text_color(lbl_wifi, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_wifi, &lv_font_montserrat_12, 0);

    lbl_ble = lv_label_create(status_bar);
    lv_label_set_text(lbl_ble, LV_SYMBOL_BLUETOOTH " 0");
    lv_obj_set_style_text_color(lbl_ble, COLOR_GREY, 0);
    lv_obj_set_style_text_font(lbl_ble, &lv_font_montserrat_12, 0);

    lbl_sd = lv_label_create(status_bar);
    lv_label_set_text(lbl_sd, LV_SYMBOL_SD_CARD);
    lv_obj_set_style_text_color(lbl_sd, COLOR_GREEN, 0);
    lv_obj_set_style_text_font(lbl_sd, &lv_font_montserrat_12, 0);

    lbl_battery = lv_label_create(status_bar);
    lv_label_set_text(lbl_battery, LV_SYMBOL_BATTERY_FULL " --%");
    lv_obj_set_style_text_color(lbl_battery, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(lbl_battery, &lv_font_montserrat_12, 0);

    lbl_temp = lv_label_create(status_bar);
    lv_label_set_text(lbl_temp, "");
    lv_obj_add_flag(lbl_temp, LV_OBJ_FLAG_HIDDEN);

    // Tileview com 10 Tiles
    tileview = lv_tileview_create(screen);
    lv_obj_set_size(tileview, 368, 410);
    lv_obj_align(tileview, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(tileview, COLOR_AMOLED_BG, 0);

    typedef void (*TileCreatorFn)(lv_obj_t *);
    static const TileCreatorFn kCreators[num_tiles] = {
        create_tile_pet,
        create_tile_wifi,
        create_tile_ble,
        create_tile_red,
        create_tile_capture,
        create_tile_hardware,
        create_tile_clock,
        create_tile_settings,
        create_tile_ir_remote,
        create_tile_ir_copy
    };
    for (int i = 0; i < num_tiles; i++) {
        lv_obj_t *t = lv_tileview_add_tile(tileview, i, 0, LV_DIR_HOR);
        lv_obj_set_style_bg_color(t, COLOR_AMOLED_BG, 0);
        kCreators[i](t);
    }

    // Indicador de paginas na base
    dots_row = lv_obj_create(screen);
    lv_obj_remove_style_all(dots_row);
    lv_obj_set_size(dots_row, 368, 12);
    lv_obj_align(dots_row, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_set_flex_flow(dots_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dots_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(dots_row, 6, 0);
    lv_obj_clear_flag(dots_row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(dots_row, LV_OBJ_FLAG_CLICKABLE);
    for (int i = 0; i < num_tiles; i++) {
        page_dots[i] = lv_obj_create(dots_row);
        lv_obj_set_size(page_dots[i], 6, 6);
        lv_obj_set_style_radius(page_dots[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(page_dots[i], COLOR_GREY, 0);
        lv_obj_set_style_bg_opa(page_dots[i], LV_OPA_40, 0);
        lv_obj_set_style_border_width(page_dots[i], 0, 0);
        lv_obj_clear_flag(page_dots[i], LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(page_dots[i], LV_OBJ_FLAG_CLICKABLE);
    }

    loadThemeFromConfig();
    set_tile_animations(0);
    showBootSplash();

    Serial.println("[PwnUI] Hyper-AMOLED Smartwatch OS 3.0 inicializado!");
}

static void sync_active_tile_dots() {
    if (!tileview) return;
    lv_obj_t *act = lv_tileview_get_tile_active(tileview);
    if (act) {
        int32_t idx = lv_obj_get_index(act);
        if (idx >= 0 && idx < num_tiles) current_tile = idx;
    }
    if (current_tile != last_active_tile) {
        last_active_tile = current_tile;
        set_tile_animations(current_tile);
    }
    for (int i = 0; i < num_tiles; i++) {
        if (!page_dots[i]) continue;
        bool on = (i == current_tile);
        lv_obj_set_size(page_dots[i], on ? 14 : 6, 6);
        lv_obj_set_style_bg_color(page_dots[i], on ? theme_accent_color : COLOR_GREY, 0);
        lv_obj_set_style_bg_opa(page_dots[i], on ? LV_OPA_COVER : LV_OPA_40, 0);
    }
}

// ============================================================================
// PwnUI::update() — Atualiza barra superior + tile ativo
// ============================================================================
void PwnUI::update() {
    uint32_t now = millis();
    if (now - last_update < 250) return;
    last_update = now;

    sync_active_tile_dots();
    updateStatusBar();

    if (screensaver_active) {
        if (lbl_aod_time) lv_label_set_text(lbl_aod_time, PwnRTC::getShortTimeString().c_str());
        if (lbl_aod_date) lv_label_set_text(lbl_aod_date, PwnRTC::getDateString().c_str());
        if (lbl_aod_pet)  lv_label_set_text(lbl_aod_pet, FaceHandler::getFaceAscii());
        return;
    }

    if (current_tile == 0) {
        updatePetStats();
    }
    else if (current_tile == 1) {
        int ap_n = WiFiTools::getAPCount();
        char buf[32];
        if (lbl_ap_count_big) {
            snprintf(buf, sizeof(buf), "APs: %d", ap_n);
            lv_label_set_text(lbl_ap_count_big, buf);
        }
        int open_n = 0;
        int ch_counts[13] = {0};
        for (int i = 0; i < ap_n; i++) {
            SniffedDevice d = WiFiTools::getAP(i);
            if (d.encryption == 0) open_n++;
            if (d.channel >= 1 && d.channel <= 13) ch_counts[d.channel - 1]++;
        }
        if (lbl_wifi_open) {
            snprintf(buf, sizeof(buf), "Open: %d", open_n);
            lv_label_set_text(lbl_wifi_open, buf);
        }
        if (lbl_wifi_frames) {
            snprintf(buf, sizeof(buf), "Frames: %u", (unsigned)WiFiTools::frames_captured);
            lv_label_set_text(lbl_wifi_frames, buf);
        }
        if (lbl_wifi_eapol) {
            snprintf(buf, sizeof(buf), "EAPOL: %u", (unsigned)WiFiTools::eapol_count);
            lv_label_set_text(lbl_wifi_eapol, buf);
        }
        if (lbl_wifi_espnow) {
            snprintf(buf, sizeof(buf), "ESP-NOW: %d", EspNowScan::count());
            lv_label_set_text(lbl_wifi_espnow, buf);
        }
        for (int ch = 0; ch < 13; ch++) {
            if (spec_bars[ch]) {
                lv_bar_set_value(spec_bars[ch], constrain(1 + ch_counts[ch] * 3, 1, 10), LV_ANIM_OFF);
            }
        }
        lv_obj_t *blips[3] = {radar_blip1, radar_blip2, radar_blip3};
        for (int b = 0; b < 3; b++) {
            if (!blips[b]) continue;
            if (b < ap_n) {
                SniffedDevice d = WiFiTools::getAP(b);
                int dist = constrain((-d.rssi - 30) * 48 / 65, 8, 52);
                int angle_idx = (d.channel * 29 + b * 110) % 360;
                int bx = (angle_idx < 180 ? 1 : -1) * ((dist * ((angle_idx % 90) + 15)) / 105);
                int by = ((angle_idx % 2 == 0) ? 1 : -1) * ((dist * (90 - (angle_idx % 90))) / 105);
                lv_obj_align(blips[b], LV_ALIGN_CENTER, bx, by);
                lv_obj_clear_flag(blips[b], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(blips[b], LV_OBJ_FLAG_HIDDEN);
            }
        }
        for (int i = 0; i < 4; i++) {
            if (!lbl_ap_rows[i]) continue;
            if (i < ap_n) {
                SniffedDevice dev = WiFiTools::getAP(i);
                char nm[19];
                strncpy(nm, dev.ssid.length() ? dev.ssid.c_str() : "(oculta)", sizeof(nm) - 1);
                nm[sizeof(nm) - 1] = 0;
                bool open = (dev.encryption == 0);
                char row[52];
                snprintf(row, sizeof(row), "%-18s %3ddBm CH%-2d %s",
                         nm, dev.rssi, dev.channel, open ? "OPEN" : "");
                lv_label_set_text(lbl_ap_rows[i], row);
                lv_obj_set_style_text_color(lbl_ap_rows[i], open ? COLOR_GREEN : COLOR_WHITE, 0);
            } else {
                lv_label_set_text(lbl_ap_rows[i], "");
            }
        }
        if (lbl_wifi_scan_state) {
            bool on = WiFiTools::isSniffing();
            bool hop = WiFiTools::channelHopEnabled();
            if (!on) {
                lv_label_set_text(lbl_wifi_scan_state, "PARADO");
                lv_obj_set_style_text_color(lbl_wifi_scan_state, COLOR_RED, 0);
            } else if (hop) {
                lv_label_set_text(lbl_wifi_scan_state, "HOP 1..13");
                lv_obj_set_style_text_color(lbl_wifi_scan_state, COLOR_GREEN, 0);
            } else {
                char cbuf[20];
                snprintf(cbuf, sizeof(cbuf), "FIXO CH %d", WiFiTools::current_channel);
                lv_label_set_text(lbl_wifi_scan_state, cbuf);
                lv_obj_set_style_text_color(lbl_wifi_scan_state, COLOR_AMBER, 0);
            }
        }
        if (lbl_sniff_state) {
            lv_label_set_text(lbl_sniff_state, WiFiTools::isSniffing() ? "Sniffer: ON" : "Sniffer: OFF");
        }
    }
    else if (current_tile == 2) {
        char buf[32];
        if (lbl_ble_total) {
            snprintf(buf, sizeof(buf), "Total BLE: %d", BleBlue::count());
            lv_label_set_text(lbl_ble_total, buf);
        }
        if (lbl_ble_apple) {
            int a = BleBlue::countVendor(VND_APPLE_CONTINUITY) + BleBlue::countVendor(VND_APPLE_FINDMY)
                  + BleBlue::countVendor(VND_AIRPODS) + BleBlue::countVendor(VND_IBEACON);
            snprintf(buf, sizeof(buf), "Apple/FindMy: %d", a);
            lv_label_set_text(lbl_ble_apple, buf);
        }
        if (lbl_ble_flipper) {
            snprintf(buf, sizeof(buf), "Flipper Zero: %d", BleBlue::countVendor(VND_FLIPPER));
            lv_label_set_text(lbl_ble_flipper, buf);
        }
        if (lbl_ble_tags) {
            snprintf(buf, sizeof(buf), "Trackers/Tile: %d", BleBlue::countVendor(VND_TILE));
            lv_label_set_text(lbl_ble_tags, buf);
        }
        if (lbl_ble_hid) {
            snprintf(buf, sizeof(buf), "HID / Keyb: %d", BleBlue::countHid());
            lv_label_set_text(lbl_ble_hid, buf);
        }
        for (int i = 0; i < 3; i++) {
            if (!lbl_ble_rows[i]) continue;
            const BleDevice *dv = BleBlue::get(i);
            if (dv && dv->used) {
                const char *src = (dv->ad.has_name && dv->ad.name[0]) ? dv->ad.name
                                                                      : bleVendorName(dv->ad.vendor);
                char nm[18];
                strncpy(nm, src, sizeof(nm) - 1);
                nm[sizeof(nm) - 1] = 0;
                bool is_fox = BleIds::foxhuntActive() && memcmp(BleIds::foxhuntTarget(), dv->addr, 6) == 0;
                char row[48];
                snprintf(row, sizeof(row), "%s%-16s %4ddBm", is_fox ? "» " : "  ", nm, dv->rssi);
                lv_label_set_text(lbl_ble_rows[i], row);
                lv_obj_set_style_text_color(lbl_ble_rows[i], is_fox ? COLOR_AMBER : COLOR_CYAN, 0);
            } else {
                lv_label_set_text(lbl_ble_rows[i], "");
            }
        }
        if (arc_foxhunt && lbl_foxhunt_rssi) {
            if (BleIds::foxhuntActive()) {
                int r = BleIds::foxhuntRssi();
                int val = constrain(((r + 100) * 100) / 70, 0, 100);
                lv_arc_set_value(arc_foxhunt, val);
                char fb[16];
                snprintf(fb, sizeof(fb), "%d dBm", r);
                lv_label_set_text(lbl_foxhunt_rssi, fb);
            } else {
                lv_arc_set_value(arc_foxhunt, 0);
                lv_label_set_text(lbl_foxhunt_rssi, "inativo");
            }
        }
    }
    else if (current_tile == 3) {
        char buf[48];
        bool armed = RedGate::isArmed();
        if (lbl_arm_title) {
            lv_label_set_text(lbl_arm_title, armed ? "GATE: ARMADO (RED LAB)" : "GATE: MODO BLUE (Seguro)");
            lv_obj_set_style_text_color(lbl_arm_title, armed ? COLOR_RED : COLOR_GREEN, 0);
        }
        if (lbl_arm_subtitle) {
            snprintf(buf, sizeof(buf), "Allowlist: %d BSSIDs • Termico: %s",
                     RedGate::allowlistCount(), RedGate::thermalOk() ? "OK" : "ALERTA");
            lv_label_set_text(lbl_arm_subtitle, buf);
        }
        if (lbl_portal_state) {
            bool on = EvilPortal::isActive();
            snprintf(buf, sizeof(buf), "%s (%d creds)", on ? "ATIVO" : "PARADO", EvilPortal::getCredentialCount());
            lv_label_set_text(lbl_portal_state, buf);
            lv_obj_set_style_text_color(lbl_portal_state, on ? COLOR_GREEN : COLOR_CYAN, 0);
        }
        if (lbl_deauth_state) {
            bool on = Deauth::isActive();
            if (on) snprintf(buf, sizeof(buf), "ATIVO (%ds)", Deauth::secondsRemaining());
            else    snprintf(buf, sizeof(buf), "PARADO (%d tx)", Deauth::framesSent());
            lv_label_set_text(lbl_deauth_state, buf);
        }
        if (lbl_espnow_info) {
            snprintf(buf, sizeof(buf), "%d peers vistos", EspNowScan::count());
            lv_label_set_text(lbl_espnow_info, buf);
        }
        if (lbl_wps_info) {
            snprintf(buf, sizeof(buf), "%d ON / %d LOCK", WpsBlue::countWpsOn(), WpsBlue::countWpsLocked());
            lv_label_set_text(lbl_wps_info, buf);
        }
    }
    else if (current_tile == 4) {
        if (now - s_sd_cache_ms >= 10000 || s_sd_cache_ms == 0) {
            s_sd_cache_ms = now;
            if (SD_MMC.cardType() != CARD_NONE && SD_MMC.totalBytes() > 0) {
                uint64_t tot = SD_MMC.totalBytes(), used = SD_MMC.usedBytes();
                s_sd_used_mb = (uint32_t)(used >> 20);
                s_sd_tot_mb  = (uint32_t)(tot >> 20);
                s_sd_pct     = (int)(used * 100 / tot);
                s_sd_ok      = true;
            } else {
                s_sd_ok = false;
            }
        }
        if (lbl_sd_space && bar_sd_space) {
            if (s_sd_ok) {
                char b[48];
                snprintf(b, sizeof(b), "SD_MMC: %u / %u MB (%d%%)",
                         (unsigned)s_sd_used_mb, (unsigned)s_sd_tot_mb, s_sd_pct);
                lv_label_set_text(lbl_sd_space, b);
                lv_bar_set_value(bar_sd_space, s_sd_pct, LV_ANIM_OFF);
            } else {
                lv_label_set_text(lbl_sd_space, "SD_MMC: Cartao ausente");
                lv_bar_set_value(bar_sd_space, 0, LV_ANIM_OFF);
            }
        }
        if (lbl_handshakes_big) {
            char buf[36];
            snprintf(buf, sizeof(buf), "%u HANDSHAKES", (unsigned)WiFiTools::eapol_count);
            lv_label_set_text(lbl_handshakes_big, buf);
        }
        if (lbl_pcap_console) {
            char cb[220];
            snprintf(cb, sizeof(cb),
                     "[+] Frames 802.11: %u\n"
                     "[+] Handshakes EAPOL: %u\n"
                     "[i] Sniffer: %s (CH %d)\n"
                     "[i] Portal Creds: %d\n"
                     "[*] PCAP: %s",
                     (unsigned)WiFiTools::frames_captured,
                     (unsigned)WiFiTools::eapol_count,
                     WiFiTools::isSniffing() ? "ATIVO" : "PARADO",
                     WiFiTools::current_channel,
                     EvilPortal::getCredentialCount(),
                     WiFiTools::pcap_path.length() ? WiFiTools::pcap_path.c_str() : "/capturas/aguardando.pcap");
            lv_label_set_text(lbl_pcap_console, cb);
        }
    }
    else if (current_tile == 5) {
        if (arc_battery) {
            int pct = PwnPower::getBatteryPercent();
            lv_arc_set_value(arc_battery, pct);
            if (lbl_arc_battery) {
                char buf[16];
                snprintf(buf, sizeof(buf), "%d%%", pct);
                lv_label_set_text(lbl_arc_battery, buf);
            }
        }
        if (arc_temp) {
            float temp = PwnPower::getTemperature();
            lv_arc_set_value(arc_temp, constrain((int)temp, 20, 85));
            if (lbl_arc_temp) {
                char buf[16];
                snprintf(buf, sizeof(buf), "%.0fC", temp);
                lv_label_set_text(lbl_arc_temp, buf);
            }
        }
        if (arc_ram && lbl_arc_ram) {
            uint32_t tot_heap = ESP.getHeapSize();
            uint32_t free_heap = ESP.getFreeHeap();
            int ram_pct = (tot_heap > 0) ? (int)(((tot_heap - free_heap) * 100) / tot_heap) : 50;
            lv_arc_set_value(arc_ram, constrain(ram_pct, 0, 100));
            char rbuf[16];
            snprintf(rbuf, sizeof(rbuf), "%d%%", ram_pct);
            lv_label_set_text(lbl_arc_ram, rbuf);
        }
        float ax = 0, ay = 0, az = 0;
        if (UI_getAccel(ax, ay, az)) {
            int bx = constrain((int)(ax * 32.0f), -26, 26);
            int by = constrain((int)(ay * 26.0f), -20, 20);
            if (horizon_bubble) lv_obj_align(horizon_bubble, LV_ALIGN_CENTER, bx, by - 2);
            if (lbl_imu_angles) {
                char b[44];
                snprintf(b, sizeof(b), "PITCH: %+.0f°   ROLL: %+.0f°   G: %.1f",
                         ax * 90.0f, ay * 90.0f, (double)az);
                lv_label_set_text(lbl_imu_angles, b);
            }
        }
        if (lbl_pmu_info) {
            char pbuf[96];
            snprintf(pbuf, sizeof(pbuf), "%.2fV • %s • PSRAM Livre: %u KB",
                     PwnPower::pmu_ok ? PwnPower::getBatteryVoltage() : 0.0f,
                     PwnPower::isCharging() ? "Carregando" : (PwnPower::last_vbus ? "USB-C" : "Bateria"),
                     (unsigned)(ESP.getFreePsram() >> 10));
            lv_label_set_text(lbl_pmu_info, pbuf);
        }
    }
    else if (current_tile == 6) {
        if (lbl_clock_time) {
            lv_label_set_text(lbl_clock_time, PwnRTC::getShortTimeString().c_str());
        }
        if (lbl_clock_date) {
            lv_label_set_text(lbl_clock_date, PwnRTC::getDateString().c_str());
        }
        time_t rawtime = time(nullptr);
        struct tm ti = {};
        localtime_r(&rawtime, &ti);
        if (arc_clock_sec) {
            int sec_angle = (ti.tm_sec * 360) / 60;
            lv_arc_set_angles(arc_clock_sec, 0, max(4, sec_angle));
        }
        int bat_pct = PwnPower::getBatteryPercent();
        if (arc_clock_bat) {
            lv_arc_set_value(arc_clock_bat, bat_pct);
        }
        if (lbl_clock_sec_pill) {
            char sbuf[28];
            snprintf(sbuf, sizeof(sbuf), ":%02d • %u MHz", ti.tm_sec, (unsigned)getCpuFrequencyMhz());
            lv_label_set_text(lbl_clock_sec_pill, sbuf);
        }
        if (lbl_wf_comp_bat) {
            char bbuf[32];
            snprintf(bbuf, sizeof(bbuf), "%sBAT %d%% • %.0f°C",
                     PwnPower::isCharging() ? "⚡ " : "", bat_pct, (double)PwnPower::getTemperature());
            lv_label_set_text(lbl_wf_comp_bat, bbuf);
        }
        if (lbl_wf_comp_rf) {
            char rbuf[44];
            snprintf(rbuf, sizeof(rbuf), "WIFI:%d   BLE:%d   EAPOL:%u",
                     WiFiTools::getAPCount(), BleBlue::count(), (unsigned)WiFiTools::eapol_count);
            lv_label_set_text(lbl_wf_comp_rf, rbuf);
        }
        if (lbl_clock_pet_badge) {
            char p_buf[64];
            snprintf(p_buf, sizeof(p_buf), "%s %s • Lv.%u (%s) • " LV_SYMBOL_SETTINGS " Ajustes",
                     PwnPet::stats.name.c_str(), FaceHandler::getFaceAscii(),
                     (unsigned)PwnPet::stats.level, PwnPet::getStageName());
            lv_label_set_text(lbl_clock_pet_badge, p_buf);
        }
    }
    else if (current_tile == 7) {
        refresh_cfg_rtc_preview();
    }
    else if (current_tile == 8 || current_tile == 9) {
        ir_update_labels();
    }
}

void PwnUI::nextTile() {
    if (current_tile < num_tiles - 1) {
        setTile(current_tile + 1);
    }
}

void PwnUI::prevTile() {
    if (current_tile > 0) {
        setTile(current_tile - 1);
    }
}

int PwnUI::getCurrentTile() { return current_tile; }

void PwnUI::setTile(int tile) {
    if (tile >= 0 && tile < num_tiles) {
        current_tile = tile;
        lv_tileview_set_tile_by_index(tileview, current_tile, 0, LV_ANIM_ON);
        sync_active_tile_dots();
    }
}

void PwnUI::showNotification(const char* msg, uint32_t color) {
    alert_destroy();
    active_alert = lv_obj_create(lv_screen_active());
    lv_obj_set_size(active_alert, 320, LV_SIZE_CONTENT);
    style_glass_card(active_alert, lv_color_hex(color), 18, 16);
    lv_obj_set_style_border_width(active_alert, 2, 0);
    lv_obj_set_flex_flow(active_alert, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(active_alert, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(active_alert, 14, 0);
    lv_obj_center(active_alert);

    lv_obj_t *lbl = lv_label_create(active_alert);
    lv_label_set_text(lbl, msg ? msg : "");
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, 284);
    lv_obj_set_style_text_color(lbl, lv_color_hex(color), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *ok = make_touch_btn(active_alert, "ENTENDIDO", 136, 44,
                                  COLOR_DARK_GREY, lv_color_hex(color), &lv_font_montserrat_14, alert_ok_cb);
    (void)ok;

    alert_timer = lv_timer_create(alert_auto_close_cb, 6000, NULL);
}

void PwnUI::showAlert(const char* msg, uint32_t color) {
    showNotification(msg, color);
}

void PwnUI::showToast(const char* msg) {
    if (active_toast && lv_obj_is_valid(active_toast)) lv_obj_del(active_toast);
    active_toast = nullptr;
    if (toast_timer) { lv_timer_del(toast_timer); toast_timer = nullptr; }

    active_toast = lv_obj_create(lv_screen_active());
    lv_obj_set_size(active_toast, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    style_glass_card(active_toast, theme_accent_color, 14, 10);
    lv_obj_clear_flag(active_toast, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(active_toast, LV_ALIGN_BOTTOM_MID, 0, -24);
    lv_obj_t *tlbl = lv_label_create(active_toast);
    lv_label_set_text(tlbl, msg ? msg : "");
    lv_obj_set_style_text_color(tlbl, COLOR_WHITE, 0);
    lv_obj_set_style_text_font(tlbl, &lv_font_montserrat_12, 0);
    toast_timer = lv_timer_create(toast_auto_delete_cb, 2400, NULL);
}

void PwnUI::updateStatusBar() {
    if (!status_bar) return;

    if (lbl_top_clock) {
        lv_label_set_text(lbl_top_clock, PwnRTC::getShortTimeString().c_str());
    }

    int pct = PwnPower::getBatteryPercent();
    bool charging = PwnPower::isCharging();
    char buf[32];
    const char *bat_sym = LV_SYMBOL_BATTERY_FULL;
    if (pct < 20)      bat_sym = LV_SYMBOL_BATTERY_EMPTY;
    else if (pct < 45) bat_sym = LV_SYMBOL_BATTERY_1;
    else if (pct < 70) bat_sym = LV_SYMBOL_BATTERY_2;
    else if (pct < 90) bat_sym = LV_SYMBOL_BATTERY_3;

    snprintf(buf, sizeof(buf), "%s%s %d%%", charging ? LV_SYMBOL_CHARGE : "", bat_sym, pct);
    lv_label_set_text(lbl_battery, buf);
    lv_obj_set_style_text_color(lbl_battery, pct > 20 ? COLOR_WHITE : COLOR_RED, 0);

    int ap_count = WiFiTools::getAPCount();
    snprintf(buf, sizeof(buf), LV_SYMBOL_WIFI " %d", ap_count);
    lv_label_set_text(lbl_wifi, buf);
    lv_obj_set_style_text_color(lbl_wifi, ap_count > 0 ? COLOR_GREEN : COLOR_GREY, 0);

    int ble_count = BleBlue::count();
    snprintf(buf, sizeof(buf), LV_SYMBOL_BLUETOOTH " %d", ble_count);
    lv_label_set_text(lbl_ble, buf);
    lv_obj_set_style_text_color(lbl_ble, ble_count > 0 ? COLOR_CYAN : COLOR_GREY, 0);

    if (lbl_sd) {
        bool sd_mounted = (SD_MMC.cardType() != CARD_NONE);
        lv_obj_set_style_text_color(lbl_sd, sd_mounted ? COLOR_GREEN : COLOR_RED, 0);
    }

    bool armed = RedGate::isArmed();
    if (armed) {
        lv_label_set_text(lbl_mode, "RED");
        lv_obj_set_style_text_color(lbl_mode, COLOR_RED, 0);
        lv_obj_set_style_border_color(badge_mode, COLOR_RED, 0);
    } else {
        lv_label_set_text(lbl_mode, "BLUE");
        lv_obj_set_style_text_color(lbl_mode, theme_accent_color, 0);
        lv_obj_set_style_border_color(badge_mode, theme_accent_color, 0);
    }
}

void PwnUI::updateBattery(int pct, bool charging) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%s %d%%", charging ? LV_SYMBOL_CHARGE : LV_SYMBOL_BATTERY_FULL, pct);
    if (lbl_battery) lv_label_set_text(lbl_battery, buf);
}

void PwnUI::updateWiFi(bool connected, int ap_count) {
    char buf[24];
    snprintf(buf, sizeof(buf), LV_SYMBOL_WIFI " %d", ap_count);
    if (lbl_wifi) {
        lv_label_set_text(lbl_wifi, buf);
        lv_obj_set_style_text_color(lbl_wifi, connected ? COLOR_GREEN : COLOR_GREY, 0);
    }
}

void PwnUI::updateBLE(int count) {
    char buf[24];
    snprintf(buf, sizeof(buf), LV_SYMBOL_BLUETOOTH " %d", count);
    if (lbl_ble) lv_label_set_text(lbl_ble, buf);
}

void PwnUI::updateClock(const char* time_str) {
    if (!time_str || !time_str[0]) return;
    if (lbl_clock_time) lv_label_set_text(lbl_clock_time, time_str);
    if (lbl_top_clock)  lv_label_set_text(lbl_top_clock, time_str);
}

void PwnUI::updatePetStats() {
    if (!lbl_pet_name) return;

    lv_label_set_text(lbl_pet_name, PwnPet::stats.name.c_str());

    char buf[40];
    snprintf(buf, sizeof(buf), "LVL %u", (unsigned)PwnPet::stats.level);
    lv_label_set_text(lbl_pet_lvl, buf);
    lv_label_set_text(lbl_pet_stage, PwnPet::getStageName());

    uint16_t xp_curr = PwnPet::xpInCurrentLevel();
    uint16_t xp_need = PwnPet::xpForNextLevel();
    int xp_pct = (xp_need > 0) ? ((int)xp_curr * 100) / (int)xp_need : 0;
    snprintf(buf, sizeof(buf), "XP: %u / %u", (unsigned)xp_curr, (unsigned)xp_need);
    lv_label_set_text(lbl_xp_val, buf);
    if (bar_xp) lv_bar_set_value(bar_xp, constrain(xp_pct, 0, 100), LV_ANIM_ON);

    if (lbl_btn_care) {
        int c_cd = PwnPet::getCareCooldownSec();
        if (c_cd > 0) {
            snprintf(buf, sizeof(buf), "♥ %ds", c_cd);
            lv_label_set_text(lbl_btn_care, buf);
        } else {
            lv_label_set_text(lbl_btn_care, "Carinho");
        }
    }
    if (lbl_btn_feed) {
        int f_cd = PwnPet::getFeedCooldownSec();
        if (PwnPet::stats.hunger >= 95) {
            lv_label_set_text(lbl_btn_feed, "Cheio!");
        } else if (f_cd > 0) {
            snprintf(buf, sizeof(buf), "⏳ %ds", f_cd);
            lv_label_set_text(lbl_btn_feed, buf);
        } else {
            lv_label_set_text(lbl_btn_feed, "Nham");
        }
    }
    if (lbl_btn_play) {
        int p_cd = PwnPet::getPlayCooldownSec();
        if (p_cd > 0) {
            snprintf(buf, sizeof(buf), "★ %ds", p_cd);
            lv_label_set_text(lbl_btn_play, buf);
        } else {
            lv_label_set_text(lbl_btn_play, "Brincar");
        }
    }

    snprintf(buf, sizeof(buf), "Energia: %u%%", (unsigned)PwnPet::stats.hunger);
    lv_label_set_text(lbl_hunger_val, buf);
    if (bar_hunger) lv_bar_set_value(bar_hunger, PwnPet::stats.hunger, LV_ANIM_ON);

    snprintf(buf, sizeof(buf), "Humor: %u%%", (unsigned)PwnPet::stats.happiness);
    lv_label_set_text(lbl_happiness_val, buf);
    if (bar_happiness) lv_bar_set_value(bar_happiness, PwnPet::stats.happiness, LV_ANIM_ON);

    snprintf(buf, sizeof(buf), "%u", (unsigned)PwnPet::stats.total_handshakes);
    lv_label_set_text(lbl_shakes_val, buf);

    if (lbl_pet_speech) {
        const char* custom_sp = PwnPet::getCustomSpeech();
        if (custom_sp) {
            lv_label_set_text(lbl_pet_speech, custom_sp);
        } else {
            char sp[68];
            if (PwnPower::isCharging()) {
                snprintf(sp, sizeof(sp), "» Chupando elétrons do USB-C (%d%%)! ⚡", PwnPower::getBatteryPercent());
            } else if (WiFiTools::eapol_count > 0) {
                snprintf(sp, sizeof(sp), "» Nham! %u handshake(s) EAPOL no papo!", (unsigned)WiFiTools::eapol_count);
            } else if (PwnPet::stats.hunger < 30) {
                snprintf(sp, sizeof(sp), "» Barriga roncando em 2.4GHz... Me da Nham!");
            } else if (WiFiTools::isSniffing()) {
                snprintf(sp, sizeof(sp), "» Farejando %d APs e %d sinais BLE!", WiFiTools::getAPCount(), BleBlue::count());
            } else {
                static const char* kIdleLines[5] = {
                    "» Toque nos meus olhos, nariz ou balao!",
                    "» Segure o dedo no visor p/ Festa Cyber!",
                    "» Sacuda o aparelho p/ me deixar tontinho!",
                    "» Bip bop! Que dia lindo p/ capturar pacotes!",
                    "» Toque rapido 3x no visor p/ fazer cocegas!"
                };
                snprintf(sp, sizeof(sp), "%s", kIdleLines[(millis() / 7000) % 5]);
            }
            lv_label_set_text(lbl_pet_speech, sp);
        }
    }
}
