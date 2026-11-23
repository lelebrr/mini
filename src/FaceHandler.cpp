#include "FaceHandler.h"
#include "core/PwnPet.h"
#include "core/PwnUI.h"
#include "AudioHandler.h"
#include <math.h>
#include <lvgl.h>

extern bool UI_getAccel(float &x, float &y, float &z);

#define COLOR_CYBER_BLUE   lv_color_hex(0x00F5FF)
#define COLOR_CYBER_GREEN  lv_color_hex(0x00FF88)
#define COLOR_CYBER_AMBER  lv_color_hex(0xFFB800)
#define COLOR_CYBER_RED    lv_color_hex(0xFF2A6D)
#define COLOR_CYBER_PURPLE lv_color_hex(0xC026D3)
#define COLOR_CYBER_PINK   lv_color_hex(0xFF55B8)
#define COLOR_CYBER_DARK   lv_color_hex(0x060A12)
#define COLOR_PUPIL_DARK   lv_color_hex(0x030509)
#define COLOR_BLUSH        lv_color_hex(0xFF2A85)
#define COLOR_WHITE        lv_color_hex(0xFFFFFF)

static lv_obj_t *face_box = nullptr;
static lv_obj_t *visor_inner = nullptr;
static lv_obj_t *ear_l = nullptr;
static lv_obj_t *ear_r = nullptr;
static lv_obj_t *eye_l = nullptr;
static lv_obj_t *eye_r = nullptr;
static lv_obj_t *pupil_l = nullptr;
static lv_obj_t *pupil_r = nullptr;
static lv_obj_t *highlight_l = nullptr;
static lv_obj_t *highlight_r = nullptr;
static lv_obj_t *highlight2_l = nullptr;
static lv_obj_t *highlight2_r = nullptr;
static lv_obj_t *eyebrow_l = nullptr;
static lv_obj_t *eyebrow_r = nullptr;
static lv_obj_t *blush_l = nullptr;
static lv_obj_t *blush_r = nullptr;
static lv_obj_t *mouth_lbl = nullptr;
static lv_obj_t *reaction_lbl = nullptr;
static lv_obj_t *hud_tag_lbl = nullptr;
static lv_obj_t *sunglasses_bar = nullptr;
static lv_obj_t *laser_scan_bar = nullptr;
static lv_obj_t *fly_bug_lbl = nullptr;
static lv_obj_t *crown_lbl = nullptr;

// Partículas flutuantes (corações, estrelas, notas musicais, raios)
static const int kMaxParticles = 3;
static lv_obj_t *particle_lbls[kMaxParticles] = {nullptr, nullptr, nullptr};
static int s_next_particle = 0;

// Elementos de Evolução / Skins
static lv_obj_t *antenna_l = nullptr;
static lv_obj_t *antenna_tip_l = nullptr;
static lv_obj_t *antenna_r = nullptr;
static lv_obj_t *antenna_tip_r = nullptr;
static lv_obj_t *reticle_ring = nullptr;
static lv_obj_t *egg_shell = nullptr;
static lv_obj_t *egg_crack1 = nullptr;
static lv_obj_t *egg_crack2 = nullptr;
static lv_obj_t *level_up_banner = nullptr;

static String current_face = FACE_NORMAL;
static int current_skin = 1;
static bool face_enabled = true;
static int anim_speed_pct = 100;
static uint32_t last_blink_time = 0;
static uint32_t blink_interval = 3200;
static uint32_t last_saccade_time = 0;
static uint32_t last_micro_time = 0;
static uint32_t last_breath_ms = 0;
static uint32_t s_temp_face_until_ms = 0;
static uint32_t s_bug_active_until_ms = 0;
static uint32_t s_last_tap_ms = 0;
static int s_tap_combo = 0;

static int s_target_px = 0;
static int s_target_py = 0;
static float s_curr_px = 0.0f;
static float s_curr_py = 0.0f;
static int s_brow_l_target_y = 0;
static int s_brow_r_target_y = 0;

static void anim_eye_height_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_set_height((lv_obj_t *)var, v);
}

static void anim_translate_y_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_set_style_translate_y((lv_obj_t *)var, v, 0);
}

static void anim_translate_x_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_set_style_translate_x((lv_obj_t *)var, v, 0);
}

static void anim_scan_x_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_set_x((lv_obj_t *)var, v);
}

static void anim_banner_opa_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_t *obj = (lv_obj_t *)var;
    lv_obj_set_style_opa(obj, (lv_opa_t)v, 0);
    if (v <= 5) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_opa(obj, LV_OPA_COVER, 0);
    }
}

static void anim_particle_y_cb(void *var, int32_t v) {
    if (!var) return;
    lv_obj_t *obj = (lv_obj_t *)var;
    lv_obj_set_style_translate_y(obj, v, 0);
    // Fade out near top of travel (-42..0)
    int opa = constrain(255 + (v * 5), 0, 255);
    lv_obj_set_style_opa(obj, (lv_opa_t)opa, 0);
    if (v <= -40) {
        lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

void FaceHandler::spawnParticle(const char* sym, lv_color_t col) {
    if (!face_box || !sym) return;
    lv_obj_t *p = particle_lbls[s_next_particle];
    s_next_particle = (s_next_particle + 1) % kMaxParticles;
    if (!p) return;

    lv_anim_delete(p, anim_particle_y_cb);
    lv_label_set_text(p, sym);
    lv_obj_set_style_text_color(p, col, 0);
    lv_obj_set_style_opa(p, LV_OPA_COVER, 0);
    int rx = random(-110, 111);
    int ry = random(-15, 25);
    lv_obj_align(p, LV_ALIGN_CENTER, rx, ry);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_HIDDEN);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, p);
    lv_anim_set_values(&a, 0, -44);
    lv_anim_set_duration(&a, 750 + random(0, 250));
    lv_anim_set_exec_cb(&a, anim_particle_y_cb);
    lv_anim_start(&a);
}

static void on_face_long_pressed(lv_event_t *e) {
    (void)e;
    FaceHandler::triggerDance();
    PwnPet::setCustomSpeech("» ♪ Modo Festa Cyber! Danca comigo! ♪", 6000);
    PwnUI::updatePetStats();
}

