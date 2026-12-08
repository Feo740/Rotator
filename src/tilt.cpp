#include "tilt.h"
#include <Preferences.h>

// ================= СОСТОЯНИЕ =================
TiltState tiltState  = T_UNCAL;
float     tiltAngle  = 0.0f;   // град; до калибровки недостоверен
float     tiltTarget = 0.0f;
bool      tiltFollow = true;

// --- Энкодер ---
volatile long encCount = 0;      // квадратурный счётчик (ISR)

// --- Ток: буфер детекции стопа ---
uint32_t stallSinceMs = 0;       // с какого момента ток выше порога
bool     stallArmed   = false;   // копим ли сейчас подтверждение

// --- Мелочи машины состояний ---
float    calBackTarget  = 0.0f;  // точка отъезда после homing'а
uint32_t lastServiceMs  = 0;

// =================================================================
// ЭНКОДЕР: квадратурный декодер в прерывании
// Таблица переходов: индекс (пред<<2)|текущий, стандартная для 2 фаз
// =================================================================
static const int8_t QUAD_TABLE[16] = {
   0, +1, -1,  0,
  -1,  0,  0, +1,
  +1,  0,  0, -1,
   0, -1, +1,  0
};

void IRAM_ATTR encIsr() {
  static uint8_t prev = 0;
  uint8_t cur = ((uint8_t)digitalRead(PIN_TILT_ENC_A) << 1)
              | (uint8_t)digitalRead(PIN_TILT_ENC_B);
  encCount += QUAD_TABLE[(prev << 2) | cur];
  prev = cur;
}

long encRead() {   // атомарное чтение многобайтового volatile
  noInterrupts();
  long v = encCount;
  interrupts();
  return v;
}

// =================================================================
// ШИМ: две ноги BTS7960. Вперёд = RPWM дьюти / LPWM 0, назад наоборот.
// Оба в ноль = свободный выбег (мотор останавливается трением и самоторможением винта).
// =================================================================
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  #define TILT_CH_R  PIN_TILT_RPWM   // в 3.x пишем прямо по пину
  #define TILT_CH_L  PIN_TILT_LPWM
  static void pwmSetup() { ledcAttach(PIN_TILT_RPWM, TILT_PWM_FREQ, TILT_PWM_RES);
                           ledcAttach(PIN_TILT_LPWM, TILT_PWM_FREQ, TILT_PWM_RES); }
#else
  #define TILT_CH_R  2               // таймер 1 — не конфликтует с STEP (канал 0)
  #define TILT_CH_L  3
  static void pwmSetup() { ledcSetup(TILT_CH_R, TILT_PWM_FREQ, TILT_PWM_RES);
                           ledcSetup(TILT_CH_L, TILT_PWM_FREQ, TILT_PWM_RES);
                           ledcAttachPin(PIN_TILT_RPWM, TILT_CH_R);
                           ledcAttachPin(PIN_TILT_LPWM, TILT_CH_L); }
#endif

static void pwmWrite(int dutyR, int dutyL) {
  #if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcWrite(PIN_TILT_RPWM, dutyR); ledcWrite(PIN_TILT_LPWM, dutyL);
  #else
    ledcWrite(TILT_CH_R, dutyR);     ledcWrite(TILT_CH_L, dutyL);
  #endif
}

// Направление и дьюти одной ручкой. cw=true -> к горизонтали.
// invertDir переворачиваем после первого пуска, если датчик пошёл не туда.
static bool invertDir = false;
static void drive(bool cw, int duty) {
  if (duty < TILT_PWM_MIN) duty = 0;              // ниже мёртвой зоны — выбег
  if (duty > TILT_PWM_MAX) duty = TILT_PWM_MAX;   // жёсткий потолок 60%
  if (invertDir) cw = !cw;
  if (cw) pwmWrite(duty, 0);
  else    pwmWrite(0, duty);
}

void tiltEnable(bool on) {
  pinMode(PIN_TILT_EN, OUTPUT);
  digitalWrite(PIN_TILT_EN, on ? HIGH : LOW);     // BTS7960: HIGH = включён
}

