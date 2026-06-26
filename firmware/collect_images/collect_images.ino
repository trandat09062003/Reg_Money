/*
 * Thu thap anh tien cho Edge Impulse (WiFi web server)
 *
 * === CHI CON CONG UART BEN TRAI (cong USB nap hong) ===
 * ARDUINO IDE > Tools:
 *   Board:              ESP32S3 Dev Module
 *   USB CDC On Boot:    Disabled        <-- BAT BUOC khi dung UART
 *   Upload Mode:        UART0 / Hardware CDC
 *   PSRAM:              OPI PSRAM
 *   Upload Speed:       115200          (giam neu nap loi)
 *   Port:               COM cua cong UART trai
 *
 * NAP CODE:
 *   1. Giu nut BOOT (GPIO0)
 *   2. Bam RESET (hoac rut/cam USB)
 *   3. Upload trong Arduino IDE
 *   4. Tha BOOT khi thay "Connecting..."
 *
 * SERIAL MONITOR: 115200, cung COM voi UART trai
 * RESET mem: nhan BOOT 1 lan
 */

#include <WiFi.h>
#include <WebServer.h>
#include "esp_camera.h"
#include "pins.h"

#define SERIAL_BAUD  115200

#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASS     "YOUR_WIFI_PASSWORD"
#define HOSTNAME      "gay-nguoi-mu-cam"

WebServer server(80);

static bool isCollecting = false;
static String collectLabel = "010000";
static uint32_t collectCount = 0;
static uint32_t lastCaptureMs = 0;

// Nút BOOT = GPIO0 — nhan 1 lan de reset mem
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

// Nhan BOOT 1 lan (canh xuong) -> reset mem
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

void blinkLed(int times, int ms = 150) {
    for (int i = 0; i < times; i++) {
        digitalWrite(PIN_LED_SOS, HIGH);
        delay(ms);
        digitalWrite(PIN_LED_SOS, LOW);
        delay(ms);
    }
}

