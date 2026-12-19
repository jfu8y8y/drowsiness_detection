#include <w.g2z-project-1_inferencing.h>
#include "edge-impulse-sdk/dsp/image/image.hpp"
#include "esp_camera.h"
#include "img_converters.h"

// ================= بنّات كاميرا ESP32-S3 CAM (OV2640) =================
#define PWDN_GPIO_NUM     -1
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM     15
#define SIOD_GPIO_NUM     4
#define SIOC_GPIO_NUM     5

#define Y9_GPIO_NUM       16
#define Y8_GPIO_NUM       17
#define Y7_GPIO_NUM       18
#define Y6_GPIO_NUM       12
#define Y5_GPIO_NUM       10
#define Y4_GPIO_NUM       8
#define Y3_GPIO_NUM       9
#define Y2_GPIO_NUM       11
#define VSYNC_GPIO_NUM    6
#define HREF_GPIO_NUM     7
#define PCLK_GPIO_NUM     13

// ================= بنّات الإنذار والمحرك =================
#define BUZZER_PIN        1
#define LED_RED_PIN       42
#define LED_GREEN_PIN     2

#define MOTOR_ENA         14
#define MOTOR_IN1         21
#define MOTOR_IN2         47

// ================= إعدادات التحسس =================
#define DROWSY_THRESHOLD  0.60f
#define AWAKE_THRESHOLD   0.60f

int drowsyCount = 0;   // عداد بسيط من 0 إلى 4
uint8_t *snapshot_buf = nullptr;

static int ei_camera_get_data(size_t offset, size_t length, float *out_ptr) {
    size_t pixel_ix = offset * 3;
    size_t pixels_left = length;
    size_t out_ptr_ix = 0;

    while (pixels_left != 0) {
        out_ptr[out_ptr_ix] = (snapshot_buf[pixel_ix] << 16) +
                              (snapshot_buf[pixel_ix + 1] << 8) +
                               snapshot_buf[pixel_ix + 2];
        out_ptr_ix++;
        pixel_ix += 3;
        pixels_left--;
    }
    return 0;
}

void setCarState(bool stopCar) {
    if (stopCar) {
        digitalWrite(BUZZER_PIN, HIGH);
        digitalWrite(LED_RED_PIN, HIGH);
        digitalWrite(LED_GREEN_PIN, LOW);
        digitalWrite(MOTOR_ENA, LOW);
        digitalWrite(MOTOR_IN1, LOW);
        digitalWrite(MOTOR_IN2, LOW);
    } else {
        digitalWrite(BUZZER_PIN, LOW);
        digitalWrite(LED_RED_PIN, LOW);
        digitalWrite(LED_GREEN_PIN, HIGH);
        digitalWrite(MOTOR_IN1, HIGH);
        digitalWrite(MOTOR_IN2, LOW);
        digitalWrite(MOTOR_ENA, HIGH);
    }
}

void setup() {
    Serial.begin(115200);

    pinMode(BUZZER_PIN, OUTPUT);
    pinMode(LED_RED_PIN, OUTPUT);
    pinMode(LED_GREEN_PIN, OUTPUT);
    pinMode(MOTOR_ENA, OUTPUT);
    pinMode(MOTOR_IN1, OUTPUT);
    pinMode(MOTOR_IN2, OUTPUT);

    setCarState(false);

    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;
    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;
    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;
    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;
    config.xclk_freq_hz = 20000000;
    config.pixel_format = PIXFORMAT_RGB565;
    config.frame_size = FRAMESIZE_96X96;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_PSRAM;
    config.grab_mode = CAMERA_GRAB_LATEST;

    if (esp_camera_init(&config) != ESP_OK) {
        Serial.println("Camera Init Failed!");
        while (1);
    }

    snapshot_buf = (uint8_t*)ps_malloc(EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT * 3);
    if (!snapshot_buf) {
        Serial.println("PSRAM Error! Enable OPI PSRAM in Tools.");
        while (1);
    }

    Serial.println("Ready.");
}

void loop() {
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) return;

    bool converted = fmt2rgb888(fb->buf, fb->len, PIXFORMAT_RGB565, snapshot_buf);
    esp_camera_fb_return(fb);
    if (!converted) return;

    ei::signal_t signal;
    signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
    signal.get_data = &ei_camera_get_data;
    ei_impulse_result_t result = { 0 };
    if (run_classifier(&signal, &result, false) != EI_IMPULSE_OK) return;

    float maxDrowsy = 0.0f;
    float maxAwake  = 0.0f;

#if EI_CLASSIFIER_OBJECT_DETECTION == 1
    for (uint32_t i = 0; i < result.bounding_boxes_count; i++) {
        ei_impulse_result_bounding_box_t bb = result.bounding_boxes[i];
        if (strcmp(bb.label, "drowsy") == 0 && bb.value > maxDrowsy) {
            maxDrowsy = bb.value;
        } else if (strcmp(bb.label, "awake") == 0 && bb.value > maxAwake) {
            maxAwake = bb.value;
        }
    }
#endif

    if (maxDrowsy >= DROWSY_THRESHOLD) {
        if (drowsyCount < 4) drowsyCount++;
    } else {
        if (drowsyCount > 0) drowsyCount--;
    }

    if (drowsyCount >= 3) {
        setCarState(true);
    } else if (drowsyCount == 0) {
        setCarState(false);
    }

    Serial.printf("Awake: %.2f | Drowsy: %.2f | Count: %d/4\n", maxAwake, maxDrowsy, drowsyCount);
}