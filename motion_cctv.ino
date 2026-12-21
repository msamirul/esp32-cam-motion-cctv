/*
  ESP32-CAM Motion Snapshot CCTV
  ------------------------------
  - PIR sensor detects motion
  - Camera captures a burst of JPEG images (default 10)
  - Images are saved on the SD card, one folder per event
  - Built-in Wi-Fi web page (password protected) lists and shows the saved images

  Board : AI-Thinker ESP32-CAM
  License: MIT
*/

#include "esp_camera.h"
#include "FS.h"
#include "SD_MMC.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include <WiFi.h>
#include <WebServer.h>
#include <time.h>

// ====================== USER SETTINGS ======================
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

const char* WEB_USER = "admin";        // change these!
const char* WEB_PASS = "change-me";

const int  PIR_PIN         = 13;       // PIR OUT -> GPIO13
const int  BURST_COUNT     = 10;       // images per motion event (at least 10)
const int  BURST_DELAY_MS  = 100;      // pause between images
const int  COOLDOWN_MS     = 5000;     // wait after a burst before the next one
const long GMT_OFFSET_SEC  = 8 * 3600; // Malaysia (UTC+8)
const char* DEVICE_NAME    = "cctv1";  // change per unit: cctv2, cctv3 ...
// ===========================================================

// AI-Thinker ESP32-CAM pin map
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

WebServer server(80);
unsigned long lastBurst = 0;
bool sdReady = false;

// ---------- camera ----------
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode = CAMERA_GRAB_LATEST;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_SVGA;   // 800x600
    config.jpeg_quality = 12;
    config.fb_count = 2;
    config.fb_location = CAMERA_FB_IN_PSRAM;
  } else {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 15;
    config.fb_count = 1;
    config.fb_location = CAMERA_FB_IN_DRAM;
  }
  return esp_camera_init(&config) == ESP_OK;
}

// ---------- helpers ----------
String eventFolderName() {
  struct tm t;
  char buf[32];
  if (getLocalTime(&t, 200)) {
    strftime(buf, sizeof(buf), "/%Y%m%d_%H%M%S", &t);
    return String(buf);
  }
  return "/ev_" + String(millis());   // fallback if time is not synced
}

void captureBurst() {
  if (!sdReady) return;
  String folder = eventFolderName();
  SD_MMC.mkdir(folder);

  // throw away one stale frame
  camera_fb_t* fb = esp_camera_fb_get();
  if (fb) esp_camera_fb_return(fb);

  for (int i = 0; i < BURST_COUNT; i++) {
    fb = esp_camera_fb_get();
    if (!fb) { Serial.println("Capture failed"); continue; }
    String path = folder + "/img_" + String(i + 1) + ".jpg";
    File f = SD_MMC.open(path, FILE_WRITE);
    if (f) { f.write(fb->buf, fb->len); f.close(); }
    esp_camera_fb_return(fb);
    delay(BURST_DELAY_MS);
  }
  Serial.println("Saved burst: " + folder);
}

// ---------- web server ----------
bool authOK() {
  if (!server.authenticate(WEB_USER, WEB_PASS)) {
    server.requestAuthentication();
    return false;
  }
  return true;
}

bool safePath(const String& p) {
  return p.startsWith("/") && p.indexOf("..") < 0;
}

void handleRoot() {
  if (!authOK()) return;
  String html = "<html><head><meta name='viewport' content='width=device-width'>"
                "<title>" + String(DEVICE_NAME) + "</title></head><body>"
                "<h2>" + String(DEVICE_NAME) + " - motion events</h2>";
  File root = SD_MMC.open("/");
  File entry = root.openNextFile();
  while (entry) {
    if (entry.isDirectory()) {
      String name = String(entry.name());
      html += "<p><a href='/event?d=/" + name + "'>" + name + "</a></p>";
    }
    entry = root.openNextFile();
  }
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleEvent() {
  if (!authOK()) return;
  String dir = server.arg("d");
  if (!safePath(dir)) { server.send(400, "text/plain", "bad path"); return; }
  String html = "<html><head><meta name='viewport' content='width=device-width'></head><body>"
                "<a href='/'>&larr; back</a><h3>" + dir + "</h3>";
  File d = SD_MMC.open(dir);
  File f = d.openNextFile();
  while (f) {
    String p = dir + "/" + String(f.name());
    html += "<img src='/file?p=" + p + "' width='320'> ";
    f = d.openNextFile();
  }
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleFile() {
  if (!authOK()) return;
  String p = server.arg("p");
  if (!safePath(p)) { server.send(400, "text/plain", "bad path"); return; }
  File f = SD_MMC.open(p);
  if (!f) { server.send(404, "text/plain", "not found"); return; }
  server.streamFile(f, "image/jpeg");
  f.close();
}

// ---------- setup / loop ----------
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);   // avoid brown-out resets on weak USB power
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);

  if (!initCamera()) { Serial.println("Camera init failed"); return; }

  // 1-bit SD mode keeps GPIO4 (flash LED) and GPIO13 free
  sdReady = SD_MMC.begin("/sdcard", true);
  Serial.println(sdReady ? "SD ready" : "SD mount failed");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(300);
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Wi-Fi OK, open http://" + WiFi.localIP().toString());
    configTime(GMT_OFFSET_SEC, 0, "pool.ntp.org");
  } else {
    Serial.println("Wi-Fi failed (still capturing to SD)");
  }

  server.on("/", handleRoot);
  server.on("/event", handleEvent);
  server.on("/file", handleFile);
  server.begin();
}

void loop() {
  server.handleClient();
  if (digitalRead(PIR_PIN) == HIGH && millis() - lastBurst > COOLDOWN_MS) {
    Serial.println("Motion!");
    captureBurst();
    lastBurst = millis();
  }
}
