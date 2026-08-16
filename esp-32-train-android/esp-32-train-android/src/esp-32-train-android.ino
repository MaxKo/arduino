#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>

#define USER_SETUP_LOADED
#include "User_Setup.h"
#include <TFT_eSPI.h>

// Подключаем наши созданные модули из соседних вкладок
#include "interface.h"
#include "servo_control.h"

// Настройки Wi-Fi
const char* ssid = "H0_Layout_Net";      
const char* password = "1234567890";    

// Инициализация глобального железа
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
Preferences prefs;
TFT_eSPI tft = TFT_eSPI();
WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

// Выделение памяти под переменные
int posStraight = 90;   
int posDivergent = 120; 
bool isDivergent = false;
bool isCalibrationMode = false;
int currentLivePos = 90;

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

  // Поднимаем точку доступа для планшета
  WiFi.softAP(ssid, password);
  IPAddress IP = WiFi.softAPIP();
  
  tft.drawString("AP: " + String(ssid), 10, 40, 2);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("IP: " + IP.toString(), 10, 70, 4);

  // Привязка веб-страницы к серверу
  server.on("/", []() { server.send_P(200, "text/html", htmlPage); });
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
