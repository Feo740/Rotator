#ifndef WEB_PAGE_H
#define WEB_PAGE_H

#include <pgmspace.h>

// --- HTML + JS (встроенная страница) ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta charset="UTF-8">
  <title>Rotator Control</title>
  <style>
    body { font-family: Arial, sans-serif; padding: 16px; }
    .controls { max-width: 400px; margin: 0 auto; }
    button { width: 45%; padding: 12px; font-size: 14px; margin: 4px 2%; }
    .btn-cw { background: #4caf50; color: white; }
    .btn-ccw { background: #f44336; color: white; }
    .btn-scan.active { background: #ff9800; color: #fff; }
    .btn-hold.active { background: #f44336; color: #fff; }
    label { display: block; margin-top: 12px; }
    input[type=range] { width: 100%; }
        .btn-row { margin-top: 16px; }
    .btn-save { background: #2196f3; color: white; width: 96%; display: block; }
    .btn-load { background: #9e9e9e; color: white; width: 96%; display: block; margin-top: 6px; }
        /* --- Наклон --- */
    .tilt-block { border-top: 2px solid #ddd; margin-top: 20px; padding-top: 12px; }
    #tilt-line  { font-weight: bold; margin: 4px 0 8px; font-size: 15px; }
    #tilt-status { display: inline-block; padding: 2px 8px; border-radius: 4px;
                   color: #fff; font-size: 13px; }
    .st-ready   { background: #4caf50; }   /* готов */
    .st-cal     { background: #ff9800; }   /* калибровка */
    .st-move    { background: #2196f3; }   /* движение */
    .st-fault   { background: #9c27b0; }   /* ошибка тока */
    .st-uncal   { background: #607d8b; }   /* не откалиброван */
    .btn-tilt-cal  { background: #2196f3; color: white; width: 45%; padding: 12px;
                     font-size: 14px; margin: 4px 2%; }
    .btn-tilt-stop { background: #f44336; color: white; width: 45%; padding: 12px;
                     font-size: 14px; margin: 4px 2%; }
    .btn-tilt-cal.active  { background: #ff9800; }
    .btn-tilt-stop:disabled { background: #cccccc; }

    #pos-line { font-weight: bold; margin: 4px 0 8px; font-size: 15px; }

  </style>
</head>
<body>
  <div class="controls">
    <h3>Rotator Control</h3>
    <div id="pos-line">Позиция: 0.0 град (пределы 0–360)</div>

    <button id="btn-cw" class="btn-cw">CW (По часовой)</button>
    <button id="btn-ccw" class="btn-ccw">CCW (Против)</button>

    <div class="slider-block">
      <label>Угол поворота, град. <span id="angle-val">5</span></label>
      <input type="range" id="angle" min="3" max="15" value="5" step="1">
    </div>

    <div class="switch-row">
      <span>Микрошаг</span>
      <label class="switch">
        <input type="checkbox" id="microstep" onchange="send('micro', this.checked ? 1 : 0); syncCurrent()">
        <span class="slider-sw"></span>
      </label>
    </div>

    <div class="slider-block">
      <label>Величина микрошага, град. <span id="ustep-val">0.5</span></label>
      <input type="range" id="ustep" min="5" max="30" value="5" step="1">
    </div>

    <button id="btn-scan" class="btn-scan">SCAN (Сканирование)</button>
    <button id="btn-hold" class="btn-hold">HOLD (Стоп/Удержание)</button>

        <!-- ================= НАКЛОН ================= -->
    <div class="tilt-block">
      <h3>Наклон датчика</h3>
      <div id="tilt-line">Наклон: — град <span id="tilt-status" class="st-uncal">не откалиброван</span></div>

      <div class="switch-row">
        <span>Следить за ручкой оператора</span>
        <label class="switch">
          <input type="checkbox" id="tilt-follow" checked>
          <span class="slider-sw"></span>
        </label>
      </div>

      <button id="btn-tilt-cal"  class="btn-tilt-cal">Калибровка наклона</button>
      <button id="btn-tilt-stop" class="btn-tilt-stop">Стоп наклона</button>
    </div>


        <div class="slider-block">
      <label>Скорость сканирования, град/сек <span id="sspeed-val">10</span></label>
      <input type="range" id="sspeed" min="1" max="60" value="10" step="1">
    </div>

    <div class="slider-block">
      <label>Угол сканирования, град. <span id="sangle-val">90</span></label>
      <input type="range" id="sangle" min="45" max="270" value="90" step="1">
    </div>
      <div class="btn-row">
      <button id="btn-save" class="btn-save">Сохранить как базовые</button>
      <button id="btn-load" class="btn-load">Загрузить базовые</button>
    </div>
  </div>


  <script>
  var ws = new WebSocket('ws://' + window.location.hostname + '/ws');
  var tiltStateCode = 4;   // начальный статус систему перспектива до первого ответа платы

  ws.onopen = function() { console.log('WS connected'); };
  ws.onclose = function() { console.log('WS closed'); };
  ws.onmessage = function(evt) {
      try {
        var m = JSON.parse(evt.data);
        if (m.cmd === 'params') {
          document.getElementById('angle').value  = m.angle;
          document.getElementById('angle-val').innerText  = m.angle;
          document.getElementById('ustep').value  = m.ustep;
          document.getElementById('ustep-val').innerText  = (m.ustep / 10).toFixed(1);
          document.getElementById('microstep').checked = m.micro == 1;
          document.getElementById('sspeed').value = m.sspeed;
          document.getElementById('sspeed-val').innerText = m.sspeed;
          document.getElementById('sangle').value = m.sangle;
          document.getElementById('sangle-val').innerText = m.sangle;
        }

        if (m.cmd === 'pos') {
          document.getElementById('pos-line').innerText =
            'Позиция: ' + m.val.toFixed(1) + ' град (пределы 0–360)';
        }

        if (m.cmd === 'holdState') {
          document.getElementById('btn-hold').classList.toggle('active', m.val == 1);
        }

        if (m.cmd === 'scanState') {
          document.getElementById('btn-scan').classList.toggle('active', m.val == 1);
        }
        if (m.cmd === 'tiltState') {
          tiltStateCode = m.val;   // 0 готов, 3 ошибка — мгновенно, между тактами tiltPos
        }

        if (m.cmd === 'tiltPos') {
          // угол и статус: 0 готов, 1 калибровка, 2 движение, 3 ошибка, 4 не откалиброван
          document.getElementById('tilt-line').childNodes[0].nodeValue =
            'Наклон: ' + m.val.toFixed(1) + ' град ';
          var st = document.getElementById('tilt-status');
          var names = {0: ['готов', 'st-ready'],
                       1: ['калибровка...', 'st-cal'],
                       2: ['движение', 'st-move'],
                       3: ['ОШИБКА ТОКА', 'st-fault'],
                       4: ['требуется калибровка', 'st-uncal']};
          var s = names[m.state] || names[4];
          st.innerText = s[0];
          st.className = s[1];
          tiltStateCode = m.state;                     // для блокировки кнопок
          document.getElementById('tilt-follow').checked = (m.follow == 1);
          // калибровка завершена — снимаем фиксацию кнопки
          if (m.state === 0) {
            document.getElementById('btn-tilt-cal').classList.remove('active');
          }
        }

      } catch(e) {}
    };


  function send(cmd, val) {
    var msg = JSON.stringify({cmd: cmd, val: val});
    if (ws.readyState === WebSocket.OPEN) {
      ws.send(msg);
    } else {
      console.log('WS not ready:', msg);
    }
  }

  function sendClick(cmd) {
    var micro = document.getElementById('microstep').checked;
    var val;
    if (micro) {
      val = parseInt(document.getElementById('ustep').value) / 10; // 0.5 ... 3.0
    } else {
      val = parseInt(document.getElementById('angle').value);      // 3 ... 15
    }
    send(cmd, val);
  }

    function syncCurrent() {
    var micro = document.getElementById('microstep').checked;
    if (micro) send('ustep', parseInt(document.getElementById('ustep').value) / 10);
    else       send('angle', parseInt(document.getElementById('angle').value));
  }


  function bindButtons() {
    document.getElementById('btn-cw').addEventListener('click', function(e) {
      e.preventDefault(); sendClick('cw');
    });
    document.getElementById('btn-ccw').addEventListener('click', function(e) {
      e.preventDefault(); sendClick('ccw');
    });
    // SCAN — тумблер с фиксацией
    document.getElementById('btn-scan').addEventListener('click', function(e) {
      e.preventDefault();
      var btn = this;
      var on = btn.classList.toggle('active');
      send('scan', on ? 1 : 0);
    });
    // HOLD — тумблер с фиксацией
    document.getElementById('btn-hold').addEventListener('click', function(e) {
      e.preventDefault();
      var on = this.classList.toggle('active');
      send('hold', on ? 1 : 0);
    });
    document.getElementById('btn-save').addEventListener('click', function(e) {
      e.preventDefault(); send('saveParams', 0);
    });
    document.getElementById('btn-load').addEventListener('click', function(e) {
      e.preventDefault(); send('loadParams', 0);
    });
    // ================= НАКЛОН =================
    document.getElementById('btn-tilt-cal').addEventListener('click', function(e) {
      e.preventDefault();
      if (tiltStateCode === 1) return;          // калибровка уже идёт — игнор
      this.classList.add('active');             // визуальная фиксация до ответа платы
      send('tiltCal', 1);
    });
    document.getElementById('btn-tilt-stop').addEventListener('click', function(e) {
      e.preventDefault();
      send('tiltStop', 0);
    });
    document.getElementById('tilt-follow').addEventListener('change', function(e) {
      send('tiltFollow', this.checked ? 1 : 0);
    });



    // Ползунки сканирования — шлют значение сразу при каждом сдвиге
    var sspeed = document.getElementById('sspeed');
    sspeed.addEventListener('input', function(e) {
      document.getElementById('sspeed-val').innerText = e.target.value;
      send('sspeed', parseInt(e.target.value));
    });

    var sangle = document.getElementById('sangle');
    sangle.addEventListener('input', function(e) {
      document.getElementById('sangle-val').innerText = e.target.value;
      send('sangle', parseInt(e.target.value));
    });

    var angle = document.getElementById('angle');
    angle.addEventListener('input', function(e) {
      document.getElementById('angle-val').innerText = e.target.value;
      send('angle', parseInt(e.target.value));
    });

    var ustep = document.getElementById('ustep');
    ustep.addEventListener('input', function(e) {
      document.getElementById('ustep-val').innerText = (parseInt(e.target.value) / 10).toFixed(1);
      send('ustep', parseInt(e.target.value) / 10);
    });

  }

  bindButtons();
</script>

</body>
</html>
)rawliteral";
#endif // WEB_PAGE_H