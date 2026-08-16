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

  Serial.println("=== WiFi Connection Attempt ===");
  Serial.print("Saved SSID: ");
  Serial.println(savedWifiSsid.length() > 0 ? savedWifiSsid : "(empty)");
  Serial.print("Saved Pass: ");
  Serial.println(savedWifiPass.length() > 0 ? "***" : "(empty)");

  if (savedWifiSsid.length() == 0 || savedWifiPass.length() == 0) {
    Serial.println("No saved WiFi credentials. Will use AP mode.");
    return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(savedWifiSsid.c_str(), savedWifiPass.c_str());

  unsigned long start = millis();
  Serial.println("Connecting to WiFi...");
  
  int attempt = 0;
  while (millis() - start < 15000) {
    int status = WiFi.status();
    Serial.print(".");
    
    if (status == WL_CONNECTED) {
      Serial.println("\n✓ Connected!");
      Serial.print("IP: ");
      Serial.println(WiFi.localIP());
      return true;
    }
    
    delay(250);
    attempt++;
    if (attempt % 8 == 0) {
      Serial.printf(" [%ds] Status: %d\n", (millis() - start) / 1000, status);
    }
  }

  Serial.println("\n✗ WiFi connection timeout");
  return false;
}

void startAccessPoint() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(fallbackSsid, fallbackPassword);
}

void showNetworkStatus() {
  static unsigned long lastDisplay = 0;
  if (millis() - lastDisplay < 100) return;  // Не обновлять чаще чем 100мс
  lastDisplay = millis();
  
  tft.fillScreen(TFT_BLACK);
  
  // Заголовок
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setTextSize(1);
  tft.drawString("H0 Station", 0, 0);
  
  // Проверяем реальный IP адрес (не 0.0.0.0)
  IPAddress staIP = WiFi.localIP();
  uint32_t ipValue = (uint32_t)staIP;
  
  if (ipValue != 0) {
    // Есть реальный IP адрес - показываем его
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setTextSize(1);
    tft.drawString("WiFi: OK", 0, 12);
    
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setTextSize(2);
    
    // Формируем строку IP
    char ipStr[20];
    sprintf(ipStr, "%d.%d.%d.%d", 
      (ipValue >> 0) & 0xFF,
      (ipValue >> 8) & 0xFF,
      (ipValue >> 16) & 0xFF,
      (ipValue >> 24) & 0xFF);
    
    tft.drawString(ipStr, 0, 24);
    
    Serial.print("Display: WiFi OK | IP: ");
    Serial.println(ipStr);
  } else {
    // AP режим
    tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    tft.setTextSize(1);
    tft.drawString("WiFi: AP", 0, 12);
    
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setTextSize(2);
    tft.drawString("192.168.4.1", 0, 24);
    
    Serial.println("Display: WiFi AP mode");
  }
  
  // Последняя команда (маленьким шрифтом внизу)
  tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
  tft.setTextSize(1);
  tft.drawString("Cmd: " + lastCommand, 0, 110);
  
  Serial.print("Cmd: ");
  Serial.println(lastCommand);
}

// Выделение памяти под переменные
int posStraight = 90;   
int posDivergent = 120; 
bool isDivergent = false;
bool isCalibrationMode = false;
int currentLivePos = 90;
String lastCommand = "Init";
bool pca9685Status = false;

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
  Serial.begin(115200);
  delay(500);
  Serial.println("\n\nStarting H0 Station...");
  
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
    Serial.println("WiFi connection failed, starting AP mode...");
    startAccessPoint();
  } else {
    Serial.print("Connected to WiFi: ");
    Serial.println(WiFi.localIP());
  }

  showNetworkStatus();
  Serial.println("Display initialized");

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
  
  // Обновление таймера статуса и экрана (раз в секунду)
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 1000) {
    broadcastStatus();
    showNetworkStatus();  // Обновляем экран с текущим IP и командой
    lastUpdate = millis();
  }
}
