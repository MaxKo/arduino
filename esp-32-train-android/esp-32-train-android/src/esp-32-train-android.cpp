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
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString("H0 Station", 2, 2, 1);

  // Статус WiFi и IP
  int yPos = 16;
  int wifiStatus = WiFi.status();
  
  Serial.print("Display update - WiFi Status: ");
  Serial.print(wifiStatus);
  Serial.print(" | lastCommand: ");
  Serial.println(lastCommand);
  
  if (wifiStatus == WL_CONNECTED) {
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.drawString("WiFi: OK", 2, yPos, 1);
    
    // Форматируем IP адрес вручную
    uint32_t ip = WiFi.localIP();
    String ipStr = String((ip >> 0) & 0xFF) + "." + 
                   String((ip >> 8) & 0xFF) + "." + 
                   String((ip >> 16) & 0xFF) + "." + 
                   String((ip >> 24) & 0xFF);
    
    yPos += 12;
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    Serial.print("Drawing IP: ");
    Serial.println(ipStr);
    tft.drawString(ipStr, 2, yPos, 2);  // Более крупный шрифт
  } else {
    tft.setTextColor(TFT_ORANGE, TFT_BLACK);
    tft.drawString("WiFi: AP", 2, yPos, 1);
    
    // AP IP
    uint32_t apip = WiFi.softAPIP();
    String apStr = String((apip >> 0) & 0xFF) + "." + 
                   String((apip >> 8) & 0xFF) + "." + 
                   String((apip >> 16) & 0xFF) + "." + 
                   String((apip >> 24) & 0xFF);
    
    yPos += 12;
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.drawString(apStr, 2, yPos, 2);
  }

  // Статус PCA9685 (проверяем I2C)
  yPos += 16;
  Wire.beginTransmission(0x40);
  pca9685Status = (Wire.endTransmission() == 0);
  
  tft.setTextColor(pca9685Status ? TFT_GREEN : TFT_RED, TFT_BLACK);
  tft.drawString(pca9685Status ? "PCA: OK" : "PCA: ERR", 2, yPos, 1);

  // Последняя команда
  yPos += 12;
  tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
  tft.drawString("Cmd:", 2, yPos, 1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  String cmdDisplay = lastCommand;
  if (cmdDisplay.length() > 16) {
    cmdDisplay = cmdDisplay.substring(0, 16);
  }
  Serial.print("Drawing cmd: '");
  Serial.print(cmdDisplay);
  Serial.println("'");
  tft.drawString(cmdDisplay, 32, yPos, 1);

  // Режим работы
  yPos += 12;
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  String modeStr = isCalibrationMode ? "CALIB" : "WORK";
  tft.drawString(modeStr, 2, yPos, 1);

  // Текущее состояние
  yPos += 12;
  tft.setTextColor(isDivergent ? TFT_ORANGE : TFT_GREEN, TFT_BLACK);
  String stateStr = isDivergent ? "DIV" : "STR";
  tft.drawString(stateStr, 2, yPos, 1);

  // Текущий угол
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(String(currentLivePos) + "°", 32, yPos, 1);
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
