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
        /* ================= ПРИБОРНАЯ ПАНЕЛЬ, СТИЛЬ 50-60-х ================= */
    * { box-sizing: border-box; }
    body {
      margin: 0; padding: 26px 12px;
      background: #33362f;
      background-image: radial-gradient(circle at 30% 15%, #4a4e44, #2b2e28 70%);
      font-family: 'Courier New', Courier, monospace;
      color: #3b352a;
    }
    .controls {
      max-width: 460px; margin: 0 auto; position: relative;
      background: linear-gradient(#e3dabb, #d3c8a6);
      border: 1px solid #8f8468; border-radius: 14px;
      box-shadow: 0 14px 34px rgba(0,0,0,.6), inset 0 1px 0 rgba(255,255,255,.55);
      padding: 22px 20px 26px;
    }
    /* винты по верхним углам панели */
    .controls::before, .controls::after {
      content: ''; position: absolute; top: 10px; width: 13px; height: 13px; border-radius: 50%;
      background: radial-gradient(circle at 35% 30%, #f2ecd8, #a99f83 60%, #6d6449);
      box-shadow: inset 0 -1px 2px rgba(0,0,0,.45);
    }
    .controls::before { left: 10px; }
    .controls::after  { right: 10px; }

    /* --- шильдик с названием --- */
    .nameplate { text-align: center; margin-bottom: 14px; }
    .nameplate b {
      display: block; font-size: 17px; font-weight: normal; letter-spacing: 5px;
      color: #3b352a; text-shadow: 0 1px 0 rgba(255,255,255,.6);
    }
    .nameplate small { display: block; margin-top: 4px; font-size: 10px;
      letter-spacing: 2px; color: #7a7057; }

    /* --- круглый циферблат со стрелкой --- */
    .dial {
      position: relative; width: 208px; height: 208px; margin: 4px auto 12px;
      border-radius: 50%; border: 6px solid #2e2a24;
      background:
        radial-gradient(circle, #f6f0dc 0 56%, transparent 56%),
        repeating-conic-gradient(from -0.4deg, #55492f 0 0.9deg, transparent 0.9deg 15deg),
        radial-gradient(circle, #f6f0dc 62%, #ddd2b2 100%);
      box-shadow: inset 0 5px 14px rgba(0,0,0,.35), 0 3px 6px rgba(0,0,0,.45);
    }
    .needle {
      position: absolute; left: 50%; bottom: 50%; width: 4px; height: 44%;
      background: linear-gradient(#c23b22, #8f2413); border-radius: 2px;
      transform-origin: 50% 100%;
      transform: translateX(-50%) rotate(0deg);
      transition: transform .3s ease-out;
    }
    .needle::after {
      content: ''; position: absolute; bottom: -11px; left: 50%; transform: translateX(-50%);
      width: 18px; height: 18px; border-radius: 50%;
      background: radial-gradient(circle at 35% 30%, #f2ecd8, #b0a37f 60%, #5e553e);
      box-shadow: 0 1px 3px rgba(0,0,0,.5);
    }
    .dial-label { position: absolute; font-size: 11px; color: #55492f; letter-spacing: 1px; }
    .dl-zero { bottom: 8px; left: 50%; transform: translateX(-50%); }
    .dl-max  { top: 40px; right: 24px; }

    /* --- окошки счётчиков: тёмное стекло, янтарные цифры --- */
    .counter {
      background: #1d1a16; border: 1px solid #0c0a08; border-radius: 6px;
      box-shadow: inset 0 2px 10px #000, 0 1px 0 rgba(255,255,255,.35);
      color: #f3b83e; text-shadow: 0 0 7px rgba(243,184,62,.75);
      font-size: 15px; text-align: center; letter-spacing: 1px;
      padding: 9px 8px; margin: 4px 0 8px;
    }

    /* --- клавиши: бакелит с гравировкой --- */
    button {
      font-family: inherit; text-transform: uppercase; letter-spacing: 1px;
      width: 45%; padding: 12px 6px; font-size: 13px; margin: 4px 2%;
      color: #f0e9d2; cursor: pointer; border-radius: 8px;
      border: 1px solid #17140f;
      background: linear-gradient(#4a4136, #2b251d);
      box-shadow: 0 3px 0 #14110c, 0 5px 8px rgba(0,0,0,.45),
                  inset 0 1px 0 rgba(255,255,255,.15);
    }
    button:active {
      transform: translateY(2px);
      box-shadow: 0 1px 0 #14110c, inset 0 2px 6px rgba(0,0,0,.5);
    }
    .btn-cw  { background: linear-gradient(#5c7a4a, #3c5230); }
    .btn-ccw { background: linear-gradient(#a5523c, #74301f); }
    .btn-scan.active  { background: linear-gradient(#c98a2c, #8f5c12); color: #fff; }
    .btn-hold.active  { background: linear-gradient(#b0402e, #7a2116); }
    .btn-save { background: linear-gradient(#4a6d8c, #2c465c); width: 96%; display: block; }
    .btn-load { background: linear-gradient(#6d675c, #46423a); width: 96%; display: block; margin-top: 6px; }

    /* --- наклон: плашки-лампы и клавиши --- */
    .tilt-block { border-top: 2px solid #b5a988; margin-top: 22px; padding-top: 6px; }
    #tilt-status {
      display: inline-block; padding: 3px 10px; border-radius: 12px;
      color: #f6f1de; font-size: 11px; letter-spacing: 1px; text-transform: uppercase;
    }
    .st-ready { background: #4e7a3c; box-shadow: 0 0 9px rgba(122,196,90,.65); }
    .st-cal   { background: #b07414; box-shadow: 0 0 9px rgba(240,170,50,.65); }
    .st-move  { background: #2d5a80; box-shadow: 0 0 9px rgba(90,160,230,.6); }
    .st-fault { background: #7d3a91; box-shadow: 0 0 10px rgba(200,110,230,.7); }
    .st-uncal { background: #5d5a52; box-shadow: none; }
    .btn-tilt-cal  { background: linear-gradient(#4a6d8c, #2c465c); }
    .btn-tilt-cal.active { background: linear-gradient(#c98a2c, #8f5c12); }
    .btn-tilt-stop { background: linear-gradient(#a5523c, #74301f); }
    .btn-tilt-stop:disabled { background: linear-gradient(#8a857a, #5d594f); }

    /* --- надписи-гравировки и ползунки --- */
    h3 { font-size: 13px; letter-spacing: 3px; text-transform: uppercase;
         color: #5a5140; font-weight: normal;
         border-bottom: 2px solid #b5a988; padding-bottom: 6px; margin-top: 18px; }
    label { display: block; margin-top: 14px; font-size: 12px;
            letter-spacing: 1px; text-transform: uppercase; color: #4a4234; }
    input[type=range] {
      -webkit-appearance: none; appearance: none;
      width: 100%; height: 6px; margin-top: 8px;
      background: #b5a988; border: 1px solid #8f8468; border-radius: 3px;
      box-shadow: inset 0 1px 3px rgba(0,0,0,.5);
    }
    input[type=range]::-webkit-slider-thumb {
      -webkit-appearance: none; width: 22px; height: 22px; border-radius: 50%;
      background: radial-gradient(circle at 35% 30%, #efe7cf, #b0a37f 60%, #6d6449);
      border: 1px solid #4a4234; box-shadow: 0 2px 4px rgba(0,0,0,.5); cursor: pointer;
    }
    .btn-row { margin-top: 16px; }

    /* --- тумблеры: латунная прорезь и ручка --- */
    .switch-row { display: flex; align-items: center; justify-content: space-between;
                  margin: 14px 2px; font-size: 12px; letter-spacing: 1px;
                  text-transform: uppercase; color: #4a4234; }
    .switch { position: relative; display: inline-block; width: 52px; height: 26px; }
    .switch input { display: none; }
    .slider-sw { position: absolute; inset: 0; border-radius: 13px;
      background: linear-gradient(#8f8468, #6d6449);
      box-shadow: inset 0 2px 4px rgba(0,0,0,.5); }
    .slider-sw::before {
      content: ''; position: absolute; top: 2px; left: 2px; width: 22px; height: 22px;
      border-radius: 50%; transition: transform .2s;
      background: radial-gradient(circle at 35% 30%, #f2ecd8, #b0a37f 65%, #6d6449);
      box-shadow: 0 1px 3px rgba(0,0,0,.6);
    }
    .switch input:checked + .slider-sw::before {
      transform: translateX(26px);
      background: radial-gradient(circle at 35% 30%, #d8f0c0, #7ba05a 65%, #46603a);
    }
        /* поле выбора файла: скрытый input + гравированная накладка */
    #fw-file { position:absolute; width:1px; height:1px; opacity:0; }
    .file-btn {
      display:block; width:96%; margin:0 auto; padding:12px 6px; text-align:center;
      font-family:inherit; font-size:13px; text-transform:uppercase; letter-spacing:1px;
      color:#f0e9d2; cursor:pointer; border-radius:8px; border:1px solid #17140f;
      background:linear-gradient(#6d675c, #46423a);
      box-shadow:0 3px 0 #14110c, 0 5px 8px rgba(0,0,0,.45),
                 inset 0 1px 0 rgba(255,255,255,.15);
    }
    .file-btn:active {
      transform:translateY(2px);
      box-shadow:0 1px 0 #14110c, inset 0 2px 6px rgba(0,0,0,.5);
    }
    .fw-file-name {
      text-align:center; font-size:11px; letter-spacing:1px; margin:5px 0 2px;
      color:#7a7057; text-shadow:0 1px 0 rgba(255,255,255,.5);
    }

    #ota-progress { height:10px; background:#1d1a16; border:1px solid #0c0a08;
                    border-radius:5px; margin:6px 0; overflow:hidden;
                    box-shadow: inset 0 2px 6px #000; }
    #ota-bar { height:100%; width:0%; background: linear-gradient(#f3b83e,#b07414);
               transition: width .25s; }
    #btn-fw-up { margin-top: 8px; }

  </style>
</head>
<body>
  <div class="controls">
    <div class="nameplate">
      <b>ROTATOR CONTROL</b>
      <small>вращение и наклон датчика</small>
    </div>

    <!-- циферблат: стрелка показывает текущий угол вращения -->
    <div class="dial">
      <span class="dial-label dl-zero">0</span>
      <span class="dial-label dl-max">360</span>
      <div class="needle" id="needle"></div>
    </div>

    <div id="pos-line" class="counter">Позиция: 0.0 град (пределы 0–360)</div>

    <h3>Вращение</h3>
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

    <h3>Сканирование</h3>
    <div class="slider-block">
      <label>Скорость, град/сек <span id="sspeed-val">10</span></label>
      <input type="range" id="sspeed" min="1" max="60" value="10" step="1">
    </div>
    <div class="slider-block">
      <label>Угол сканирования, град. <span id="sangle-val">90</span></label>
      <input type="range" id="sangle" min="45" max="270" value="90" step="1">
    </div>

    <!-- ================= НАКЛОН ================= -->
    <div class="tilt-block">
      <h3>Наклон датчика</h3>
      <div id="tilt-line" class="counter">Наклон: — град <span id="tilt-status" class="st-uncal">не откалиброван</span></div>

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

    <!-- ================= ОБНОВЛЕНИЕ ПРОШИВКИ ================= -->
    <div class="tilt-block">
      <h3>Обновление прошивки</h3>
      <div id="fw-line" class="counter">FW —</div>

      <div id="ota-pend" style="display:none">
        <div id="ota-pend-line" class="counter">Новая прошивка — подтвердите работу</div>
        <button id="btn-fw-ok"   class="btn-save">Прошивка работает</button>
        <button id="btn-fw-back" class="btn-load">Откатить</button>
      </div>

      <input type="file" id="fw-file" accept=".bin">
      <label for="fw-file" class="file-btn">Выбрать файл .bin</label>
      <div id="fw-file-name" class="fw-file-name">файл не выбран</div>
      <button id="btn-fw-up" class="btn-save">Загрузить прошивку</button>

      <div id="ota-progress"><div id="ota-bar"></div></div>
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
          var nd = document.getElementById('needle');
          if (nd) nd.style.transform = 'translateX(-50%) rotate(' + m.val + 'deg)';
        }

        if (m.cmd === 'holdState') {
          document.getElementById('btn-hold').classList.toggle('active', m.val == 1);
        }

        if (m.cmd === 'scanState') {
          document.getElementById('btn-scan').classList.toggle('active', m.val == 1);
        }
                  if (m.cmd === 'fw') {
          document.getElementById('fw-line').innerText =
            'FW ' + m.ver + ' · сборка ' + m.build + ' · раздел ' + m.part;
          var pb = document.getElementById('ota-pend');
          if (m.pend == 1) {
            pb.style.display = 'block';
            document.getElementById('ota-pend-line').innerText =
              'Новая прошивка — подтвердите работу (осталось ' + m.left + ' с)';
          } else {
            pb.style.display = 'none';
          }
        }
        if (m.cmd === 'otaProg') {
          document.getElementById('ota-progress').style.display = 'block';
          document.getElementById('ota-bar').style.width = m.val + '%';
        }
        if (m.cmd === 'otaDone') {
          var t = (m.val == 2) ? 'Откат выполнен — перезагрузка...'
                               : 'Загрузка завершена — перезагрузка...';
          document.getElementById('ota-pend-line').innerText = t;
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
    // ================= ОБНОВЛЕНИЕ ПРОШИВКИ =================
    document.getElementById('btn-fw-ok').addEventListener('click', function(e) {
      e.preventDefault(); send('fwConfirm', 1);
    });
    document.getElementById('btn-fw-back').addEventListener('click', function(e) {
      e.preventDefault();
      if (confirm('Откатиться на предыдущую прошивку?')) send('fwRollback', 1);
    });
    document.getElementById('fw-file').addEventListener('change', function() {
      document.getElementById('fw-file-name').innerText =
        this.files.length ? this.files[0].name : 'файл не выбран';
    });

    document.getElementById('btn-fw-up').addEventListener('click', function(e) {
      e.preventDefault();
      var f = document.getElementById('fw-file').files[0];
      if (!f) { alert('Сначала выберите файл .bin'); return; }
      var fd = new FormData();
      fd.append('firmware', f, f.name);
      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/update');
      xhr.upload.onprogress = function(ev) {
        if (ev.lengthComputable) {
          var pct = Math.round(100 * ev.loaded / ev.total);
          document.getElementById('ota-progress').style.display = 'block';
          document.getElementById('ota-bar').style.width = pct + '%';
        }
      };
      xhr.onload = function() {
        if (xhr.status !== 200) {
          alert('Ошибка загрузки: ' + xhr.responseText);
          document.getElementById('ota-progress').style.display = 'none';
        }
      };
      xhr.send(fd);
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