// =================================================================
// ТОК: среднее по N выборкам. Выбираем канал по направлению:
// течёт RPWM — смотрим IS-R, течёт LPWM — IS-L.
// =================================================================
static int readCurrent(bool cw) {
  uint32_t sum = 0;
  int pin = (invertDir ? !cw : cw) ? PIN_TILT_IS_R : PIN_TILT_IS_L;
  for (int i = 0; i < TILT_ADC_OVERS; i++) sum += analogRead(pin);
  return sum / TILT_ADC_OVERS;
}

// Детекция упора: ток выше порога держится TILT_STALL_MS подряд.
// Возвращает true один раз — момент «стопа».
static bool stallCheck(int current, int threshold) {
  if (current >= threshold) {
    if (!stallArmed) { stallArmed = true; stallSinceMs = millis(); }
    if (millis() - stallSinceMs >= TILT_STALL_MS) { stallArmed = false; return true; }
  } else {
    stallArmed = false;   // ток упал — копить заново (отбрасываем пусковой выброс)
  }
  return false;
}

// =================================================================
// NVS: отдельный namespace "tilt", чтобы не мешать "rotator"
// =================================================================
static void tiltSave(bool moving, float pos, bool calibrated) {
  Preferences p;
  p.begin("tilt", false);
  p.putBool("moving", moving);
  p.putFloat("pos", pos);
  p.putBool("cal", calibrated);
  p.end();
}

// =================================================================
// ИНИЦИАЛИЗАЦИЯ
// =================================================================
void tiltInit() {
  pinMode(PIN_TILT_ENC_A, INPUT_PULLUP);
  pinMode(PIN_TILT_ENC_B, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_TILT_ENC_A), encIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_TILT_ENC_B), encIsr, CHANGE);

  pwmSetup();
  tiltEnable(false);                       // драйвер выключен до нужды

  // --- Что было до выключения питания? ---
  Preferences p;
  p.begin("tilt", true);
  bool wasMoving    = p.getBool("moving", false);
  bool wasCalibrated= p.getBool("cal",   false);
  tiltAngle         = wasCalibrated ? p.getFloat("pos", 0.0f) : 0.0f;  // читаем pos только если он валиден
  p.end();

  if (wasMoving) {
    // Питание пропало НА ХОДУ: координата между записями — верить нельзя.
    tiltState = T_UNCAL;
    Serial.println("[TILT] Питание пропало при движении — нужна калибровка");
  } else if (wasCalibrated) {
    tiltState = T_IDLE;
    Serial.printf("[TILT] Готов, позиция %.1f град (из NVS)\n", tiltAngle);
  } else {
    tiltState = T_UNCAL;
    Serial.println("[TILT] Первая загрузка — нужна калибровка");
  }
}

// =================================================================
// КАЛИБРОВКА: медленный CW до токового стопа -> отъезд 3 град -> ноль
// =================================================================
void tiltCalibrate() {
  if (tiltState == T_CAL_HOME || tiltState == T_CAL_BACK) return;
  Serial.println("[TILT] Калибровка: медленный CW до упора");
  stallArmed = false;
  tiltEnable(true);
  drive(true, TILT_PWM_SLOW);
  tiltState = T_CAL_HOME;
}

// =================================================================
// ДВИЖЕНИЕ К УГЛУ (с защитой краёв)
// =================================================================
void tiltMoveTo(float deg) {
  if (tiltState != T_IDLE && tiltState != T_MOVE) return;
  if (deg < TILT_MIN_DEG + TILT_EDGE_MARGIN) deg = TILT_MIN_DEG + TILT_EDGE_MARGIN;
  if (deg > TILT_MAX_DEG - TILT_EDGE_MARGIN) deg = TILT_MAX_DEG - TILT_EDGE_MARGIN;
  tiltTarget = deg;
  tiltSave(true, tiltAngle, true);          // флаг moving: если питание умрёт на ходу — узнаем
  tiltState = T_MOVE;
}

void tiltStop(bool savePos) {
  pwmWrite(0, 0);
  if (savePos) {
    tiltAngle += (float)encRead() / TILT_COUNTS_PER_DEG;
    encCount = 0;
    tiltSave(false, tiltAngle, tiltState != T_UNCAL);
  }
  tiltEnable(false);
}

void tiltInvalidate() {
  pwmWrite(0, 0);
  tiltSave(false, 0.0f, false);   // флаг «откалибровано» снимаем
  tiltEnable(false);
}


