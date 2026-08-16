#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <Preferences.h>
#include <TFT_eSPI.h>

// --- НАСТРОЙКИ WI-FI ---
const char* ssid = "H0_Layout_Net";      
const char* password = "1234567890";    

// --- НАСТРОЙКИ PCA9685 ---
#define SERVO_CHANNEL  0    // Номер канала на плате PCA9685 (от 0 до 15)
#define USMIN          500  // Минимальная длительность импульса (мкс) для серво
#define USMAX          2400 // Максимальная длительность импульса (мкс) для серво
#define SERVO_FREQ     50   // Частота работы аналоговых сервоприводов (50 Гц)

// Инициализация драйвера PCA9685 (адрес по умолчанию 0x40)
Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);

Preferences prefs;
TFT_eSPI tft = TFT_eSPI();

WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

// --- ПЕРЕМЕННЫЕ СОСТОЯНИЯ ---
int posStraight = 90;   // Позиция "Прямо" в градусах (0-180)
int posDivergent = 120; // Позиция "На отклонение" в градусах (0-180)
bool isDivergent = false;
bool isCalibrationMode = false;
int currentLivePos = 90;

// Функция перевода градусов (0-180) в длительность импульса (импульсы таймера PCA9685)
// Функция перевода градусов (0-180) в длительность импульса (импульсы таймера PCA9685)
int angleToPulse(int angle) {
  // Ограничиваем входящий угол от 0 до 180, чтобы избежать сбоев
  angle = constrain(angle, 0, 180);
  
  // Переводим угол в микросекунды (от 500мкс до 2400мкс)
  int pulse_us = map(angle, 0, 180, USMIN, USMAX);
  
  // ПРАВИЛЬНЫЙ РАСЧЕТ ДЛЯ PCA9685 (4096 шагов на период в 20000 мкс при 50Гц):
  int pulsetick = (pulse_us * 4096) / 20000;
  
  return pulsetick;
}