bool initCamera() {
    camera_config_t config = {};
    config.pin_pwdn = CAM_PWDN_GPIO_NUM;
    config.pin_reset = CAM_RESET_GPIO_NUM;
    config.pin_xclk = CAM_XCLK_GPIO_NUM;
    config.pin_sccb_sda = CAM_SIOD_GPIO_NUM;
    config.pin_sccb_scl = CAM_SIOC_GPIO_NUM;
    config.pin_d7 = CAM_Y9_GPIO_NUM;
    config.pin_d6 = CAM_Y8_GPIO_NUM;
    config.pin_d5 = CAM_Y7_GPIO_NUM;
    config.pin_d4 = CAM_Y6_GPIO_NUM;
    config.pin_d3 = CAM_Y5_GPIO_NUM;
    config.pin_d2 = CAM_Y4_GPIO_NUM;
    config.pin_d1 = CAM_Y3_GPIO_NUM;
    config.pin_d0 = CAM_Y2_GPIO_NUM;
    config.pin_vsync = CAM_VSYNC_GPIO_NUM;
    config.pin_href = CAM_HREF_GPIO_NUM;
    config.pin_pclk = CAM_PCLK_GPIO_NUM;
    config.xclk_freq_hz = 20000000;
    config.ledc_timer = LEDC_TIMER_0;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.pixel_format = PIXFORMAT_JPEG;
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 12;
    config.fb_count = 2;
    config.grab_mode = CAMERA_GRAB_LATEST;

    if (psramFound()) {
        config.fb_location = CAMERA_FB_IN_PSRAM;
        Serial.printf("[CAM] PSRAM OK: %d KB\n", ESP.getPsramSize() / 1024);
    } else {
        Serial.println("[CAM] WARN: Khong co PSRAM -> dung DRAM, giam chat luong");
        config.fb_location = CAMERA_FB_IN_DRAM;
        config.frame_size = FRAMESIZE_QQVGA;
        config.fb_count = 1;
    }

    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK) {
        Serial.printf("[CAM] Init failed, error=0x%x\n", err);
        return false;
    }
    sensor_t* s = esp_camera_sensor_get();
    if (s) {
        s->set_vflip(s, 1);
        s->set_hmirror(s, 1);
    }
    return true;
}

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Thu thap anh - Gay Nguoi Mu</title>
<style>
*{box-sizing:border-box}
body{font-family:system-ui,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:16px;text-align:center}
h1{font-size:1.25rem;color:#38bdf8;margin:0 0 12px}
.card{background:#1e293b;border-radius:12px;padding:16px;margin:12px auto;max-width:520px}
img{width:100%;max-width:480px;border:3px solid #38bdf8;border-radius:8px;background:#000}
label{display:block;margin:8px 0 4px;color:#94a3b8;font-size:14px}
select,button{font-size:16px;padding:12px 16px;margin:6px;border-radius:8px;border:none}
select{width:100%;max-width:280px;background:#334155;color:#fff}
.btn-start{background:#16a34a;color:#fff;font-weight:bold;min-width:140px}
.btn-stop{background:#dc2626;color:#fff;font-weight:bold;min-width:140px;display:none}
.btn-stop.show{display:inline-block}
.btn-start.hide{display:none}
.status{font-size:18px;margin:12px 0;padding:10px;border-radius:8px;background:#0f172a}
.status.recording{color:#4ade80;border:2px solid #16a34a;animation:pulse 1s infinite}
.status.idle{color:#94a3b8}
.counter{font-size:28px;font-weight:bold;color:#facc15}
@keyframes pulse{50%{opacity:.7}}
.hint{font-size:13px;color:#64748b;margin-top:10px;line-height:1.5}
</style>
</head>
<body>
<h1>Thu thap anh tien VND</h1>
<div class="card">
  <label>Menh gia (ten thu muc):</label>
  <select id="label">
    <option value="000000">000000 - Khong co tien</option>
    <option value="001000">001000 - 1.000d</option>
    <option value="002000">002000 - 2.000d</option>
    <option value="005000">005000 - 5.000d</option>
    <option value="010000" selected>010000 - 10.000d</option>
    <option value="020000">020000 - 20.000d</option>
    <option value="050000">050000 - 50.000d</option>
    <option value="100000">100000 - 100.000d</option>
    <option value="200000">200000 - 200.000d</option>
    <option value="500000">500000 - 500.000d</option>
  </select>
  <br>
  <button class="btn-start" id="btnStart" onclick="startCollect()">BAT DAU LUU ANH</button>
  <button class="btn-stop" id="btnStop" onclick="stopCollect()">DUNG LUU</button>
  <div class="status idle" id="statusBox">
    San sang. Chon menh gia &rarr; Bat dau &rarr; Quay tien &rarr; Dung
  </div>
  <div>Da luu: <span class="counter" id="counter">0</span> anh</div>
</div>
<div class="card">
  <img id="preview" src="/capture" alt="camera">
</div>
<p class="hint">
  Khi dang luu: xoay / lat to tien nhieu goc, nen trang, du sang.<br>
  Anh tu dong tai ve may (thu muc Downloads).<br>
  Bam nut <b>BOOT</b> 1 lan de reset ESP32.
</p>
<script>
let collecting=false, localCount=0, previewTimer=null, saveTimer=null;

function refreshPreview(){
  document.getElementById('preview').src='/capture?t='+Date.now();
}

async function saveOneImage(){
  if(!collecting) return;
  const label=document.getElementById('label').value;
  try{
    const res=await fetch('/capture?save=1&t='+Date.now());
    if(!res.ok) return;
    const blob=await res.blob();
    const n=String(localCount).padStart(3,'0');
    const name=label+'_'+label+'_'+n+'.jpg';
    const a=document.createElement('a');
    a.href=URL.createObjectURL(blob);
    a.download=name;
    a.click();
    URL.revokeObjectURL(a.href);
    localCount++;
    document.getElementById('counter').textContent=localCount;
    refreshPreview();
  }catch(e){ console.error(e); }
}

async function startCollect(){
  const label=document.getElementById('label').value;
  localCount=0;
  document.getElementById('counter').textContent='0';
  await fetch('/start?label='+encodeURIComponent(label));
  collecting=true;
  document.getElementById('btnStart').classList.add('hide');
  document.getElementById('btnStop').classList.add('show');
  document.getElementById('label').disabled=true;
  const box=document.getElementById('statusBox');
  box.className='status recording';
  box.textContent='DANG LUU... Quay to tien, bam DUNG LUU khi xong';
  previewTimer=setInterval(refreshPreview,1500);
  saveTimer=setInterval(saveOneImage,900);
  saveOneImage();
}

async function stopCollect(){
  collecting=false;
  clearInterval(previewTimer);
  clearInterval(saveTimer);
  await fetch('/stop');
  document.getElementById('btnStart').classList.remove('hide');
  document.getElementById('btnStop').classList.remove('show');
  document.getElementById('label').disabled=false;
  const box=document.getElementById('statusBox');
  box.className='status idle';
  box.textContent='Da dung. Luu duoc '+localCount+' anh. Chon menh gia khac de tiep tuc.';
}

refreshPreview();
setInterval(refreshPreview,3000);
</script>
</body></html>
)rawliteral";

void handleCapture() {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
        server.send(503, "text/plain", "Camera fail");
        return;
    }

    bool countThis = isCollecting || server.hasArg("save");
    if (countThis && isCollecting) {
        collectCount++;
        lastCaptureMs = millis();
        Serial.printf("[SAVE] #%u | %s | %u bytes\n",
                      collectCount, collectLabel.c_str(), fb->len);
        digitalWrite(PIN_LED_SOS, (collectCount % 2) ? HIGH : LOW);
    }

    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(fb->len);
    server.send(200, "image/jpeg", "");
    WiFiClient client = server.client();
    client.write(fb->buf, fb->len);
    esp_camera_fb_return(fb);
}

void handleStart() {
    if (server.hasArg("label")) {
        collectLabel = server.arg("label");
    }
    isCollecting = true;
    collectCount = 0;
    lastCaptureMs = millis();
    digitalWrite(PIN_LED_SOS, HIGH);
    Serial.printf("\n[COLLECT] START label=%s\n", collectLabel.c_str());
    server.send(200, "application/json",
                "{\"ok\":true,\"collecting\":true,\"label\":\"" + collectLabel + "\"}");
}

void handleStop() {
    isCollecting = false;
    digitalWrite(PIN_LED_SOS, LOW);
    Serial.printf("[COLLECT] STOP - tong %u anh (%s)\n", collectCount, collectLabel.c_str());
    String json = "{\"ok\":true,\"collecting\":false,\"count\":" + String(collectCount) +
                  ",\"label\":\"" + collectLabel + "\"}";
    server.send(200, "application/json", json);
}

void handleStatus() {
    String json = "{\"collecting\":" + String(isCollecting ? "true" : "false") +
                  ",\"count\":" + String(collectCount) +
                  ",\"label\":\"" + collectLabel + "\"}";
    server.send(200, "application/json", json);
}

void setup() {
    // LED + BOOT truoc Serial de biet code da chay (3 nhap = setup bat dau)
    pinMode(PIN_BOOT_RESET, INPUT_PULLUP);
    bootBtnLast = digitalRead(PIN_BOOT_RESET);
    pinMode(PIN_LED_SOS, OUTPUT);
    digitalWrite(PIN_LED_SOS, LOW);
    blinkLed(3, 80);

    Serial.begin(SERIAL_BAUD);
    delay(500);  // UART trai - khong can cho USB CDC

    Serial.println();
    Serial.println("========================================");
    Serial.println("  Gay Nguoi Mu - Thu thap anh");
    Serial.println("========================================");
    Serial.printf("Chip: %s | CPU: %d MHz\n", ESP.getChipModel(), getCpuFrequencyMhz());
    Serial.printf("Free Heap: %d KB | PSRAM: %s\n",
                  ESP.getFreeHeap() / 1024,
                  psramFound() ? "CO" : "KHONG");
    Serial.println("Nhan BOOT 1 lan de RESET mem");
    Serial.flush();

    if (!psramFound()) {
        Serial.println("[WARN] Tools > PSRAM > OPI PSRAM > nap lai!");
    }

    Serial.println("[1/3] Khoi tao camera...");
    Serial.flush();
    if (!initCamera()) {
        Serial.println("[ERROR] Camera FAILED - LED nhap lien tuc, nhan BOOT de reset");
        while (true) {
            digitalWrite(PIN_LED_SOS, (millis() / 200) % 2);
            checkBootReset();
            delay(10);
        }
    }
    Serial.println("[1/3] Camera OK");
    blinkLed(1, 300);

    Serial.println("[2/3] Ket noi WiFi...");
    WiFi.mode(WIFI_STA);
    WiFi.setHostname(HOSTNAME);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.printf("       SSID: %s\n", WIFI_SSID);
    Serial.flush();

    uint32_t wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED) {
        waitWithBootReset(500);
        Serial.print(".");
        digitalWrite(PIN_LED_SOS, (millis() / 500) % 2);
        if (millis() - wifiStart > 60000) {
            Serial.println("\n[ERROR] WiFi timeout 60s - kiem tra SSID/mat khau 2.4GHz");
            wifiStart = millis();
        }
    }
    digitalWrite(PIN_LED_SOS, LOW);
    Serial.println();
    Serial.println("[2/3] WiFi OK");
    blinkLed(2, 100);

    Serial.println("[3/3] Web server...");
    Serial.print("       IP: http://");
    Serial.println(WiFi.localIP());
    Serial.println("       Mo IP tren trinh duyet de chup anh");
    Serial.println("========================================");
    Serial.flush();

    server.on("/", []() { server.send(200, "text/html", INDEX_HTML); });
    server.on("/capture", handleCapture);
    server.on("/start", handleStart);
    server.on("/stop", handleStop);
    server.on("/status", handleStatus);
    server.begin();
}

void loop() {
    server.handleClient();
    checkBootReset();

    // LED nhap cham khi dang thu thap (neu khong vua chup)
    if (isCollecting && millis() - lastCaptureMs > 400) {
        digitalWrite(PIN_LED_SOS, (millis() / 300) % 2);
    }
}
