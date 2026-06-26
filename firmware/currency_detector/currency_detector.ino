/*
 * Nhan dien tien VND - Edge Impulse (Object Detection)
 * Theo huong dan: https://circuitdigest.com/microcontroller-projects/esp32-cam-currency-recognition-using-edge-impulse
 *
 * TRUOC KHI NAP:
 * 1. Train model tren Edge Impulse Studio (Object Detection, 96x96, Grayscale)
 * 2. Deployment -> Arduino library -> Espressif ESP-EYE (ESP32 240MHz)
 * 3. Copy thu muc *_inferencing vao Arduino/libraries
 * 4. Doi dong #include ben duoi cho dung ten project Edge Impulse
 */

// ===== Library: gay_nguoi_mu_vnd_inferencing (Edge Impulse deploy) =====
#include <gay_nguoi_mu_vnd_inferencing.h>

#include "esp_camera.h"
#include "edge-impulse-sdk/dsp/image/image.hpp"
#include "pins.h"

#define EI_CAMERA_RAW_FRAME_BUFFER_COLS  320
#define EI_CAMERA_RAW_FRAME_BUFFER_ROWS  240
#define EI_CAMERA_FRAME_BYTE_SIZE        3

static bool debug_nn = false;
static bool is_initialised = false;
uint8_t* snapshot_buf = nullptr;

static camera_config_t camera_config = {
    .pin_pwdn = CAM_PWDN_GPIO_NUM,
    .pin_reset = CAM_RESET_GPIO_NUM,
    .pin_xclk = CAM_XCLK_GPIO_NUM,
    .pin_sccb_sda = CAM_SIOD_GPIO_NUM,
    .pin_sccb_scl = CAM_SIOC_GPIO_NUM,
    .pin_d7 = CAM_Y9_GPIO_NUM,
    .pin_d6 = CAM_Y8_GPIO_NUM,
    .pin_d5 = CAM_Y7_GPIO_NUM,
    .pin_d4 = CAM_Y6_GPIO_NUM,
    .pin_d3 = CAM_Y5_GPIO_NUM,
    .pin_d2 = CAM_Y4_GPIO_NUM,
    .pin_d1 = CAM_Y3_GPIO_NUM,
    .pin_d0 = CAM_Y2_GPIO_NUM,
    .pin_vsync = CAM_VSYNC_GPIO_NUM,
    .pin_href = CAM_HREF_GPIO_NUM,
    .pin_pclk = CAM_PCLK_GPIO_NUM,
    .xclk_freq_hz = 20000000,
    .ledc_timer = LEDC_TIMER_0,
    .ledc_channel = LEDC_CHANNEL_0,
    .pixel_format = PIXFORMAT_JPEG,
    .frame_size = FRAMESIZE_QVGA,
    .jpeg_quality = 12,
    .fb_count = 1,
    .fb_location = CAMERA_FB_IN_PSRAM,
    .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
};

bool ei_camera_init(void);
void ei_camera_deinit(void);
bool ei_camera_capture(uint32_t img_width, uint32_t img_height, uint8_t* out_buf);
static int ei_camera_get_data(size_t offset, size_t length, float* out_ptr);

// Nút BOOT = GPIO0 — nhấn 1 lần để reset mềm
#define PIN_BOOT_RESET  PIN_BTN_SOS

static bool bootBtnLast = HIGH;
static uint32_t bootBtnLastMs = 0;

void softReset(const char* reason) {
    Serial.println();
    Serial.println("=========================================");
    Serial.printf("[BOOT] %s\n", reason);
    Serial.println("[BOOT] Dang reset ESP32-S3...");
    Serial.println("=========================================");
    Serial.flush();
    digitalWrite(PIN_LED_SOS, HIGH);
    delay(400);
    ESP.restart();
}

void checkBootReset() {
    bool pressed = (digitalRead(PIN_BOOT_RESET) == LOW);
    uint32_t now = millis();

    if (pressed != bootBtnLast && (now - bootBtnLastMs) > 80) {
        bootBtnLastMs = now;
        bootBtnLast = pressed;
        if (pressed) {
            softReset("Nhan BOOT 1 lan - reset mem");
        }
    }
}

void waitWithBootReset(uint32_t intervalMs) {
    uint32_t start = millis();
    while (millis() - start < intervalMs) {
        checkBootReset();
        delay(10);
    }
}

void blinkLed(int times) {
    pinMode(PIN_LED_SOS, OUTPUT);
    for (int i = 0; i < times; i++) {
        digitalWrite(PIN_LED_SOS, HIGH);
        delay(120);
        digitalWrite(PIN_LED_SOS, LOW);
        delay(120);
    }
}

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 3000) {
        delay(10);
    }

    pinMode(PIN_BTN_SOS, INPUT_PULLUP);
    pinMode(PIN_LED_SOS, OUTPUT);
    digitalWrite(PIN_LED_SOS, LOW);

    Serial.println("\n=== Gay Nguoi Mu - Edge Impulse Currency Detector ===");

    if (!psramFound()) {
        Serial.println("[WARN] PSRAM not found! Tools > PSRAM > OPI PSRAM");
    }

    if (!ei_camera_init()) {
        Serial.println("[ERROR] Camera init failed!");
        blinkLed(5);
        return;
    }
    Serial.println("Camera OK");

    size_t snap_size = EI_CAMERA_RAW_FRAME_BUFFER_COLS * EI_CAMERA_RAW_FRAME_BUFFER_ROWS * EI_CAMERA_FRAME_BYTE_SIZE;
    if (psramFound()) {
        snapshot_buf = (uint8_t*)ps_malloc(snap_size);
    } else {
        snapshot_buf = (uint8_t*)malloc(snap_size);
    }
    if (!snapshot_buf) {
        Serial.println("[ERROR] Snapshot buffer alloc failed!");
        blinkLed(5);
        return;
    }
    Serial.printf("Snapshot buffer: %u bytes (%s)\n", (unsigned)snap_size,
                  psramFound() ? "PSRAM" : "internal RAM");

    Serial.println("Starting inference in 2 seconds...");
    waitWithBootReset(2000);
}