// --- HTML + JS ИНТЕРФЕЙС ПУЛЬТА (БЕЗ ИЗМЕНЕНИЙ) ---
const char htmlPage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
    <meta charset="utf-8">
    <title>H0 ТЧ Пульт</title>
    <style>
        body { font-family: Arial, sans-serif; background: #121212; color: #fff; text-align: center; margin: 0; padding: 20px; user-select: none; }
        h2 { color: #00ffcc; margin-bottom: 5px; }
        .box { background: #1e1e1e; padding: 15px; border-radius: 12px; margin: 15px auto; max-width: 400px; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
        .btn { width: 85%; padding: 15px; font-size: 18px; font-weight: bold; border: none; border-radius: 8px; margin: 10px 0; cursor: pointer; transition: 0.2s; }
        .btn-straight { background: #2e7d32; color: white; }
        .btn-div { background: #c62828; color: white; }
        .btn-mode { background: #37474f; color: #00ffcc; border: 1px solid #00ffcc; }
        .btn-save { background: #ffb300; color: #000; }
        .slider { width: 90%; margin: 20px 0; accent-color: #00ffcc; }
        .status { font-size: 14px; color: #aaa; margin-top: 5px; }
        .hidden { display: none; }
    </style>
</head>
<body>
    <h2>ПОСТ ЭЦ — СТРЕЛКА №1</h2>
    <div id="netStatus" class="status">Подключение...</div>
    <div id="workPanel" class="box">
        <h3>Режим управления</h3>
        <button id="btnState" class="btn btn-straight" onclick="toggleTurnout()">ПОЛОЖЕНИЕ: ПРЯМО</button>
    </div>
    <div id="calibPanel" class="box hidden">
        <h3>Настройка углов серво</h3>
        <p>Текущий угол: <span id="lblAngle" style="color:#00ffcc; font-weight:bold;">90</span>&deg;</p>
        <input type="range" id="servoSlider" class="slider" min="0" max="180" value="90" oninput="updateSlider(this.value)">
        <button class="btn btn-save" onclick="setCalibPoint('straight')">Сохранить как ПРЯМО</button>
        <button class="btn btn-save" onclick="setCalibPoint('div')">Сохранить как ОТКЛОНЕНИЕ</button>
        <p class="status">Прямо: <span id="valS">?</span>&deg; | Отклонение: <span id="valD">?</span>&deg;</p>
    </div>
    <div class="box" style="background:transparent; box-shadow:none;">
        <button id="btnMode" class="btn btn-mode" onclick="toggleMode()">ВКЛЮЧИТЬ КАЛИБРОВКУ</button>
    </div>
<script>
    var ws;
    function init() {
        ws = new WebSocket('ws://' + window.location.hostname + ':81/');
        ws.onopen = function() { document.getElementById('netStatus').innerText = 'Связь активна'; document.getElementById('netStatus').style.color = '#00ff00'; };
        ws.onclose = function() { document.getElementById('netStatus').innerText = 'Разрыв связи! Переподключение...'; document.getElementById('netStatus').style.color = '#ff0000'; setTimeout(init, 2000); };
        ws.onmessage = function(evt) {
            var data = JSON.parse(evt.data);
            if(data.mode === "calib") {
                document.getElementById('workPanel').classList.add('hidden');
                document.getElementById('calibPanel').classList.remove('hidden');
                document.getElementById('btnMode').innerText = 'ВЫЙТИ В РАБОЧИЙ РЕЖИМ';
                document.getElementById('btnMode').style.background = '#e65100';
            } else {
                document.getElementById('workPanel').classList.remove('hidden');
                document.getElementById('calibPanel').classList.add('hidden');
                document.getElementById('btnMode').innerText = 'ВКЛЮЧИТЬ КАЛИБРОВКУ';
                document.getElementById('btnMode').style.background = 'transparent';
            }
            var btn = document.getElementById('btnState');
            if(data.state === "straight") {
                btn.innerText = "ПОЛОЖЕНИЕ: ПРЯМО"; btn.className = "btn btn-straight";
            } else {
                btn.innerText = "ПОЛОЖЕНИЕ: ОТКЛОНЕНИЕ"; btn.className = "btn btn-div";
            }
            document.getElementById('valS').innerText = data.calibS;
            document.getElementById('valD').innerText = data.calibD;
            document.getElementById('servoSlider').value = data.currentAngle;
            document.getElementById('lblAngle').innerText = data.currentAngle;
        };
    }
    function toggleTurnout() { ws.send(JSON.stringify({cmd: "toggle"})); }
    function toggleMode() { ws.send(JSON.stringify({cmd: "mode"})); }
    function updateSlider(val) { ws.send(JSON.stringify({cmd: "slide", val: parseInt(val)})); }
    function setCalibPoint(point) { ws.send(JSON.stringify({cmd: "savePoint", type: point})); }
    window.onload = init;
</script>
</body>
</html>
)rawliteral";

// --- ФУНКЦИИ ОТПРАВКИ СТАТУСА НА ПЛАНШЕТ ---
void broadcastStatus() {
  String json = "{";
  json += "\"mode\":\"" + String(isCalibrationMode ? "calib" : "work") + "\",";
  json += "\"state\":\"" + String(isDivergent ? "div" : "straight") + "\",";
  json += "\"calibS\":" + String(posStraight) + ",";
  json += "\"calibD\":" + String(posDivergent) + ",";
  json += "\"currentAngle\":" + String(currentLivePos);
  json += "}";
  webSocket.broadcastTXT(json);
}

// --- ОБРАБОТКА КОМАНД ПО WEBSOCKET ---
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_TEXT) {
    String msg = String((char*)payload);
    
    if (msg.indexOf("\"cmd\":\"toggle\"") >= 0 && !isCalibrationMode) {
      isDivergent = !isDivergent;
      currentLivePos = isDivergent ? posDivergent : posStraight;
      pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos)); // Команда для PCA9685
    }
    else if (msg.indexOf("\"cmd\":\"mode\"") >= 0) {
      isCalibrationMode = !isCalibrationMode;
      if(!isCalibrationMode) { 
        currentLivePos = isDivergent ? posDivergent : posStraight;
        pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos));
      }
    }
    else if (msg.indexOf("\"cmd\":\"slide\"") >= 0 && isCalibrationMode) {
      int idx = msg.indexOf("\"val\":") + 6;
      currentLivePos = msg.substring(idx, msg.indexOf("}", idx)).toInt();
      pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos)); // Движение серво вслед за слайдером
    }
    else if (msg.indexOf("\"cmd\":\"savePoint\"") >= 0 && isCalibrationMode) {
      if (msg.indexOf("\"type\":\"straight\"") >= 0) {
        posStraight = currentLivePos;
        prefs.putInt("posS", posStraight);
      } else {
        posDivergent = currentLivePos;
        prefs.putInt("posD", posDivergent);
      }
    }
    broadcastStatus();
  }
}


void setup() {
  // Инициализация встроенного дисплея LilyGO 1.14"
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.drawString("H0 PCA9685 Base", 10, 10, 2);

  // Чтение сохраненных углов серво из памяти ESP32
  prefs.begin("turnout", false);
  posStraight = prefs.getInt("posS", 90);
  posDivergent = prefs.getInt("posD", 120);

  // Инициализация шины I2C и платы PCA9685
  Wire.begin(21, 22); // Явно указываем пины SDA=21, SCL=22 для LilyGO T-Display
  pwm.begin();
  pwm.setOscillatorFrequency(27000000);
  pwm.setPWMFreq(SERVO_FREQ);

  // Ставим стрелку в начальное сохраненное положение
  currentLivePos = posStraight;
  pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos));

  // Запуск точки доступа Wi-Fi
  WiFi.softAP(ssid, password);
  IPAddress IP = WiFi.softAPIP();
  
  tft.drawString("AP: " + String(ssid), 10, 40, 2);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.drawString("IP: " + IP.toString(), 10, 70, 4);

  // Маршруты Веб-сервера
  server.on("/", []() { server.send_P(200, "text/html", htmlPage); });
  server.begin();
  
  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
}

void loop() {
  server.handleClient();
  webSocket.loop();
  
  static unsigned long lastUpdate = 0;
  if (millis() - lastUpdate > 1000) {
    broadcastStatus();
    lastUpdate = millis();
  }
}
