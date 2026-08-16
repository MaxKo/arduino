#ifndef INTERFACE_H
#define INTERFACE_H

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

#endif
