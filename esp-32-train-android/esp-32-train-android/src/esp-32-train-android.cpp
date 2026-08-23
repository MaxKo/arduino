#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>

#define USER_SETUP_LOADED
#include "User_Setup.h"
#include <TFT_eSPI.h>

// Подключаем наши созданные модули из соседних вкладок
#include "interface.h"
#include "servo_control.h"
#include "wifi_config.h"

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
  
  // Заголовок
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("H0 Station", 5, 5);
  
  IPAddress currentIP = WiFi.localIP();
  String ipString = (WiFi.status() == WL_CONNECTED) ? currentIP.toString() : "192.168.4.1";
  
  // Статус WiFi
  tft.setTextColor(WiFi.status() == WL_CONNECTED ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
  tft.setTextSize(1);
  tft.drawString(WiFi.status() == WL_CONNECTED ? "WiFi: CONNECTED" : "WiFi: ACCESS POINT", 5, 30);
  
  // IP Адрес - уменьшим размер, чтобы не вылезал
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setTextSize(2); // Было 3, стало 2 для надежности
  tft.drawString(ipString, 5, 50);
  
  // Разделительная линия
  tft.drawFastHLine(0, 80, 240, TFT_DARKGREY);
  
  // Команда
  tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
  tft.setTextSize(1);
  tft.drawString("LAST COMMAND:", 5, 90);
  
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  // Если команда слишком длинная, она может вылезти. Ограничим вывод.
  tft.drawString(lastCommand.substring(0, 15), 5, 110);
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
  String html = String(wifiConfigHtml);
  
  String msgHtml = "";
  if (message.length() > 0) {
    msgHtml = "<div class='msg'>" + message + "</div>";
  }
  
  html.replace("%MESSAGE%", msgHtml);
  html.replace("%SSID%", savedWifiSsid);
  html.replace("%PASS%", savedWifiPass);
  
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