// =================================================================
// ГЛАВНЫЙ ЦИКЛ УЗЛА — вызывать из loop() каждый проход
// =================================================================
void tiltService() {
  switch (tiltState) {

  case T_UNCAL:
    tiltEnable(false);                       // пока не откалиброван — не двигаем
    break;

  case T_CAL_HOME: {
    // едем CW, следим за током. Уперлись -> стоп, отъезд, запись нуля.
    int cur = readCurrent(true);
    if (stallCheck(cur, TILT_STALL_CAL)) {
      pwmWrite(0, 0);
      // --- отъезд от края на 3 град CCW ---
      tiltEnable(true);
      drive(false, TILT_PWM_SLOW);
      long startPos = encRead();
      calBackTarget = startPos - (long)(3.0f * TILT_COUNTS_PER_DEG);
      Serial.printf("[TILT] Упор достигнут (ток %d). Отъезд 3 град\n", cur);
      tiltState = T_CAL_BACK;
    }
    break;
  }

  case T_CAL_BACK: {
    // отъехали -> ноль координат, флаги NVS, готовность
    if (encRead() <= calBackTarget) {
      encCount = 0;                          // точка отъезда = наш ноль
      tiltAngle = 3.0f;
      tiltSave(false, tiltAngle, true);
      tiltEnable(false);
      tiltState = T_IDLE;
      Serial.println("[TILT] Калибровка завершена, ноль записан");
      ws.textAll("{\"cmd\":\"tiltState\",\"val\":0}");  // странице: готово
    }
    break;
  }

  case T_IDLE:
  case T_MOVE: {
    // --- цель: потенциометр оператора (если следим) ---
    if (tiltFollow && tiltState == T_IDLE) {
      uint32_t potSum = 0;
      for (int i = 0; i < TILT_ADC_OVERS; i++) potSum += analogRead(PIN_TILT_POT);
      float deg = 90.0f * (float)potSum / (TILT_ADC_OVERS * 4095.0f);
      if (fabs(deg - tiltTarget) > 0.5f) tiltTarget = deg;   // мёртвая зона 0,5 град
    }

    float err = tiltTarget - tiltAngle;
    if (fabs(err) < 0.3f) {                  // доехали
      tiltStop(true);
      if (tiltState == T_MOVE) { tiltState = T_IDLE;
        ws.textAll("{\"cmd\":\"tiltState\",\"val\":0}"); }
      break;
    }

    bool cw = err > 0;
    tiltEnable(true);
    drive(cw, TILT_PWM_MAX);

    // --- софт-лимит: гасим ШИМ у краёв ---
    float toEdge = cw ? (TILT_MAX_DEG - TILT_EDGE_MARGIN - tiltAngle)
                      : (tiltAngle - TILT_MIN_DEG - TILT_EDGE_MARGIN);
    if (toEdge < TILT_SLOW_ZONE) {
      int duty = TILT_PWM_MIN + (int)((TILT_PWM_MAX - TILT_PWM_MIN) * (toEdge / TILT_SLOW_ZONE));
      drive(cw, duty);
    }

    // --- живой контроль тока ---
    int cur = readCurrent(cw);
    int limit = (toEdge < TILT_SLOW_ZONE) ? TILT_STALL_CAL : TILT_STALL_RUN;
    if (stallCheck(cur, limit)) {
      tiltStop(true);       // позиция достоверна: мотор стоял, энкодер всё учёл
      tiltState = T_FAULT;
      Serial.printf("[TILT] Токовый стоп в работе (%d)\n", cur);
      ws.textAll("{\"cmd\":\"tiltState\",\"val\":3}");
    }


    // --- интеграция счётчика энкодера в угол ---
    tiltAngle += (float)encRead() / TILT_COUNTS_PER_DEG;
    encCount = 0;

    // жёсткий предел: дальше софт-лимита не даем уехать даже при сбое цели
    if (tiltAngle < TILT_MIN_DEG) tiltAngle = TILT_MIN_DEG;
    if (tiltAngle > TILT_MAX_DEG) tiltAngle = TILT_MAX_DEG;
    break;
  }

  case T_FAULT:
    tiltEnable(false);
    break;
  }

  lastServiceMs = millis();
}
