#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>

#define USER_SETUP_LOADED
#include "User_Setup.h"
#include <TFT_eSPI.h>

// Подключаем наши созданные модули из соседних вкладок
#include "interface.h"
#include "servo_control.h"

// Forward declarations for proper C++ support
String loadSavedWifiSsid();
String loadSavedWifiPass();
bool connectToIntranet();
void startAccessPoint();
void showNetworkStatus();
String wifiConfigPageHtml(const String& message = "");
void handleWifiConfig();
void handleWifiReset();
void setup();
void loop();

// Инициализация глобального железа
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
Preferences prefs;
TFT_eSPI tft = TFT_eSPI();
WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

// Настройки Wi-Fi
const char* fallbackSsid = "MiniLand-Central";
const char* fallbackPassword = "1234567890";
const char* wifiSsidKey = "wifi_ssid";
const char* wifiPassKey = "wifi_pass";

String savedWifiSsid = "";
String savedWifiPass = "";

String loadSavedWifiSsid() {
  return prefs.getString(wifiSsidKey, "");
}

String loadSavedWifiPass() {
  return prefs.getString(wifiPassKey, "");
}

bool connectToIntranet() {
  savedWifiSsid = loadSavedWifiSsid();
  savedWifiPass = loadSavedWifiPass();

  if (savedWifiSsid.length() == 0 || savedWifiPass.length() == 0) {
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(savedWifiSsid.c_str(), savedWifiPass.c_str());

  unsigned long start = millis();
  while (millis() - start < 15000) {
    if (WiFi.status() == WL_CONNECTED) {
      return true;
    }
    delay(250);
  }

  return false;
}

void startAccessPoint() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(fallbackSsid, fallbackPassword);
}

void showNetworkStatus() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString("H0 Modded Station", 10, 10, 2);

  if (WiFi.status() == WL_CONNECTED) {
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.drawString("WiFi: connected", 10, 40, 2);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString(WiFi.localIP().toString(), 10, 70, 3);
  } else {
    tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    tft.drawString("WiFi: fallback AP", 10, 40, 2);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString(WiFi.softAPIP().toString(), 10, 70, 3);
  }
}

// Выделение памяти под переменные
int posStraight = 90;   
int posDivergent = 120; 
bool isDivergent = false;
bool isCalibrationMode = false;
int currentLivePos = 90;

String wifiConfigPageHtml(const String& message) {
  String html = "";
  html += "<html><head><meta name='viewport' content='width=device-width,initial-scale=1.0'></head><body style='font-family:Arial;background:#111;color:#fff;padding:24px;max-width:420px;margin:0 auto'>";
  html += "<h2 style='color:#00ffcc'>WiFi Setup</h2>";
  if (message.length() > 0) {
    html += "<p style='color:#ffcc66'>" + message + "</p>";
  }
  html += "<form method='POST' action='/wifi'>";
  html += "<div style='margin:12px 0'>SSID:<br><input name='ssid' value='" + savedWifiSsid + "' style='width:100%;padding:10px;margin-top:8px'></div>";
  html += "<div style='margin:12px 0'>Password:<br><input type='password' name='password' value='" + savedWifiPass + "' style='width:100%;padding:10px;margin-top:8px'></div>";
  html += "<button type='submit' style='background:#00bcd4;color:#000;padding:12px 18px;border:none;border-radius:8px;font-weight:bold;width:100%'>Save and reboot</button>";
  html += "</form>";
  html += "<p style='margin-top:16px'><a href='/reset' style='color:#ffb300'>Reset saved WiFi</a></p>";
  html += "</body></html>";
  return html;
}

void handleWifiConfig() {
  if (server.hasArg("ssid") && server.hasArg("password")) {
    String ssid = server.arg("ssid");
    String password = server.arg("password");

    if (ssid.length() > 0 && password.length() > 0) {
      prefs.putString(wifiSsidKey, ssid);
      prefs.putString(wifiPassKey, password);
      savedWifiSsid = ssid;
      savedWifiPass = password;

      server.send(200, "text/html", wifiConfigPageHtml("Saved. Rebooting..."));
      delay(1000);
      ESP.restart();
      return;
    }

    server.send(200, "text/html", wifiConfigPageHtml("SSID and password are required."));
    return;
  }

  server.send(200, "text/html", wifiConfigPageHtml());
}

void handleWifiReset() {
  prefs.putString(wifiSsidKey, "");
  prefs.putString(wifiPassKey, "");
  savedWifiSsid = "";
  savedWifiPass = "";
  server.send(200, "text/html", wifiConfigPageHtml("Saved WiFi settings were cleared. Rebooting..."));
  delay(1000);
  ESP.restart();
}

void setup() {
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, TFT_BACKLIGHT_ON);

  // Настройка экрана LilyGO 1.14"
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString("H0 Modded Station", 10, 10, 2);

  // Достаем калибровки из памяти
  prefs.begin("turnout", false);
  posStraight = prefs.getInt("posS", 90);
  posDivergent = prefs.getInt("posD", 120);

  // Настройка шины I2C для PCA9685
  Wire.begin(21, 22); 
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);

  // Перевод серво в базовую точку
  currentLivePos = posStraight;
  pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos));

  bool connected = connectToIntranet();
  if (!connected) {
    startAccessPoint();
  }

  showNetworkStatus();

  // Привязка веб-страницы к серверу
  server.on("/", []() {
    if (WiFi.getMode() == WIFI_AP && WiFi.status() != WL_CONNECTED) {
      server.sendHeader("Location", "/wifi", true);
      server.send(302, "text/plain", "");
      return;
    }
    server.send_P(200, "text/html", htmlPage);
  });
  server.on("/wifi", HTTP_GET, handleWifiConfig);
  server.on("/wifi", HTTP_POST, handleWifiConfig);
  server.on("/reset", HTTP_GET, handleWifiReset);
  server.begin();
  
  // Привязка обработчика WebSockets
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
}

void loop() {
  server.handleClient();
  webSocket.loop();
  
  // Обновление таймера статуса (раз в секунду)
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 1000) {
    broadcastStatus();
    lastUpdate = millis();
  }
}
