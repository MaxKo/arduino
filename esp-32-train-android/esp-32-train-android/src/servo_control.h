#ifndef SERVO_CONTROL_H
#define SERVO_CONTROL_H

#include <Adafruit_PWMServoDriver.h>
#include <Preferences.h>
#include <WebSocketsServer.h>

// Константы для PCA9685
#define SERVO_CHANNEL  0    
#define USMIN          500  
#define USMAX          2400 
#define SERVO_FREQ     50   

extern Adafruit_PWMServoDriver pwm;
extern Preferences prefs;
extern WebSocketsServer webSocket;

// Переменные состояния сервопривода
extern int posStraight;
extern int posDivergent;
extern bool isDivergent;
extern bool isCalibrationMode;
extern int currentLivePos;
extern String lastCommand;
extern bool pca9685Status;

// Исправленная математическая функция перевода градусов в импульсы
inline int angleToPulse(int angle) {
  angle = constrain(angle, 0, 180);
  int pulse_us = map(angle, 0, 180, USMIN, USMAX);
  int pulsetick = (pulse_us * 4096) / 20000;
  return pulsetick;
}

// Отправка JSON пакета на планшет
inline void broadcastStatus() {
  String json = "{";
  json += "\"mode\":\"" + String(isCalibrationMode ? "calib" : "work") + "\",";
  json += "\"state\":\"" + String(isDivergent ? "div" : "straight") + "\",";
  json += "\"calibS\":" + String(posStraight) + ",";
  json += "\"calibD\":" + String(posDivergent) + ",";
  json += "\"currentAngle\":" + String(currentLivePos);
  json += "}";
  webSocket.broadcastTXT(json);
}

// Обработка данных, прилетающих по воздуху с планшета
inline void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_TEXT) {
    String msg = String((char*)payload);
    
    if (msg.indexOf("\"cmd\":\"toggle\"") >= 0 && !isCalibrationMode) {
      isDivergent = !isDivergent;
      currentLivePos = isDivergent ? posDivergent : posStraight;
      pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos));
      lastCommand = isDivergent ? "Toggle: Div" : "Toggle: Str";
      Serial.print("CMD: ");
      Serial.println(lastCommand);
    }
    else if (msg.indexOf("\"cmd\":\"mode\"") >= 0) {
      isCalibrationMode = !isCalibrationMode;
      lastCommand = isCalibrationMode ? "Mode: Calib" : "Mode: Work";
      if(!isCalibrationMode) { 
        currentLivePos = isDivergent ? posDivergent : posStraight;
        pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos));
      }
      Serial.print("CMD: ");
      Serial.println(lastCommand);
    }
    else if (msg.indexOf("\"cmd\":\"slide\"") >= 0 && isCalibrationMode) {
      int idx = msg.indexOf("\"val\":") + 6;
      currentLivePos = msg.substring(idx, msg.indexOf("}", idx)).toInt();
      pwm.setPWM(SERVO_CHANNEL, 0, angleToPulse(currentLivePos));
      lastCommand = "Slide: " + String(currentLivePos) + "°";
      Serial.print("CMD: ");
      Serial.println(lastCommand);
    }
    else if (msg.indexOf("\"cmd\":\"savePoint\"") >= 0 && isCalibrationMode) {
      if (msg.indexOf("\"type\":\"straight\"") >= 0) {
        posStraight = currentLivePos;
        prefs.putInt("posS", posStraight);
        lastCommand = "Save Str: " + String(posStraight) + "°";
      } else {
        posDivergent = currentLivePos;
        prefs.putInt("posD", posDivergent);
        lastCommand = "Save Div: " + String(posDivergent) + "°";
      }
      Serial.print("CMD: ");
      Serial.println(lastCommand);
    }
    broadcastStatus();
  }
}

#endif
