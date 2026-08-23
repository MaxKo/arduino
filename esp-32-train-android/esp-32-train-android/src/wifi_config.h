#ifndef WIFI_CONFIG_H
#define WIFI_CONFIG_H

#include <Arduino.h>

const char wifiConfigHtml[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width,initial-scale=1.0">
    <meta charset="utf-8">
    <title>WiFi Setup</title>
    <style>
        body { font-family: Arial, sans-serif; background: #111; color: #fff; padding: 24px; max-width: 420px; margin: 0 auto; text-align: center; }
        h2 { color: #00ffcc; }
        .msg { color: #ffcc66; background: rgba(255,204,102,0.1); padding: 10px; border-radius: 8px; margin-bottom: 20px; }
        .input-group { text-align: left; margin: 15px 0; }
        input { width: 100%; padding: 12px; margin-top: 8px; border-radius: 8px; border: 1px solid #333; background: #222; color: #fff; box-sizing: border-box; }
        button { background: #00bcd4; color: #000; padding: 14px; border: none; border-radius: 8px; font-weight: bold; width: 100%; cursor: pointer; font-size: 16px; }
        .footer { margin-top: 25px; border-top: 1px solid #333; padding-top: 15px; }
        a { color: #ffb300; text-decoration: none; font-size: 14px; }
    </style>
</head>
<body>
    <h2>WiFi Setup</h2>
    %MESSAGE%
    <form method='POST' action='/wifi'>
        <div class='input-group'>
            SSID:<br>
            <input name='ssid' value='%SSID%' placeholder='Network Name'>
        </div>
        <div class='input-group'>
            Password:<br>
            <input type='password' name='password' value='%PASS%' placeholder='Password'>
        </div>
        <button type='submit'>Save and Reboot</button>
    </form>
    <div class='footer'>
        <a href='/reset' onclick="return confirm('Clear WiFi settings?')">Reset saved WiFi</a>
    </div>
</body>
</html>
)rawliteral";

#endif
