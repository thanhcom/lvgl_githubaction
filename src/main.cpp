#include <Arduino.h>
#include <lvgl.h>
#include "ui/ui.h"

#if LV_USE_TFT_ESPI
#include <TFT_eSPI.h>
#endif

#include <WiFi.h>
#include <esp_now.h>
#include "esp_wifi.h"
#include "esp_heap_caps.h"

// ================= CONFIG =================
#define TFT_HOR_RES   240
#define TFT_VER_RES   320
#define TFT_ROTATION  LV_DISPLAY_ROTATION_90

// 🔥 buffer tối ưu
#define DRAW_BUF_LINES 20
#define DRAW_BUF_SIZE (TFT_HOR_RES * DRAW_BUF_LINES * (LV_COLOR_DEPTH / 8))

uint8_t *draw_buf;

// MAC receiver
uint8_t receiverMac[] = {0xCC, 0xDB, 0xA7, 0x13, 0xA2, 0xCC};

// data struct
typedef struct {
  int value;
} Data;

Data data;

unsigned long last_send = 0;
bool sw_status = false;

// ================= UI =================
void control_my_switch(bool turn_on) {
    if (!objects.my_switch) return;

    if (turn_on) {
        lv_obj_add_state(objects.my_switch, LV_STATE_CHECKED);
        lv_label_set_text(objects.txt_name, "Bật Đèn");
        lv_obj_set_style_text_color(objects.txt_name, lv_palette_main(LV_PALETTE_RED), 0);
    } else {
        lv_obj_remove_state(objects.my_switch, LV_STATE_CHECKED);
        lv_label_set_text(objects.txt_name, "Tắt Đèn");
        lv_obj_set_style_text_color(objects.txt_name, lv_palette_main(LV_PALETTE_BLUE), 0);
    }

    lv_obj_invalidate(objects.my_switch);
}

// ================= LVGL =================
static uint32_t my_tick(void) {
    return millis();
}

// ================= ESP-NOW =================
// Thay đổi dòng này:
// void onSent(const wifi_tx_info_t *info, esp_now_send_status_t status)

// Thành dòng này:
void onSent(const uint8_t *mac_addr, esp_now_send_status_t status) {
    Serial.print("\r\nLast Packet Send Status:\t");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
    
    // Nếu bạn muốn in địa chỉ MAC đã gửi tới:
    Serial.print("Sent to: ");
    for (int i = 0; i < 6; i++) {
        Serial.printf("%02X", mac_addr[i]);
        if (i < 5) Serial.print(":");
    }
    Serial.println();
}

void init_espnow() {
    WiFi.mode(WIFI_STA);

    // giảm RAM + ổn định
    esp_wifi_set_ps(WIFI_PS_NONE);

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW init fail");
        return;
    }

    esp_now_register_send_cb(onSent);

    // add peer
    esp_now_peer_info_t peerInfo = {};
    memcpy(peerInfo.peer_addr, receiverMac, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("Add peer fail");
        return;
    }

    Serial.println("ESP-NOW ready");
}

// ================= SETUP =================
void setup() {
    Serial.begin(115200);

    // 🔥 buffer DMA (quan trọng nhất)
    draw_buf = (uint8_t*) heap_caps_malloc(DRAW_BUF_SIZE, MALLOC_CAP_DMA);

    if (!draw_buf) {
        Serial.println("Buffer alloc fail!");
        while (1);
    }

    lv_init();
    lv_tick_set_cb(my_tick);

    lv_display_t *disp;
    disp = lv_tft_espi_create(TFT_HOR_RES, TFT_VER_RES, draw_buf, DRAW_BUF_SIZE);
    lv_display_set_rotation(disp, TFT_ROTATION);

    ui_init();

    init_espnow();

    Serial.println("Setup done");
}

// ================= LOOP =================
void loop() {
    lv_timer_handler();
    ui_tick();

    // gửi mỗi 3s
    if (millis() - last_send > 3000) {
        last_send = millis();

        // toggle UI
        sw_status = !sw_status;
        control_my_switch(sw_status);

        // random data
        data.value = random(0, 2000);

        // gửi ESP-NOW
        esp_err_t result = esp_now_send(receiverMac, (uint8_t*)&data, sizeof(data));

        if (result != ESP_OK) {
            Serial.println("Send call FAIL");
        }

        // 🔥 update UI chuẩn (không dùng String)
        lv_label_set_text_fmt(objects.txtbtndata, "%d", data.value);

        Serial.print("Value: ");
        Serial.println(data.value);
    }

    delay(2); // giảm lag UI
}