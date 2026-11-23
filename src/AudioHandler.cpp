#include "AudioHandler.h"
#include "pin_config.h"
#include <Wire.h>
#include <SD_MMC.h>
#include <math.h>
#include <driver/i2s_std.h>

#define ES8311_ADDR 0x18
#define AUDIO_SAMPLE_RATE 16000

static i2s_chan_handle_t s_tx_chan = nullptr;
static i2s_chan_handle_t s_rx_chan = nullptr;
static int  s_volume = 70;
static bool s_amp_enabled = true;
static bool s_i2s_ready = false;

static bool es8311_write(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(ES8311_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool es8311_init_codec() {
    Wire.beginTransmission(ES8311_ADDR);
    if (Wire.endTransmission() != 0) return false;

    // Reset & power up ES8311 (16kHz, MCLK = 256*Fs = 4.096MHz, 16-bit I2S slave)
    es8311_write(0x00, 0x1F);
    delay(5);
    es8311_write(0x00, 0x80); // CSM power on, slave mode
    es8311_write(0x01, 0x3F); // All clocks on, MCLK from pin
    es8311_write(0x02, 0x00); // Pre-divider = 1, mult = 1
    es8311_write(0x03, 0x10); // ADC OSR = 64
    es8311_write(0x04, 0x10); // DAC OSR = 64
    es8311_write(0x05, 0x00); // Clock dividers
    es8311_write(0x06, 0x03); // BCLK divider
    es8311_write(0x07, 0x00); // LRCK divider high
    es8311_write(0x08, 0xFF); // LRCK divider low (256)
    es8311_write(0x09, 0x0C); // SDP IN: 16-bit I2S
    es8311_write(0x0A, 0x0C); // SDP OUT: 16-bit I2S
    es8311_write(0x0D, 0x01); // System power up
    es8311_write(0x0E, 0x02); // Enable analog PGA & ADC
    es8311_write(0x12, 0x00); // Enable DAC
    es8311_write(0x13, 0x10); // Enable output driver
    es8311_write(0x14, 0x1A); // Mic PGA gain (+18dB)
    es8311_write(0x17, 0xBF); // ADC volume (0 dB)
    es8311_write(0x1C, 0x6A); // ADC EQ / HPF bypass
    es8311_write(0x37, 0x08); // DAC ramp rate
    // Set DAC volume
    uint8_t vreg = (uint8_t)constrain((s_volume * 220) / 100, 0, 220);
    es8311_write(0x32, vreg);
    return true;
}

static bool init_i2s_duplex() {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    if (i2s_new_channel(&chan_cfg, &s_tx_chan, &s_rx_chan) != ESP_OK) {
        return false;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = (gpio_num_t)I2S_MCLK,
            .bclk = (gpio_num_t)I2S_BCLK,
            .ws   = (gpio_num_t)I2S_WS,
            .dout = (gpio_num_t)I2S_DOUT,
            .din  = (gpio_num_t)I2S_DIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

    if (i2s_channel_init_std_mode(s_tx_chan, &std_cfg) != ESP_OK ||
        i2s_channel_init_std_mode(s_rx_chan, &std_cfg) != ESP_OK) {
        i2s_del_channel(s_tx_chan);
        i2s_del_channel(s_rx_chan);
        s_tx_chan = nullptr;
        s_rx_chan = nullptr;
        return false;
    }

    i2s_channel_enable(s_tx_chan);
    i2s_channel_enable(s_rx_chan);
    return true;
}

void AudioHandler::init() {
    audio_ok = false;
    s_i2s_ready = false;

    pinMode(PA_EN, OUTPUT);
    digitalWrite(PA_EN, LOW); // Keep amp OFF when idle to save battery

    if (es8311_init_codec()) {
        s_i2s_ready = init_i2s_duplex();
        audio_ok = s_i2s_ready;
        Serial.printf("[Audio] ES8311 + I2S %s\n", audio_ok ? "OK" : "I2S falhou");
    } else {
        Serial.println("[Audio] ES8311 nao encontrado @0x18");
    }
}

void AudioHandler::beep(int freq, int dur_ms) {
    if (!audio_ok || !s_i2s_ready || !s_amp_enabled || freq <= 0 || dur_ms <= 0) return;
    if (dur_ms > 500) dur_ms = 500;

    digitalWrite(PA_EN, HIGH);

    const int total_samples = (AUDIO_SAMPLE_RATE * dur_ms) / 1000;
    const float phase_inc = (2.0f * (float)M_PI * (float)freq) / (float)AUDIO_SAMPLE_RATE;
    const float amp = (float)(s_volume * 240); // safe headroom below 32767
    const int fade_len = min(total_samples / 6, 80);

    int16_t buf[256]; // 128 stereo frames
    float phase = 0.0f;
    int done = 0;

    while (done < total_samples) {
        int frames = min(128, total_samples - done);
        for (int i = 0; i < frames; i++) {
            int idx = done + i;
            float env = 1.0f;
            if (idx < fade_len) env = (float)idx / (float)fade_len;
            else if (idx > total_samples - fade_len) env = (float)(total_samples - idx) / (float)fade_len;
            int16_t s = (int16_t)(sinf(phase) * amp * env);
            buf[i * 2]     = s;
            buf[i * 2 + 1] = s;
            phase += phase_inc;
            if (phase >= 6.2831853f) phase -= 6.2831853f;
        }
        size_t written = 0;
        i2s_channel_write(s_tx_chan, buf, frames * 4, &written, pdMS_TO_TICKS(50));
        done += frames;
    }

    // Flush brief silence then power down PA to eliminate pops & save battery
    memset(buf, 0, sizeof(buf));
    size_t written = 0;
    i2s_channel_write(s_tx_chan, buf, 128, &written, pdMS_TO_TICKS(20));
    digitalWrite(PA_EN, LOW);
}

void AudioHandler::playToneSeq(const int* freqs, const int* durs, int count) {
    if (!freqs || !durs || count <= 0) return;
    for (int i = 0; i < count; i++) {
        if (freqs[i] > 0) beep(freqs[i], durs[i]);
        else delay(min(durs[i], 200));
    }
}

void AudioHandler::playWav(const char* path) {
    if (!audio_ok || !s_i2s_ready || !s_amp_enabled || !path || !path[0]) return;
    if (SD_MMC.cardType() == CARD_NONE) return;

    File f = SD_MMC.open(path, FILE_READ);
    if (!f) return;

    uint8_t hdr[44];
    if (f.read(hdr, 44) < 44 || memcmp(hdr, "RIFF", 4) != 0) {
        f.close();
        return;
    }
    uint16_t channels = hdr[22] | (hdr[23] << 8);
    if (channels < 1 || channels > 2) channels = 1;

    digitalWrite(PA_EN, HIGH);

    int16_t raw[256];
    int16_t stereo[512];
    float gain = (float)s_volume / 100.0f;

    while (f.available()) {
        size_t nbytes = f.read((uint8_t*)raw, sizeof(raw));
        size_t samples = nbytes / 2;
        if (samples == 0) break;

        size_t written = 0;
        if (channels == 1) {
            for (size_t i = 0; i < samples; i++) {
                int16_t s = (int16_t)(raw[i] * gain);
                stereo[i * 2]     = s;
                stereo[i * 2 + 1] = s;
            }
            i2s_channel_write(s_tx_chan, stereo, samples * 4, &written, pdMS_TO_TICKS(100));
        } else {
            for (size_t i = 0; i < samples; i++) {
                raw[i] = (int16_t)(raw[i] * gain);
            }
            i2s_channel_write(s_tx_chan, raw, samples * 2, &written, pdMS_TO_TICKS(100));
        }
    }

    f.close();
    digitalWrite(PA_EN, LOW);
}

void AudioHandler::recordWav(const char* path, int duration_ms) {
    if (!audio_ok || !s_i2s_ready || !s_rx_chan || !path || !path[0]) return;
    if (SD_MMC.cardType() == CARD_NONE) return;
    if (duration_ms < 100) duration_ms = 100;
    if (duration_ms > 15000) duration_ms = 15000;

    File f = SD_MMC.open(path, FILE_WRITE);
    if (!f) return;

    uint32_t total_samples = (uint32_t)((AUDIO_SAMPLE_RATE * (uint64_t)duration_ms) / 1000);
    uint32_t data_bytes = total_samples * 2; // 16-bit mono
    uint32_t riff_size = data_bytes + 36;
    uint32_t sample_rate = AUDIO_SAMPLE_RATE;
    uint32_t byte_rate = AUDIO_SAMPLE_RATE * 2;

    uint8_t hdr[44] = {
        'R','I','F','F',
        (uint8_t)(riff_size), (uint8_t)(riff_size >> 8), (uint8_t)(riff_size >> 16), (uint8_t)(riff_size >> 24),
        'W','A','V','E',
        'f','m','t',' ',
        16,0,0,0, 1,0, 1,0,
        (uint8_t)(sample_rate), (uint8_t)(sample_rate >> 8), (uint8_t)(sample_rate >> 16), (uint8_t)(sample_rate >> 24),
        (uint8_t)(byte_rate), (uint8_t)(byte_rate >> 8), (uint8_t)(byte_rate >> 16), (uint8_t)(byte_rate >> 24),
        2,0, 16,0,
        'd','a','t','a',
        (uint8_t)(data_bytes), (uint8_t)(data_bytes >> 8), (uint8_t)(data_bytes >> 16), (uint8_t)(data_bytes >> 24)
    };
    f.write(hdr, 44);

    int16_t mono[256];
    uint32_t captured = 0;
    while (captured < total_samples) {
        size_t chunk = min((size_t)256, (size_t)(total_samples - captured));
        size_t got = readMicSamples(mono, chunk, 50);
        if (got == 0) break;
        f.write((uint8_t*)mono, got * 2);
        captured += got;
    }
    f.close();
}

size_t AudioHandler::readMicSamples(int16_t* out, size_t max_samples, uint32_t timeout_ms) {
    if (!audio_ok || !s_i2s_ready || !s_rx_chan || !out || max_samples == 0) return 0;
    int16_t stereo[512];
    size_t want = min(max_samples, (size_t)256);
    size_t bytes_read = 0;
    if (i2s_channel_read(s_rx_chan, stereo, want * 4, &bytes_read, pdMS_TO_TICKS(timeout_ms)) != ESP_OK) {
        return 0;
    }
    size_t frames = bytes_read / 4;
    for (size_t i = 0; i < frames; i++) {
        out[i] = stereo[i * 2]; // Left channel mic
    }
    return frames;
}

void AudioHandler::setVolume(int vol) {
    s_volume = constrain(vol, 0, 100);
    if (audio_ok) {
        uint8_t vreg = (uint8_t)constrain((s_volume * 220) / 100, 0, 220);
        es8311_write(0x32, vreg);
    }
}

int AudioHandler::getVolume() {
    return s_volume;
}

void AudioHandler::setAmpPower(bool on) {
    s_amp_enabled = on;
    if (!on) digitalWrite(PA_EN, LOW);
}

bool AudioHandler::isAmpEnabled() {
    return s_amp_enabled;
}