static void on_face_clicked(lv_event_t *e) {
    (void)e;
    uint32_t now = millis();

    // Detectar combo de toques rápidos (Cócegas!)
    if (now - s_last_tap_ms < 800) {
        s_tap_combo++;
    } else {
        s_tap_combo = 1;
    }
    s_last_tap_ms = now;

    // Descobrir onde o usuário tocou no visor (olho esq, olho dir, nariz/boca)
    lv_point_t pt = {0, 0};
    lv_indev_t *indev = lv_indev_get_act();
    int rel_x = 0;
    int rel_y = 0;
    if (indev && face_box) {
        lv_indev_get_point(indev, &pt);
        lv_area_t coords;
        lv_obj_get_coords(face_box, &coords);
        int cx = (coords.x1 + coords.x2) / 2;
        int cy = (coords.y1 + coords.y2) / 2;
        rel_x = pt.x - cx;
        rel_y = pt.y - cy;
    }

    // Combo de cócegas (3+ toques rápidos)
    if (s_tap_combo >= 3) {
        s_tap_combo = 0;
        int cd = 0;
        PwnPet::tryCare(cd);
        FaceHandler::triggerTickle();
        PwnPet::setCustomSpeech("» Hahaha! Para, faz cocegas no meu chip!", 5000);
        PwnUI::updatePetStats();
        return;
    }

    // Toque direto no olho esquerdo
    if (rel_x < -28 && rel_y < 22) {
        s_target_px = -10;
        s_target_py = constrain(rel_y / 4, -5, 5);
        FaceHandler::winkLeft();
        FaceHandler::triggerWiggle();
        FaceHandler::spawnParticle("★", COLOR_CYBER_AMBER);
        AudioHandler::beep(2450, 25);
        PwnPet::setCustomSpeech("» Ei! Cutucou meu sensor optico esquerdo! ;)", 4500);
        int cd = 0;
        if (PwnPet::tryCare(cd) && reaction_lbl) {
            lv_label_set_text(reaction_lbl, "😉 +2 XP");
            lv_obj_set_style_text_color(reaction_lbl, COLOR_CYBER_BLUE, 0);
        }
        PwnUI::updatePetStats();
        return;
    }

    // Toque direto no olho direito
    if (rel_x > 28 && rel_y < 22) {
        s_target_px = 10;
        s_target_py = constrain(rel_y / 4, -5, 5);
        FaceHandler::wink();
        FaceHandler::triggerWiggle();
        FaceHandler::spawnParticle("★", COLOR_CYBER_AMBER);
        AudioHandler::beep(2550, 25);
        PwnPet::setCustomSpeech("» Piscadinha tatica do olho direito! Hehe!", 4500);
        int cd = 0;
        if (PwnPet::tryCare(cd) && reaction_lbl) {
            lv_label_set_text(reaction_lbl, "😜 +2 XP");
            lv_obj_set_style_text_color(reaction_lbl, COLOR_CYBER_GREEN, 0);
        }
        PwnUI::updatePetStats();
        return;
    }

    // Toque na boquinha / nariz (centro-baixo) -> Boop engraçadinho!
    if (abs(rel_x) <= 34 && rel_y >= 10) {
        FaceHandler::setFace(FACE_SILLY);
        s_temp_face_until_ms = now + 3200;
        FaceHandler::triggerJump();
        FaceHandler::spawnParticle("♪", COLOR_CYBER_PINK);
        static const int kBoopNotes[2] = {1900, 2750};
        static const int kBoopDurs[2]  = {25, 35};
        AudioHandler::playToneSeq(kBoopNotes, kBoopDurs, 2);
        PwnPet::setCustomSpeech("» Boop! Apertou meu narizinho cyber! :P", 4500);
        int cd = 0;
        PwnPet::tryCare(cd);
        PwnUI::updatePetStats();
        return;
    }

    // Toque geral de carinho no visor
    int cd = 0;
    if (!PwnPet::tryCare(cd)) {
        // Mesmo em cooldown de XP, o pet ainda reage de forma fofa e interativa!
        FaceHandler::wink();
        FaceHandler::triggerWiggle();
        FaceHandler::spawnParticle("♥", COLOR_BLUSH);
        AudioHandler::beep(1950, 20);
        if (reaction_lbl) {
            char rbuf[20];
            snprintf(rbuf, sizeof(rbuf), "♥ (%ds)", cd);
            lv_label_set_text(reaction_lbl, rbuf);
            lv_obj_set_style_text_color(reaction_lbl, COLOR_CYBER_AMBER, 0);
        }
        PwnPet::pickFunnySpeech();
        PwnUI::updatePetStats();
        return;
    }

    FaceHandler::setFace(FACE_LOVE);
    s_temp_face_until_ms = now + 3500;
    FaceHandler::wink();
    FaceHandler::triggerBounce();
    FaceHandler::spawnParticle("♥", COLOR_CYBER_RED);
    FaceHandler::spawnParticle("✦", COLOR_CYBER_AMBER);
    AudioHandler::beep(2350, 25);
    PwnPet::setCustomSpeech("» Ownnn! Adoro carinho no visor! ♥ (+2 XP)", 4500);
    if (reaction_lbl) {
        lv_label_set_text(reaction_lbl, "♥ +2 XP");
        lv_obj_set_style_text_color(reaction_lbl, COLOR_CYBER_RED, 0);
        lv_anim_delete(reaction_lbl, anim_translate_y_cb);
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, reaction_lbl);
        lv_anim_set_values(&a, 6, -8);
        lv_anim_set_duration(&a, 420);
        lv_anim_set_playback_duration(&a, 220);
        lv_anim_set_exec_cb(&a, anim_translate_y_cb);
        lv_anim_start(&a);
    }
    PwnUI::updatePetStats();
}

void FaceHandler::init() {
    current_face = FACE_NORMAL;
    current_skin = PwnPet::getStage();
    face_enabled = true;
    last_blink_time = millis();
    blink_interval = 2800 + (random(0, 1800));
    Serial.println("[FaceHandler] Motor holografico cyber-visor 2D v2.0 inicializado.");
}