void loop() {
    checkBootReset();

    if (ei_sleep(5) != EI_IMPULSE_OK) {
        return;
    }

    if (!snapshot_buf) {
        ei_printf("ERR: Snapshot buffer not allocated!\n");
        return;
    }

    ei::signal_t signal;
    signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
    signal.get_data = &ei_camera_get_data;

    if (!ei_camera_capture((size_t)EI_CLASSIFIER_INPUT_WIDTH, (size_t)EI_CLASSIFIER_INPUT_HEIGHT, snapshot_buf)) {
        ei_printf("Failed to capture image\r\n");
        return;
    }

    ei_impulse_result_t result = {0};
    EI_IMPULSE_ERROR err = run_classifier(&signal, &result, debug_nn);
    if (err != EI_IMPULSE_OK) {
        ei_printf("ERR: Failed to run classifier (%d)\n", err);
        return;
    }

    ei_printf("Predictions (DSP: %d ms, Classification: %d ms):\n",
              result.timing.dsp, result.timing.classification);

#if EI_CLASSIFIER_OBJECT_DETECTION == 1
    bool detected = false;
    ei_printf("Object detection:\r\n");
    for (uint32_t i = 0; i < result.bounding_boxes_count; i++) {
        ei_impulse_result_bounding_box_t bb = result.bounding_boxes[i];
        if (bb.value == 0) {
            continue;
        }
        detected = true;
        ei_printf("  %s (%.2f) [x:%u y:%u w:%u h:%u]\r\n",
                  bb.label, bb.value, bb.x, bb.y, bb.width, bb.height);
        Serial.printf("TIEN: %s | do tin cay: %.0f%%\n", bb.label, bb.value * 100.0f);
    }
    if (detected) {
        digitalWrite(PIN_LED_SOS, HIGH);
        waitWithBootReset(300);
        digitalWrite(PIN_LED_SOS, LOW);
    }
#else
    ei_printf("Classification:\r\n");
    for (uint16_t i = 0; i < EI_CLASSIFIER_LABEL_COUNT; i++) {
        ei_printf("  %s: %.5f\r\n", ei_classifier_inferencing_categories[i],
                  result.classification[i].value);
    }
#endif

}

bool ei_camera_init(void) {
    if (is_initialised) {
        return true;
    }

    esp_err_t err = esp_camera_init(&camera_config);
    if (err != ESP_OK) {
        Serial.printf("Camera init failed: 0x%x\n", err);
        return false;
    }

    sensor_t* s = esp_camera_sensor_get();
    if (s) {
        s->set_vflip(s, 1);
        s->set_hmirror(s, 1);
    }

    is_initialised = true;
    return true;
}

void ei_camera_deinit(void) {
    esp_camera_deinit();
    is_initialised = false;
}

bool ei_camera_capture(uint32_t img_width, uint32_t img_height, uint8_t* out_buf) {
    if (!is_initialised) {
        return false;
    }

    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
        return false;
    }

    bool converted = fmt2rgb888(fb->buf, fb->len, PIXFORMAT_JPEG, snapshot_buf);
    esp_camera_fb_return(fb);
    if (!converted) {
        return false;
    }

    if (img_width != EI_CAMERA_RAW_FRAME_BUFFER_COLS ||
        img_height != EI_CAMERA_RAW_FRAME_BUFFER_ROWS) {
        ei::image::processing::crop_and_interpolate_rgb888(
            out_buf,
            EI_CAMERA_RAW_FRAME_BUFFER_COLS,
            EI_CAMERA_RAW_FRAME_BUFFER_ROWS,
            out_buf,
            img_width,
            img_height);
    }

    return true;
}

static int ei_camera_get_data(size_t offset, size_t length, float* out_ptr) {
    size_t pixel_ix = offset * 3;
    size_t pixels_left = length;
    size_t out_ptr_ix = 0;

    while (pixels_left != 0) {
        // BGR -> RGB (esp32-camera)
        out_ptr[out_ptr_ix] = (snapshot_buf[pixel_ix + 2] << 16) +
                              (snapshot_buf[pixel_ix + 1] << 8) +
                              snapshot_buf[pixel_ix];
        out_ptr_ix++;
        pixel_ix += 3;
        pixels_left--;
    }
    return 0;
}

#if !defined(EI_CLASSIFIER_SENSOR) || EI_CLASSIFIER_SENSOR != EI_CLASSIFIER_SENSOR_CAMERA
#error "Model phai duoc train voi sensor Camera tren Edge Impulse"
#endif