lv_obj_t* FaceHandler::createFaceWidget(lv_obj_t *parent, int width, int height) {
    face_box = lv_obj_create(parent);
    lv_obj_set_size(face_box, width, height);
    lv_obj_set_style_bg_color(face_box, COLOR_CYBER_DARK, 0);
    lv_obj_set_style_bg_grad_color(face_box, lv_color_hex(0x0F1930), 0);
    lv_obj_set_style_bg_grad_dir(face_box, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(face_box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(face_box, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(face_box, 2, 0);
    lv_obj_set_style_border_opa(face_box, LV_OPA_80, 0);
    lv_obj_set_style_shadow_color(face_box, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_shadow_width(face_box, 18, 0);
    lv_obj_set_style_shadow_opa(face_box, LV_OPA_30, 0);
    lv_obj_set_style_radius(face_box, 24, 0);
    lv_obj_set_style_pad_all(face_box, 0, 0);
    lv_obj_clear_flag(face_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(face_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(face_box, on_face_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(face_box, on_face_long_pressed, LV_EVENT_LONG_PRESSED, NULL);

    visor_inner = lv_obj_create(face_box);
    lv_obj_set_size(visor_inner, width - 14, height - 14);
    lv_obj_center(visor_inner);
    lv_obj_set_style_bg_opa(visor_inner, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(visor_inner, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(visor_inner, 1, 0);
    lv_obj_set_style_border_opa(visor_inner, LV_OPA_20, 0);
    lv_obj_set_style_radius(visor_inner, 18, 0);
    lv_obj_clear_flag(visor_inner, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(visor_inner, LV_OBJ_FLAG_SCROLLABLE);

    hud_tag_lbl = lv_label_create(face_box);
    lv_label_set_text(hud_tag_lbl, "AI::CORE");
    lv_obj_set_style_text_font(hud_tag_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(hud_tag_lbl, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_text_opa(hud_tag_lbl, LV_OPA_50, 0);
    lv_obj_align(hud_tag_lbl, LV_ALIGN_TOP_LEFT, 14, 8);

    int eye_w = 56;
    int eye_h = 58;
    int eye_spacing = 54;

    // Orelhinhas / Aletas Cyber Laterais (muito fofas e animadas!)
    ear_l = lv_obj_create(face_box);
    lv_obj_set_size(ear_l, 12, 28);
    lv_obj_set_style_bg_color(ear_l, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_bg_opa(ear_l, LV_OPA_60, 0);
    lv_obj_set_style_border_width(ear_l, 0, 0);
    lv_obj_set_style_radius(ear_l, 6, 0);
    lv_obj_align(ear_l, LV_ALIGN_CENTER, -eye_spacing - 46, -8);
    lv_obj_clear_flag(ear_l, LV_OBJ_FLAG_CLICKABLE);

    ear_r = lv_obj_create(face_box);
    lv_obj_set_size(ear_r, 12, 28);
    lv_obj_set_style_bg_color(ear_r, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_bg_opa(ear_r, LV_OPA_60, 0);
    lv_obj_set_style_border_width(ear_r, 0, 0);
    lv_obj_set_style_radius(ear_r, 6, 0);
    lv_obj_align(ear_r, LV_ALIGN_CENTER, eye_spacing + 46, -8);
    lv_obj_clear_flag(ear_r, LV_OBJ_FLAG_CLICKABLE);

    antenna_l = lv_obj_create(face_box);
    lv_obj_set_size(antenna_l, 4, 20);
    lv_obj_set_style_bg_color(antenna_l, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(antenna_l, 0, 0);
    lv_obj_set_style_radius(antenna_l, 2, 0);
    lv_obj_align(antenna_l, LV_ALIGN_TOP_MID, -78, 6);

    antenna_tip_l = lv_obj_create(face_box);
    lv_obj_set_size(antenna_tip_l, 10, 10);
    lv_obj_set_style_bg_color(antenna_tip_l, COLOR_CYBER_AMBER, 0);
    lv_obj_set_style_shadow_color(antenna_tip_l, COLOR_CYBER_AMBER, 0);
    lv_obj_set_style_shadow_width(antenna_tip_l, 8, 0);
    lv_obj_set_style_border_width(antenna_tip_l, 0, 0);
    lv_obj_set_style_radius(antenna_tip_l, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(antenna_tip_l, LV_ALIGN_TOP_MID, -78, 3);

    antenna_r = lv_obj_create(face_box);
    lv_obj_set_size(antenna_r, 4, 20);
    lv_obj_set_style_bg_color(antenna_r, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(antenna_r, 0, 0);
    lv_obj_set_style_radius(antenna_r, 2, 0);
    lv_obj_align(antenna_r, LV_ALIGN_TOP_MID, 78, 6);

    antenna_tip_r = lv_obj_create(face_box);
    lv_obj_set_size(antenna_tip_r, 10, 10);
    lv_obj_set_style_bg_color(antenna_tip_r, COLOR_CYBER_RED, 0);
    lv_obj_set_style_shadow_color(antenna_tip_r, COLOR_CYBER_RED, 0);
    lv_obj_set_style_shadow_width(antenna_tip_r, 8, 0);
    lv_obj_set_style_border_width(antenna_tip_r, 0, 0);
    lv_obj_set_style_radius(antenna_tip_r, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(antenna_tip_r, LV_ALIGN_TOP_MID, 78, 3);

    crown_lbl = lv_label_create(face_box);
    lv_label_set_text(crown_lbl, "★ ♛ ★");
    lv_obj_set_style_text_font(crown_lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(crown_lbl, COLOR_CYBER_AMBER, 0);
    lv_obj_align(crown_lbl, LV_ALIGN_TOP_MID, 0, 5);
    lv_obj_add_flag(crown_lbl, LV_OBJ_FLAG_HIDDEN);

    eyebrow_l = lv_obj_create(face_box);
    lv_obj_set_size(eyebrow_l, 48, 6);
    lv_obj_set_style_bg_color(eyebrow_l, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(eyebrow_l, 0, 0);
    lv_obj_set_style_radius(eyebrow_l, 3, 0);
    lv_obj_align(eyebrow_l, LV_ALIGN_CENTER, -eye_spacing, -38);

    eyebrow_r = lv_obj_create(face_box);
    lv_obj_set_size(eyebrow_r, 48, 6);
    lv_obj_set_style_bg_color(eyebrow_r, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(eyebrow_r, 0, 0);
    lv_obj_set_style_radius(eyebrow_r, 3, 0);
    lv_obj_align(eyebrow_r, LV_ALIGN_CENTER, eye_spacing, -38);

    eye_l = lv_obj_create(face_box);
    lv_obj_set_size(eye_l, eye_w, eye_h);
    lv_obj_set_style_bg_color(eye_l, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_shadow_color(eye_l, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_shadow_width(eye_l, 16, 0);
    lv_obj_set_style_shadow_opa(eye_l, LV_OPA_60, 0);
    lv_obj_set_style_border_width(eye_l, 0, 0);
    lv_obj_set_style_radius(eye_l, 22, 0);
    lv_obj_align(eye_l, LV_ALIGN_CENTER, -eye_spacing, -4);
    lv_obj_clear_flag(eye_l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(eye_l, LV_OBJ_FLAG_CLICKABLE);

    pupil_l = lv_obj_create(eye_l);
    lv_obj_set_size(pupil_l, 26, 30);
    lv_obj_set_style_bg_color(pupil_l, COLOR_PUPIL_DARK, 0);
    lv_obj_set_style_border_width(pupil_l, 0, 0);
    lv_obj_set_style_radius(pupil_l, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(pupil_l, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(pupil_l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(pupil_l, LV_OBJ_FLAG_CLICKABLE);

    highlight_l = lv_obj_create(pupil_l);
    lv_obj_set_size(highlight_l, 10, 10);
    lv_obj_set_style_bg_color(highlight_l, COLOR_WHITE, 0);
    lv_obj_set_style_border_width(highlight_l, 0, 0);
    lv_obj_set_style_radius(highlight_l, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(highlight_l, LV_ALIGN_TOP_RIGHT, -2, 2);

    highlight2_l = lv_obj_create(pupil_l);
    lv_obj_set_size(highlight2_l, 5, 5);
    lv_obj_set_style_bg_color(highlight2_l, COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(highlight2_l, LV_OPA_80, 0);
    lv_obj_set_style_border_width(highlight2_l, 0, 0);
    lv_obj_set_style_radius(highlight2_l, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(highlight2_l, LV_ALIGN_BOTTOM_LEFT, 3, -3);

    eye_r = lv_obj_create(face_box);
    lv_obj_set_size(eye_r, eye_w, eye_h);
    lv_obj_set_style_bg_color(eye_r, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_shadow_color(eye_r, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_shadow_width(eye_r, 16, 0);
    lv_obj_set_style_shadow_opa(eye_r, LV_OPA_60, 0);
    lv_obj_set_style_border_width(eye_r, 0, 0);
    lv_obj_set_style_radius(eye_r, 22, 0);
    lv_obj_align(eye_r, LV_ALIGN_CENTER, eye_spacing, -4);
    lv_obj_clear_flag(eye_r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(eye_r, LV_OBJ_FLAG_CLICKABLE);

    pupil_r = lv_obj_create(eye_r);
    lv_obj_set_size(pupil_r, 26, 30);
    lv_obj_set_style_bg_color(pupil_r, COLOR_PUPIL_DARK, 0);
    lv_obj_set_style_border_width(pupil_r, 0, 0);
    lv_obj_set_style_radius(pupil_r, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(pupil_r, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(pupil_r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(pupil_r, LV_OBJ_FLAG_CLICKABLE);

    highlight_r = lv_obj_create(pupil_r);
    lv_obj_set_size(highlight_r, 10, 10);
    lv_obj_set_style_bg_color(highlight_r, COLOR_WHITE, 0);
    lv_obj_set_style_border_width(highlight_r, 0, 0);
    lv_obj_set_style_radius(highlight_r, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(highlight_r, LV_ALIGN_TOP_RIGHT, -2, 2);

    highlight2_r = lv_obj_create(pupil_r);
    lv_obj_set_size(highlight2_r, 5, 5);
    lv_obj_set_style_bg_color(highlight2_r, COLOR_WHITE, 0);
    lv_obj_set_style_bg_opa(highlight2_r, LV_OPA_80, 0);
    lv_obj_set_style_border_width(highlight2_r, 0, 0);
    lv_obj_set_style_radius(highlight2_r, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(highlight2_r, LV_ALIGN_BOTTOM_LEFT, 3, -3);

    blush_l = lv_obj_create(face_box);
    lv_obj_set_size(blush_l, 26, 10);
    lv_obj_set_style_bg_color(blush_l, COLOR_BLUSH, 0);
    lv_obj_set_style_bg_opa(blush_l, LV_OPA_70, 0);
    lv_obj_set_style_shadow_color(blush_l, COLOR_BLUSH, 0);
    lv_obj_set_style_shadow_width(blush_l, 10, 0);
    lv_obj_set_style_border_width(blush_l, 0, 0);
    lv_obj_set_style_radius(blush_l, 5, 0);
    lv_obj_align(blush_l, LV_ALIGN_CENTER, -eye_spacing - 18, 28);
    lv_obj_add_flag(blush_l, LV_OBJ_FLAG_HIDDEN);

    blush_r = lv_obj_create(face_box);
    lv_obj_set_size(blush_r, 26, 10);
    lv_obj_set_style_bg_color(blush_r, COLOR_BLUSH, 0);
    lv_obj_set_style_bg_opa(blush_r, LV_OPA_70, 0);
    lv_obj_set_style_shadow_color(blush_r, COLOR_BLUSH, 0);
    lv_obj_set_style_shadow_width(blush_r, 10, 0);
    lv_obj_set_style_border_width(blush_r, 0, 0);
    lv_obj_set_style_radius(blush_r, 5, 0);
    lv_obj_align(blush_r, LV_ALIGN_CENTER, eye_spacing + 18, 28);
    lv_obj_add_flag(blush_r, LV_OBJ_FLAG_HIDDEN);

    mouth_lbl = lv_label_create(face_box);
    lv_label_set_text(mouth_lbl, "═══");
    lv_obj_set_style_text_font(mouth_lbl, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(mouth_lbl, COLOR_CYBER_BLUE, 0);
    lv_obj_align(mouth_lbl, LV_ALIGN_CENTER, 0, 36);

    reaction_lbl = lv_label_create(face_box);
    lv_label_set_text(reaction_lbl, "");
    lv_obj_set_style_text_font(reaction_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(reaction_lbl, LV_ALIGN_TOP_RIGHT, -14, 8);

    // Inseto / Pacote virtual que voa pelo visor para o pet seguir com os olhos!
    fly_bug_lbl = lv_label_create(face_box);
    lv_label_set_text(fly_bug_lbl, "✦");
    lv_obj_set_style_text_font(fly_bug_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(fly_bug_lbl, COLOR_CYBER_GREEN, 0);
    lv_obj_align(fly_bug_lbl, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(fly_bug_lbl, LV_OBJ_FLAG_HIDDEN);

    // Pool de partículas flutuantes (corações, estrelas, notas musicais)
    for (int i = 0; i < kMaxParticles; i++) {
        particle_lbls[i] = lv_label_create(face_box);
        lv_label_set_text(particle_lbls[i], "♥");
        lv_obj_set_style_text_font(particle_lbls[i], &lv_font_montserrat_16, 0);
        lv_obj_set_style_text_color(particle_lbls[i], COLOR_BLUSH, 0);
        lv_obj_add_flag(particle_lbls[i], LV_OBJ_FLAG_HIDDEN);
    }

    sunglasses_bar = lv_obj_create(face_box);
    lv_obj_set_size(sunglasses_bar, 196, 32);
    lv_obj_set_style_bg_color(sunglasses_bar, lv_color_hex(0x0B0F1A), 0);
    lv_obj_set_style_bg_opa(sunglasses_bar, LV_OPA_90, 0);
    lv_obj_set_style_border_color(sunglasses_bar, COLOR_CYBER_PURPLE, 0);
    lv_obj_set_style_border_width(sunglasses_bar, 2, 0);
    lv_obj_set_style_radius(sunglasses_bar, 8, 0);
    lv_obj_align(sunglasses_bar, LV_ALIGN_CENTER, 0, -6);
    lv_obj_add_flag(sunglasses_bar, LV_OBJ_FLAG_HIDDEN);

    laser_scan_bar = lv_obj_create(face_box);
    lv_obj_set_size(laser_scan_bar, 4, 72);
    lv_obj_set_style_bg_color(laser_scan_bar, COLOR_CYBER_GREEN, 0);
    lv_obj_set_style_shadow_color(laser_scan_bar, COLOR_CYBER_GREEN, 0);
    lv_obj_set_style_shadow_width(laser_scan_bar, 12, 0);
    lv_obj_set_style_border_width(laser_scan_bar, 0, 0);
    lv_obj_set_style_radius(laser_scan_bar, 2, 0);
    lv_obj_align(laser_scan_bar, LV_ALIGN_CENTER, -80, -4);
    lv_obj_add_flag(laser_scan_bar, LV_OBJ_FLAG_HIDDEN);

    reticle_ring = lv_obj_create(face_box);
    lv_obj_set_size(reticle_ring, 72, 72);
    lv_obj_set_style_bg_opa(reticle_ring, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_color(reticle_ring, COLOR_CYBER_AMBER, 0);
    lv_obj_set_style_border_width(reticle_ring, 2, 0);
    lv_obj_set_style_border_opa(reticle_ring, LV_OPA_80, 0);
    lv_obj_set_style_radius(reticle_ring, LV_RADIUS_CIRCLE, 0);
    lv_obj_align(reticle_ring, LV_ALIGN_CENTER, eye_spacing, -4);
    lv_obj_clear_flag(reticle_ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(reticle_ring, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(reticle_ring, LV_OBJ_FLAG_HIDDEN);

    egg_shell = lv_obj_create(face_box);
    lv_obj_set_size(egg_shell, 176, 98);
    lv_obj_set_style_bg_color(egg_shell, lv_color_hex(0x0E1A2B), 0);
    lv_obj_set_style_bg_opa(egg_shell, LV_OPA_60, 0);
    lv_obj_set_style_border_color(egg_shell, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(egg_shell, 2, 0);
    lv_obj_set_style_border_opa(egg_shell, LV_OPA_80, 0);
    lv_obj_set_style_radius(egg_shell, 48, 0);
    lv_obj_center(egg_shell);
    lv_obj_clear_flag(egg_shell, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(egg_shell, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(egg_shell, LV_OBJ_FLAG_HIDDEN);

    egg_crack1 = lv_obj_create(egg_shell);
    lv_obj_set_size(egg_crack1, 110, 2);
    lv_obj_set_style_bg_color(egg_crack1, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_border_width(egg_crack1, 0, 0);
    lv_obj_align(egg_crack1, LV_ALIGN_TOP_MID, 0, 12);

    egg_crack2 = lv_label_create(egg_shell);
    lv_label_set_text(egg_crack2, "INCUBACAO CYBER");
    lv_obj_set_style_text_color(egg_crack2, COLOR_CYBER_BLUE, 0);
    lv_obj_set_style_text_font(egg_crack2, &lv_font_montserrat_12, 0);
    lv_obj_align(egg_crack2, LV_ALIGN_BOTTOM_MID, 0, -4);

    level_up_banner = lv_label_create(face_box);
    lv_label_set_text(level_up_banner, "★ LEVEL UP! ★");
    lv_obj_set_style_text_color(level_up_banner, COLOR_CYBER_AMBER, 0);
    lv_obj_set_style_text_font(level_up_banner, &lv_font_montserrat_14, 0);
    lv_obj_set_style_bg_color(level_up_banner, lv_color_hex(0x1E1400), 0);
    lv_obj_set_style_bg_opa(level_up_banner, LV_OPA_90, 0);
    lv_obj_set_style_border_color(level_up_banner, COLOR_CYBER_AMBER, 0);
    lv_obj_set_style_border_width(level_up_banner, 1, 0);
    lv_obj_set_style_pad_hor(level_up_banner, 12, 0);
    lv_obj_set_style_pad_ver(level_up_banner, 4, 0);
    lv_obj_set_style_radius(level_up_banner, 12, 0);
    lv_obj_align(level_up_banner, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_add_flag(level_up_banner, LV_OBJ_FLAG_HIDDEN);

    setSkin(PwnPet::getStage());
    setFace(current_face.c_str());
    return face_box;
}

void FaceHandler::setFace(const char* expression) {
    current_face = expression ? expression : FACE_NORMAL;
    if (!face_box) return;

    if (sunglasses_bar) lv_obj_add_flag(sunglasses_bar, LV_OBJ_FLAG_HIDDEN);
    if (laser_scan_bar) {
        lv_anim_delete(laser_scan_bar, anim_scan_x_cb);
        lv_obj_add_flag(laser_scan_bar, LV_OBJ_FLAG_HIDDEN);
    }
    if (blush_l) lv_obj_add_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
    if (blush_r) lv_obj_add_flag(blush_r, LV_OBJ_FLAG_HIDDEN);

    s_brow_l_target_y = 0;
    s_brow_r_target_y = 0;

    lv_color_t theme_color = COLOR_CYBER_BLUE;

    if (current_face == FACE_HAPPY || current_face == FACE_LOVE) {
        theme_color = (current_face == FACE_LOVE) ? COLOR_BLUSH : COLOR_CYBER_GREEN;
        lv_obj_set_height(eye_l, 50);
        lv_obj_set_height(eye_r, 50);
        if (pupil_l) lv_obj_set_size(pupil_l, 28, 32);
        if (pupil_r) lv_obj_set_size(pupil_r, 28, 32);
        if (blush_l) lv_obj_clear_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
        if (blush_r) lv_obj_clear_flag(blush_r, LV_OBJ_FLAG_HIDDEN);
        s_brow_l_target_y = -3;
        s_brow_r_target_y = -3;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, current_face == FACE_LOVE ? "\\(♥ω♥)/" : "\\(^ω^)/");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, current_face == FACE_LOVE ? "♥" : "^_^");
    }
    else if (current_face == FACE_LAUGH) {
        theme_color = COLOR_CYBER_PINK;
        lv_obj_set_height(eye_l, 22);
        lv_obj_set_height(eye_r, 22);
        if (pupil_l) lv_obj_set_size(pupil_l, 22, 16);
        if (pupil_r) lv_obj_set_size(pupil_r, 22, 16);
        if (blush_l) lv_obj_clear_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
        if (blush_r) lv_obj_clear_flag(blush_r, LV_OBJ_FLAG_HIDDEN);
        s_brow_l_target_y = -5;
        s_brow_r_target_y = -5;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "\\(≧▽≦)/");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "HAHA!");
    }
    else if (current_face == FACE_SILLY) {
        theme_color = COLOR_CYBER_AMBER;
        // Olhos assimétricos super engraçadinhos (um arregalado, um piscando)
        lv_obj_set_height(eye_l, 62);
        lv_obj_set_height(eye_r, 26);
        if (pupil_l) lv_obj_set_size(pupil_l, 28, 30);
        if (pupil_r) lv_obj_set_size(pupil_r, 22, 18);
        if (blush_l) lv_obj_clear_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
        if (blush_r) lv_obj_clear_flag(blush_r, LV_OBJ_FLAG_HIDDEN);
        s_brow_l_target_y = -7;
        s_brow_r_target_y = 4;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "═ 👅 ═");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, ";P");
    }
    else if (current_face == FACE_DIZZY) {
        theme_color = COLOR_CYBER_AMBER;
        lv_obj_set_height(eye_l, 56);
        lv_obj_set_height(eye_r, 56);
        if (pupil_l) lv_obj_set_size(pupil_l, 20, 20);
        if (pupil_r) lv_obj_set_size(pupil_r, 20, 20);
        s_brow_l_target_y = 4;
        s_brow_r_target_y = -5;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "～(＠_＠)～");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "@_@");
    }
    else if (current_face == FACE_SURPRISED) {
        theme_color = COLOR_CYBER_BLUE;
        lv_obj_set_height(eye_l, 66);
        lv_obj_set_height(eye_r, 66);
        if (pupil_l) lv_obj_set_size(pupil_l, 16, 18);
        if (pupil_r) lv_obj_set_size(pupil_r, 16, 18);
        s_brow_l_target_y = -8;
        s_brow_r_target_y = -8;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "( 〇 )");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "!?!");
    }
    else if (current_face == FACE_DANCE) {
        theme_color = COLOR_CYBER_PURPLE;
        lv_obj_set_height(eye_l, 54);
        lv_obj_set_height(eye_r, 54);
        if (pupil_l) lv_obj_set_size(pupil_l, 28, 32);
        if (pupil_r) lv_obj_set_size(pupil_r, 28, 32);
        if (blush_l) lv_obj_clear_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
        if (blush_r) lv_obj_clear_flag(blush_r, LV_OBJ_FLAG_HIDDEN);
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "♪┏(・o・)┛♪");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "♪ ♫");
    }
    else if (current_face == FACE_EATING) {
        theme_color = COLOR_CYBER_GREEN;
        lv_obj_set_height(eye_l, 44);
        lv_obj_set_height(eye_r, 44);
        if (blush_l) lv_obj_clear_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
        if (blush_r) lv_obj_clear_flag(blush_r, LV_OBJ_FLAG_HIDDEN);
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "( ◈ ω ◈ )");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "NHAM!");
    }
    else if (current_face == FACE_SAD) {
        theme_color = lv_color_hex(0x38BDF8);
        lv_obj_set_height(eye_l, 34);
        lv_obj_set_height(eye_r, 34);
        s_brow_l_target_y = 5;
        s_brow_r_target_y = 5;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "/︵\\");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "T_T");
    }
    else if (current_face == FACE_EXCITED) {
        theme_color = COLOR_CYBER_AMBER;
        lv_obj_set_height(eye_l, 62);
        lv_obj_set_height(eye_r, 62);
        if (pupil_l) lv_obj_set_size(pupil_l, 30, 34);
        if (pupil_r) lv_obj_set_size(pupil_r, 30, 34);
        if (blush_l) lv_obj_clear_flag(blush_l, LV_OBJ_FLAG_HIDDEN);
        if (blush_r) lv_obj_clear_flag(blush_r, LV_OBJ_FLAG_HIDDEN);
        s_brow_l_target_y = -6;
        s_brow_r_target_y = -6;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "\\(★ω★)/");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "⚡");
        triggerBounce();
    }
    else if (current_face == FACE_SLEEPY) {
        theme_color = lv_color_hex(0x64748B);
        lv_obj_set_height(eye_l, 8);
        lv_obj_set_height(eye_r, 8);
        s_brow_l_target_y = 4;
        s_brow_r_target_y = 4;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "( - ｡ - )");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "zZz");
    }
    else if (current_face == FACE_ANGRY) {
        theme_color = COLOR_CYBER_RED;
        lv_obj_set_height(eye_l, 42);
        lv_obj_set_height(eye_r, 42);
        if (pupil_l) lv_obj_set_size(pupil_l, 20, 24);
        if (pupil_r) lv_obj_set_size(pupil_r, 20, 24);
        s_brow_l_target_y = 6;
        s_brow_r_target_y = 6;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "◢══◣");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "!!");
    }
    else if (current_face == FACE_COOL) {
        theme_color = COLOR_CYBER_PURPLE;
        lv_obj_set_height(eye_l, 52);
        lv_obj_set_height(eye_r, 52);
        if (sunglasses_bar) lv_obj_clear_flag(sunglasses_bar, LV_OBJ_FLAG_HIDDEN);
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "▀══▀");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "⌐■-■");
    }
    else if (current_face == FACE_SCANNING) {
        theme_color = COLOR_CYBER_GREEN;
        lv_obj_set_height(eye_l, 54);
        lv_obj_set_height(eye_r, 54);
        if (pupil_l) lv_obj_set_size(pupil_l, 22, 26);
        if (pupil_r) lv_obj_set_size(pupil_r, 22, 26);
        if (laser_scan_bar && face_enabled) {
            lv_obj_clear_flag(laser_scan_bar, LV_OBJ_FLAG_HIDDEN);
            lv_anim_t scan_anim;
            lv_anim_init(&scan_anim);
            lv_anim_set_var(&scan_anim, laser_scan_bar);
            lv_anim_set_values(&scan_anim, -85, 85);
            lv_anim_set_duration(&scan_anim, 750);
            lv_anim_set_playback_duration(&scan_anim, 750);
            lv_anim_set_repeat_count(&scan_anim, LV_ANIM_REPEAT_INFINITE);
            lv_anim_set_exec_cb(&scan_anim, anim_scan_x_cb);
            lv_anim_start(&scan_anim);
        }
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "◈═══◈");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "RF::RX");
    }
    else if (current_face == FACE_HUNGRY) {
        theme_color = COLOR_CYBER_AMBER;
        lv_obj_set_height(eye_l, 46);
        lv_obj_set_height(eye_r, 46);
        s_brow_l_target_y = 3;
        s_brow_r_target_y = 3;
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "( º ﹃ º )");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "FOME!");
    }
    else { // NORMAL
        theme_color = COLOR_CYBER_BLUE;
        lv_obj_set_height(eye_l, 58);
        lv_obj_set_height(eye_r, 58);
        if (pupil_l) lv_obj_set_size(pupil_l, 26, 30);
        if (pupil_r) lv_obj_set_size(pupil_r, 26, 30);
        if (mouth_lbl) lv_label_set_text(mouth_lbl, "═ ω ═");
        if (reaction_lbl) lv_label_set_text(reaction_lbl, "");
    }

    if (eyebrow_l) lv_obj_set_style_translate_y(eyebrow_l, s_brow_l_target_y, 0);
    if (eyebrow_r) lv_obj_set_style_translate_y(eyebrow_r, s_brow_r_target_y, 0);

    setColor(theme_color);
}

const char* FaceHandler::getFace() {
    return current_face.c_str();
}

const char* FaceHandler::getFaceAscii() {
    if (current_face == FACE_HAPPY)     return "( ^ ω ^ )";
    if (current_face == FACE_LOVE)      return "( ♥ ω ♥ )";
    if (current_face == FACE_LAUGH)     return "( ≧ ▽ ≦ )";
    if (current_face == FACE_SILLY)     return "( ⊙ 👅 < )";
    if (current_face == FACE_DIZZY)     return "( @ _ @ )";
    if (current_face == FACE_SURPRISED) return "( 〇 _ 〇 )";
    if (current_face == FACE_DANCE)     return "♪(・ω・)♪";
    if (current_face == FACE_EATING)    return "( ◈ ڡ ◈ )";
    if (current_face == FACE_SAD)       return "( ; ︵ ; )";
    if (current_face == FACE_EXCITED)   return "( ★ ω ★ )";
    if (current_face == FACE_SLEEPY)    return "( - _ - ) zZ";
    if (current_face == FACE_ANGRY)     return "( > _ < )";
    if (current_face == FACE_COOL)      return "(⌐■ _ ■)";
    if (current_face == FACE_SCANNING)  return "[ ◈ _ ◈ ]";
    if (current_face == FACE_HUNGRY)    return "( º ﹃ º )";
    return "( • ω • )";
}

void FaceHandler::setSkin(int stage) {
    current_skin = constrain(stage, 0, 3);
    if (!face_box) return;

    if (egg_shell) {
        if (current_skin == 0) lv_obj_clear_flag(egg_shell, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(egg_shell, LV_OBJ_FLAG_HIDDEN);
    }

    bool show_ant = (current_skin >= 2);
    if (antenna_l) {
        if (show_ant) lv_obj_clear_flag(antenna_l, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(antenna_l, LV_OBJ_FLAG_HIDDEN);
    }
    if (antenna_tip_l) {
        if (show_ant) lv_obj_clear_flag(antenna_tip_l, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(antenna_tip_l, LV_OBJ_FLAG_HIDDEN);
    }
    if (antenna_r) {
        if (show_ant) lv_obj_clear_flag(antenna_r, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(antenna_r, LV_OBJ_FLAG_HIDDEN);
    }
    if (antenna_tip_r) {
        if (show_ant) lv_obj_clear_flag(antenna_tip_r, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(antenna_tip_r, LV_OBJ_FLAG_HIDDEN);
    }

    if (reticle_ring) {
        if (current_skin >= 3) lv_obj_clear_flag(reticle_ring, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(reticle_ring, LV_OBJ_FLAG_HIDDEN);
    }
    if (crown_lbl) {
        if (current_skin >= 3) lv_obj_clear_flag(crown_lbl, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(crown_lbl, LV_OBJ_FLAG_HIDDEN);
    }

    if (hud_tag_lbl) {
        static const char* kStageTags[4] = {"AI::EGG", "AI::PUP", "AI::CYBER", "AI::LEGEND"};
        lv_label_set_text(hud_tag_lbl, kStageTags[current_skin]);
    }
}

void FaceHandler::setEnabled(bool en) {
    if (face_enabled == en) return;
    face_enabled = en;
    if (!en && laser_scan_bar) {
        lv_anim_delete(laser_scan_bar, anim_scan_x_cb);
    } else if (en && current_face == FACE_SCANNING) {
        setFace(FACE_SCANNING);
    }
}

void FaceHandler::setAnimationSpeed(int speed) {
    anim_speed_pct = constrain(speed, 25, 300);
}

void FaceHandler::setColor(lv_color_t color) {
    if (!face_box) return;
    if (eye_l) {
        lv_obj_set_style_bg_color(eye_l, color, 0);
        lv_obj_set_style_shadow_color(eye_l, color, 0);
    }
    if (eye_r) {
        lv_obj_set_style_bg_color(eye_r, color, 0);
        lv_obj_set_style_shadow_color(eye_r, color, 0);
    }
    if (ear_l) lv_obj_set_style_bg_color(ear_l, color, 0);
    if (ear_r) lv_obj_set_style_bg_color(ear_r, color, 0);
    if (eyebrow_l) lv_obj_set_style_bg_color(eyebrow_l, color, 0);
    if (eyebrow_r) lv_obj_set_style_bg_color(eyebrow_r, color, 0);
    if (mouth_lbl) lv_obj_set_style_text_color(mouth_lbl, color, 0);
    if (hud_tag_lbl) lv_obj_set_style_text_color(hud_tag_lbl, color, 0);
    if (visor_inner) lv_obj_set_style_border_color(visor_inner, color, 0);
    if (face_box) {
        lv_obj_set_style_border_color(face_box, color, 0);
        lv_obj_set_style_shadow_color(face_box, color, 0);
    }
}

void FaceHandler::setMood(const char* mood) {
    setFace(mood);
    PwnPet::setMood(mood);
}

void FaceHandler::blink() {
    if (!face_enabled || !face_box || !eye_l || !eye_r ||
        current_face == FACE_SLEEPY || current_face == FACE_COOL || current_face == FACE_LAUGH) return;

    int normal_h = (current_face == FACE_EXCITED || current_face == FACE_SURPRISED) ? 62 : 54;
    int dur = (100 * 100) / max(25, anim_speed_pct);

    lv_anim_t al, ar;
    lv_anim_init(&al);
    lv_anim_set_var(&al, eye_l);
    lv_anim_set_values(&al, normal_h, 4);
    lv_anim_set_duration(&al, dur);
    lv_anim_set_playback_duration(&al, dur);
    lv_anim_set_exec_cb(&al, anim_eye_height_cb);
    lv_anim_start(&al);

    lv_anim_init(&ar);
    lv_anim_set_var(&ar, eye_r);
    lv_anim_set_values(&ar, normal_h, 4);
    lv_anim_set_duration(&ar, dur);
    lv_anim_set_playback_duration(&ar, dur);
    lv_anim_set_exec_cb(&ar, anim_eye_height_cb);
    lv_anim_start(&ar);
}

void FaceHandler::wink() {
    if (!face_box || !eye_r) return;
    int normal_h = (current_face == FACE_EXCITED) ? 62 : 54;
    lv_anim_t ar;
    lv_anim_init(&ar);
    lv_anim_set_var(&ar, eye_r);
    lv_anim_set_values(&ar, normal_h, 4);
    lv_anim_set_duration(&ar, 130);
    lv_anim_set_playback_duration(&ar, 130);
    lv_anim_set_exec_cb(&ar, anim_eye_height_cb);
    lv_anim_start(&ar);
}

void FaceHandler::winkLeft() {
    if (!face_box || !eye_l) return;
    int normal_h = (current_face == FACE_EXCITED) ? 62 : 54;
    lv_anim_t al;
    lv_anim_init(&al);
    lv_anim_set_var(&al, eye_l);
    lv_anim_set_values(&al, normal_h, 4);
    lv_anim_set_duration(&al, 130);
    lv_anim_set_playback_duration(&al, 130);
    lv_anim_set_exec_cb(&al, anim_eye_height_cb);
    lv_anim_start(&al);
}

void FaceHandler::triggerBounce() {
    if (!face_box) return;
    lv_anim_delete(face_box, anim_translate_y_cb);
    lv_anim_t ab;
    lv_anim_init(&ab);
    lv_anim_set_var(&ab, face_box);
    lv_anim_set_values(&ab, 0, -10);
    lv_anim_set_duration(&ab, 140);
    lv_anim_set_playback_duration(&ab, 140);
    lv_anim_set_exec_cb(&ab, anim_translate_y_cb);
    lv_anim_start(&ab);
}

void FaceHandler::triggerJump() {
    if (!face_box) return;
    lv_anim_delete(face_box, anim_translate_y_cb);
    lv_anim_t ab;
    lv_anim_init(&ab);
    lv_anim_set_var(&ab, face_box);
    lv_anim_set_values(&ab, 0, -14);
    lv_anim_set_duration(&ab, 120);
    lv_anim_set_playback_duration(&ab, 120);
    lv_anim_set_repeat_count(&ab, 2);
    lv_anim_set_exec_cb(&ab, anim_translate_y_cb);
    lv_anim_start(&ab);
}

void FaceHandler::triggerWiggle() {
    if (!face_box) return;
    lv_anim_delete(face_box, anim_translate_x_cb);
    lv_anim_t aw;
    lv_anim_init(&aw);
    lv_anim_set_var(&aw, face_box);
    lv_anim_set_values(&aw, -7, 7);
    lv_anim_set_duration(&aw, 75);
    lv_anim_set_playback_duration(&aw, 75);
    lv_anim_set_repeat_count(&aw, 2);
    lv_anim_set_exec_cb(&aw, anim_translate_x_cb);
    lv_anim_start(&aw);
}

void FaceHandler::triggerTickle() {
    if (!face_box) return;
    setFace(FACE_LAUGH);
    s_temp_face_until_ms = millis() + 3800;
    triggerWiggle();
    triggerBounce();
    spawnParticle("♥", COLOR_BLUSH);
    spawnParticle("★", COLOR_CYBER_AMBER);
    spawnParticle("♪", COLOR_CYBER_PINK);
    static const int kNotes[4] = {2100, 2500, 2200, 2850};
    static const int kDurs[4]  = {25, 25, 25, 40};
    AudioHandler::playToneSeq(kNotes, kDurs, 4);
}

void FaceHandler::triggerDizzy() {
    if (!face_box) return;
    setFace(FACE_DIZZY);
    s_temp_face_until_ms = millis() + 4200;
    triggerWiggle();
    spawnParticle("★", COLOR_CYBER_AMBER);
    spawnParticle("⚡", COLOR_CYBER_BLUE);
    static const int kNotes[3] = {1800, 1450, 1650};
    static const int kDurs[3]  = {35, 35, 45};
    AudioHandler::playToneSeq(kNotes, kDurs, 3);
    PwnPet::setCustomSpeech("» @_@ Uou! Tudo ta girando no meu visor!", 4500);
}

void FaceHandler::triggerEating() {
    if (!face_box) return;
    setFace(FACE_EATING);
    s_temp_face_until_ms = millis() + 3600;
    triggerBounce();
    spawnParticle("♥", COLOR_CYBER_GREEN);
    spawnParticle("✦", COLOR_CYBER_AMBER);
    static const int kNotes[3] = {1650, 2050, 2450};
    static const int kDurs[3]  = {28, 28, 45};
    AudioHandler::playToneSeq(kNotes, kDurs, 3);
}

void FaceHandler::triggerDance() {
    if (!face_box) return;
    setFace(FACE_DANCE);
    s_temp_face_until_ms = millis() + 5000;
    triggerJump();
    spawnParticle("♪", COLOR_CYBER_PINK);
    spawnParticle("★", COLOR_CYBER_AMBER);
    spawnParticle("♥", COLOR_CYBER_GREEN);
    static const int kNotes[4] = {1760, 2217, 2637, 2960};
    static const int kDurs[4]  = {35, 35, 35, 55};
    AudioHandler::playToneSeq(kNotes, kDurs, 4);
}

void FaceHandler::triggerSneeze() {
    if (!face_box) return;
    setFace(FACE_SURPRISED);
    s_temp_face_until_ms = millis() + 2500;
    if (mouth_lbl) lv_label_set_text(mouth_lbl, "⚡ ATCHIM! ⚡");
    if (reaction_lbl) lv_label_set_text(reaction_lbl, ">_<");
    triggerWiggle();
    triggerBounce();
    spawnParticle("✦", COLOR_CYBER_BLUE);
    static const int kNotes[2] = {2600, 1250};
    static const int kDurs[2]  = {30, 50};
    AudioHandler::playToneSeq(kNotes, kDurs, 2);
    PwnPet::setCustomSpeech("» Atchim! Desculpa, poeira cosmica no barramento!", 4500);
}

void FaceHandler::triggerRandomTrick() {
    if (!face_box) return;
    static int s_last_trick = -1;
    int trick = random(0, 6);
    if (trick == s_last_trick) trick = (trick + 1) % 6;
    s_last_trick = trick;

    switch (trick) {
        case 0:
            triggerDance();
            PwnPet::setCustomSpeech("» ♪ Olha meu passinho de Breakdance Cyber! ♪", 5000);
            break;
        case 1:
            // Ativa o inseto/pacote virtual voando pelo visor!
            s_bug_active_until_ms = millis() + 4200;
            if (fly_bug_lbl) lv_obj_clear_flag(fly_bug_lbl, LV_OBJ_FLAG_HIDDEN);
            setFace(FACE_EXCITED);
            s_temp_face_until_ms = millis() + 4400;
            PwnPet::setCustomSpeech("» Opa! Um pacote fujão voando no visor! Vou pegar!", 4800);
            break;
        case 2:
            triggerTickle();
            PwnPet::setCustomSpeech("» Hehehe! Pirueta dupla com risadinha!", 4800);
            break;
        case 3:
            setFace(FACE_SILLY);
            s_temp_face_until_ms = millis() + 3600;
            triggerJump();
            spawnParticle("★", COLOR_CYBER_AMBER);
            AudioHandler::beep(2300, 35);
            PwnPet::setCustomSpeech("» Careta maluca de 16 bits! Gostou?! :P", 4800);
            break;
        case 4:
            setFace(FACE_COOL);
            s_temp_face_until_ms = millis() + 4200;
            triggerBounce();
            spawnParticle("⚡", COLOR_CYBER_PURPLE);
            AudioHandler::beep(1850, 40);
            PwnPet::setCustomSpeech("» Modo Agente Secreto ativado. Ninguem me segura! ⌐■-■", 4800);
            break;
        default:
            triggerSneeze();
            break;
    }
}

void FaceHandler::triggerLevelUp(int level) {
    if (!face_box || !level_up_banner) return;
    char buf[36];
    snprintf(buf, sizeof(buf), "★ LEVEL UP! NV.%d ★", level);
    lv_label_set_text(level_up_banner, buf);
    lv_obj_clear_flag(level_up_banner, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(level_up_banner, LV_OPA_COVER, 0);
    triggerJump();
    spawnParticle("★", COLOR_CYBER_AMBER);
    spawnParticle("♥", COLOR_BLUSH);

    static const int kNotes[3] = {1568, 1975, 2637};
    static const int kDurs[3]  = {35, 35, 60};
    AudioHandler::playToneSeq(kNotes, kDurs, 3);

    lv_anim_delete(level_up_banner, anim_banner_opa_cb);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, level_up_banner);
    lv_anim_set_values(&a, 255, 0);
    lv_anim_set_delay(&a, 1800);
    lv_anim_set_duration(&a, 600);
    lv_anim_set_exec_cb(&a, anim_banner_opa_cb);
    lv_anim_start(&a);
}

void FaceHandler::triggerEvolution(int stage) {
    setSkin(stage);
    if (!face_box || !level_up_banner) return;
    char buf[40];
    snprintf(buf, sizeof(buf), "⚡ EVOLUCAO: %s ⚡", PwnPet::getStageName());
    lv_label_set_text(level_up_banner, buf);
    lv_obj_clear_flag(level_up_banner, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_opa(level_up_banner, LV_OPA_COVER, 0);
    setFace(FACE_EXCITED);
    triggerJump();

    lv_anim_delete(level_up_banner, anim_banner_opa_cb);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, level_up_banner);
    lv_anim_set_values(&a, 255, 0);
    lv_anim_set_delay(&a, 2200);
    lv_anim_set_duration(&a, 700);
    lv_anim_set_exec_cb(&a, anim_banner_opa_cb);
    lv_anim_start(&a);
}

void FaceHandler::cycleExpression() {
    const char* faces[] = {
        FACE_NORMAL, FACE_HAPPY, FACE_LAUGH, FACE_SILLY, FACE_DANCE,
        FACE_COOL, FACE_SCANNING, FACE_EXCITED, FACE_SURPRISED,
        FACE_DIZZY, FACE_HUNGRY, FACE_LOVE, FACE_SAD, FACE_SLEEPY
    };
    int total = sizeof(faces) / sizeof(faces[0]);
    static int idx = 0;
    idx = (idx + 1) % total;
    s_temp_face_until_ms = 0; // seleção manual mantém até próxima ação
    setFace(faces[idx]);
    triggerBounce();
    AudioHandler::beep(1800 + idx * 65, 25);
}

void FaceHandler::tick() {
    if (!face_enabled || !face_box) return;
    uint32_t now = millis();

    if (PwnPet::getStage() != current_skin) {
        setSkin(PwnPet::getStage());
    }

    // Retorno automático de expressões temporárias (comer, tontura, risada, dança)
    if (s_temp_face_until_ms > 0 && now >= s_temp_face_until_ms) {
        s_temp_face_until_ms = 0;
        if (PwnPet::stats.hunger < 25) {
            setFace(FACE_HUNGRY);
        } else if (PwnPet::stats.happiness >= 80) {
            setFace(FACE_HAPPY);
        } else {
            setFace(FACE_NORMAL);
        }
    }

    // 1. Loop de Física Orgânica Suave & Rastreamento IMU 2D (a cada 55ms -> ~18 FPS de física)
    if (now - last_breath_ms >= 55 && current_face != FACE_SLEEPY) {
        last_breath_ms = now;
        float phase = (float)(now % 2200) / 2200.0f * 6.2831853f;
        int breath_y = (int)(sinf(phase) * 3.0f);
        int sway_x   = (int)(cosf(phase * 0.5f) * 2.5f);

        // Se estiver no modo DANÇA, movimento rítmico super animado e troca de cores neon!
        if (current_face == FACE_DANCE) {
            float dphase = (float)(now % 550) / 550.0f * 6.2831853f;
            breath_y = (int)(fabsf(sinf(dphase)) * -9.0f);
            sway_x   = (int)(cosf(dphase) * 9.0f);
            if (eyebrow_l && eyebrow_r) {
                int bw = (int)(sinf(dphase) * 6.0f);
                lv_obj_set_style_translate_y(eyebrow_l, bw, 0);
                lv_obj_set_style_translate_y(eyebrow_r, -bw, 0);
            }
            static const lv_color_t kPartyCols[4] = {
                COLOR_CYBER_BLUE, COLOR_CYBER_PINK, COLOR_CYBER_GREEN, COLOR_CYBER_AMBER
            };
            setColor(kPartyCols[(now / 280) % 4]);
        }

        // Se estiver COMENDO, animação de mastigação ("nham nham")!
        if (current_face == FACE_EATING && mouth_lbl) {
            static const char* kChewMouths[4] = {
                "( ◈ ڡ ◈ )", "( ◈ ○ ◈ )", "( ◈ ω ◈ )", "\\( ^ ڡ ^ )/"
            };
            lv_label_set_text(mouth_lbl, kChewMouths[(now / 220) % 4]);
            breath_y = ((now / 180) % 2 == 0) ? -4 : 2;
        }

        // Se estiver RINDO (cócegas), tremidinha feliz!
        if (current_face == FACE_LAUGH) {
            breath_y = ((now / 90) % 2 == 0) ? -5 : 2;
        }

        // Caça ao inseto/pacote virtual voando no visor!
        if (s_bug_active_until_ms > now && fly_bug_lbl) {
            float bphase = (float)(now % 1600) / 1600.0f * 6.2831853f;
            int bug_x = (int)(sinf(bphase) * 115.0f);
            int bug_y = (int)(cosf(bphase * 2.0f) * 32.0f);
            lv_obj_set_style_translate_x(fly_bug_lbl, bug_x, 0);
            lv_obj_set_style_translate_y(fly_bug_lbl, bug_y, 0);
            s_target_px = constrain(bug_x / 10, -11, 11);
            s_target_py = constrain(bug_y / 6, -6, 6);
        } else if (s_bug_active_until_ms != 0 && now >= s_bug_active_until_ms) {
            s_bug_active_until_ms = 0;
            if (fly_bug_lbl) lv_obj_add_flag(fly_bug_lbl, LV_OBJ_FLAG_HIDDEN);
            triggerJump();
            spawnParticle("★", COLOR_CYBER_GREEN);
            AudioHandler::beep(2500, 30);
            PwnPet::setCustomSpeech("» NHAC! Peguei o pacote no ar! Tava crocante!", 4000);
        }

        // Leitura do acelerômetro QMI8658 para inclinação física do rosto e pupilas
        float ax = 0, ay = 0, az = 0;
        int imu_dx = 0, imu_dy = 0;
        int tilt_face_x = 0;
        if (UI_getAccel(ax, ay, az)) {
            imu_dx = constrain((int)(ax * 9.0f), -8, 8);
            imu_dy = constrain((int)(ay * 7.0f), -6, 6);
            tilt_face_x = constrain((int)(ax * 11.0f), -10, 10);
        }

        if (eye_l) {
            lv_obj_set_style_translate_y(eye_l, breath_y, 0);
            lv_obj_set_style_translate_x(eye_l, sway_x + tilt_face_x, 0);
        }
        if (eye_r) {
            lv_obj_set_style_translate_y(eye_r, breath_y, 0);
            lv_obj_set_style_translate_x(eye_r, sway_x + tilt_face_x, 0);
        }
        if (ear_l && ear_r) {
            // Orelhinhas mexem em oposição fofa à respiração!
            int ear_y = -breath_y * 2;
            lv_obj_set_style_translate_y(ear_l, ear_y, 0);
            lv_obj_set_style_translate_y(ear_r, ear_y, 0);
            lv_obj_set_style_translate_x(ear_l, tilt_face_x / 2, 0);
            lv_obj_set_style_translate_x(ear_r, tilt_face_x / 2, 0);
        }
        if (mouth_lbl) {
            lv_obj_set_style_translate_y(mouth_lbl, breath_y / 2, 0);
            lv_obj_set_style_translate_x(mouth_lbl, tilt_face_x, 0);
        }
        if (blush_l && blush_r) {
            lv_obj_set_style_translate_y(blush_l, breath_y, 0);
            lv_obj_set_style_translate_y(blush_r, breath_y, 0);
            lv_obj_set_style_translate_x(blush_l, tilt_face_x, 0);
            lv_obj_set_style_translate_x(blush_r, tilt_face_x, 0);
        }

        // Pulso alternado das pontas das antenas (Estágios 2 e 3)
        if (current_skin >= 2 && antenna_tip_l && antenna_tip_r) {
            bool pulse_l = ((now / 350) % 2) == 0;
            lv_obj_set_style_opa(antenna_tip_l, pulse_l ? LV_OPA_COVER : LV_OPA_50, 0);
            lv_obj_set_style_opa(antenna_tip_r, pulse_l ? LV_OPA_50 : LV_OPA_COVER, 0);
        }

        // Interpolação suave das pupilas (lerp) ou giro maluco quando TONTO (FACE_DIZZY)!
        if (pupil_l && pupil_r) {
            if (current_face == FACE_DIZZY) {
                float sp = (float)(now % 480) / 480.0f * 6.2831853f;
                int dx_l = (int)(cosf(sp) * 8.0f);
                int dy_l = (int)(sinf(sp) * 8.0f);
                int dx_r = (int)(cosf(-sp) * 8.0f);
                int dy_r = (int)(sinf(-sp) * 8.0f);
                lv_obj_set_style_translate_x(pupil_l, dx_l, 0);
                lv_obj_set_style_translate_y(pupil_l, dy_l, 0);
                lv_obj_set_style_translate_x(pupil_r, dx_r, 0);
                lv_obj_set_style_translate_y(pupil_r, dy_r, 0);
            } else if (current_face == FACE_SILLY) {
                // Vesguinho engraçado na cara de bobo!
                lv_obj_set_style_translate_x(pupil_l, 7, 0);
                lv_obj_set_style_translate_y(pupil_l, -2, 0);
                lv_obj_set_style_translate_x(pupil_r, -7, 0);
                lv_obj_set_style_translate_y(pupil_r, 2, 0);
            } else {
                s_curr_px += ((float)(s_target_px + imu_dx) - s_curr_px) * 0.35f;
                s_curr_py += ((float)(s_target_py + imu_dy) - s_curr_py) * 0.35f;
                int px = (int)roundf(s_curr_px);
                int py = (int)roundf(s_curr_py);
                lv_obj_set_style_translate_x(pupil_l, px, 0);
                lv_obj_set_style_translate_y(pupil_l, py, 0);
                lv_obj_set_style_translate_x(pupil_r, px, 0);
                lv_obj_set_style_translate_y(pupil_r, py, 0);
            }
        }
    }

    // 2. Piscar natural (com chance de piscada dupla rápida!)
    if (now - last_blink_time > blink_interval) {
        last_blink_time = now;
        bool double_blink = (random(0, 100) < 32);
        blink_interval = double_blink ? 340 : (2000 + random(0, 2100));
        blink();
    }

    // 3. Saccade 2D (Olhar curioso para todos os lados a cada 1.8..3.2s)
    if (now - last_saccade_time > 2100 && current_face != FACE_SLEEPY && s_bug_active_until_ms == 0) {
        last_saccade_time = now + random(0, 1100);
        s_target_px = (random(0, 5) - 2) * 5; // -10, -5, 0, +5, +10
        s_target_py = (random(0, 3) - 1) * 4; // -4, 0, +4

        // Sobrancelhas acompanham a curiosidade do olhar!
        if (eyebrow_l && eyebrow_r && current_face != FACE_DANCE) {
            int brow_l_y = s_brow_l_target_y + ((s_target_px < 0) ? -4 : ((s_target_px > 0) ? 2 : 0));
            int brow_r_y = s_brow_r_target_y + ((s_target_px > 0) ? -4 : ((s_target_px < 0) ? 2 : 0));
            lv_obj_set_style_translate_y(eyebrow_l, brow_l_y, 0);
            lv_obj_set_style_translate_y(eyebrow_r, brow_r_y, 0);
        }
    }

    // 4. Micro-expressões e travessuras autônomas a cada ~4.2s
    if (now - last_micro_time > 4200 && current_face != FACE_SLEEPY && current_face != FACE_DANCE) {
        last_micro_time = now + random(0, 1800);
        int act = random(0, 8);
        if (act == 0) {
            wink();
        } else if (act == 1 && mouth_lbl && (current_face == FACE_NORMAL || current_face == FACE_HAPPY)) {
            static const char* kIdleMouths[6] = {"═ ω ═", "\\(^ω^)/", "◈ ═ ◈", "═ 👅 ═", "( • ◡ • )", "～(•ω•)～"};
            lv_label_set_text(mouth_lbl, kIdleMouths[random(0, 6)]);
        } else if (act == 2) {
            triggerWiggle();
        } else if (act == 3 && pupil_l && pupil_r) {
            // Dilatação momentânea de curiosidade
            int sz = (random(0, 2) == 0) ? 30 : 22;
            lv_obj_set_size(pupil_l, sz, sz + 4);
            lv_obj_set_size(pupil_r, sz, sz + 4);
        } else if (act == 4) {
            // Assobio fofo com nota musical subindo!
            spawnParticle("♪", COLOR_CYBER_BLUE);
            triggerBounce();
        } else if (act == 5 && eyebrow_l && eyebrow_r) {
            // Sobrancelha desconfiada ("The Rock")
            lv_obj_set_style_translate_y(eyebrow_l, -7, 0);
            lv_obj_set_style_translate_y(eyebrow_r, 4, 0);
        } else if (act == 6) {
            // Soluço fofo ("HIC!") ou pulinho de alegria
            triggerBounce();
            spawnParticle("✦", COLOR_CYBER_AMBER);
        } else if (act == 7 && s_bug_active_until_ms == 0 && random(0, 100) < 35) {
            // De vez em quando aparece um pacotinho voando sozinho pro pet seguir!
            s_bug_active_until_ms = now + 3000;
            if (fly_bug_lbl) lv_obj_clear_flag(fly_bug_lbl, LV_OBJ_FLAG_HIDDEN);
        }
    }
}
