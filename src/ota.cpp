#include "ota.h"
#include <Update.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include "version.h"
#include "tilt.h"          // tiltState, tiltStop

// --- внешние узлы (определены в main.cpp) ---
extern AsyncWebSocket ws;
extern bool rotBusy();
extern bool tiltBusy();
extern void stopMotor();
extern void holdOff(bool byUser);
extern void motorEnable(bool on);

#define OTA_CONFIRM_MS 180000UL    // окно подтверждения: 3 минуты

// --- состояние модуля ---
static uint32_t pendingUntil = 0;  // 0 = окна подтверждения нет
static uint32_t rebootAt     = 0;  // отложенная перезагрузка после заливки
static uint32_t lastProgMs   = 0;

// =================================================================
// ПОИСК ЦЕЛИ ОТКАТА: валидный образ в другом OTA-слоте, иначе factory
// =================================================================
static const esp_partition_t* findRollbackTarget() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  const esp_partition_t* best = NULL;

  esp_partition_iterator_t it =
    esp_partition_find(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_MIN, NULL);
  while (it) {
    const esp_partition_t* p = esp_partition_get(it);
    if (p != running) {
      esp_ota_img_states_t st;
      // ESP_OTA_IMG_VALID = образ цел и не требует проверки
      if (esp_ota_get_state_partition(p, &st) == ESP_OK && st == ESP_OTA_IMG_VALID)
        best = p;
    }
    it = esp_partition_next(it);
  }
  esp_partition_iterator_release(it);

  if (best) return best;
  return esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
}

// =================================================================
// ОТКАТ: переключаем bootloader на запасной слот и перезагружаемся
// =================================================================
static void doRollback(bool manual) {
  const esp_partition_t* running = esp_ota_get_running_partition();

  // Окно закрыто ДО любых ветвлений — иначе каждый проход loop()
  // снова попадает в откат и отодвигает rebootAt: вечный цикл без перезагрузки
  Preferences p; p.begin("ota", false); p.putBool("pend", false); p.end();
  pendingUntil = 0;

  if (strcmp(running->label, "factory") == 0) {
    Serial.println("[OTA] Откат невозможен: работаем из factory");
    sendFwInfo();
    return;
  }

  const esp_partition_t* target = findRollbackTarget();
  if (!target) { Serial.println("[OTA] Цель отката не найдена!"); return; }

  Serial.printf("[OTA] Откат: %s -> %s\n", running->label, target->label);
  esp_ota_set_boot_partition(target);
  ws.textAll("{\"cmd\":\"otaDone\",\"val\":2}");
  rebootAt = millis() + 500;
}


// =================================================================
// ПРИЁМ ФАЙЛА ПРОШИВКИ
// =================================================================
static void onUpload(AsyncWebServerRequest *request, String filename,
                     size_t index, uint8_t *data, size_t len, bool final) {
  static bool rejected = false;

  if (index == 0) {
    rejected = false;
    // --- защита: не обновляемся с работающими узлами ---
    if (rotBusy() || tiltBusy()) {
      Serial.println("[OTA] Отказ: узлы заняты");
      request->send(409, "text/plain", "Узлы в движении — остановите их и повторите");
      rejected = true;
      return;
    }
    // глушим всё: вращение стоп, драйверы выключены, наклон остановлен
    stopMotor();
    holdOff(true);
    tiltStop(tiltState == T_MOVE);
    if (tiltState == T_MOVE) tiltState = T_IDLE;
    motorEnable(false);

    // Update сам выберет НЕактивный OTA-слот (esp_ota_get_next_update_partition)
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      Serial.printf("[OTA] begin() ошибка: %s\n", Update.errorString());
      request->send(500, "text/plain", "Не удалось начать обновление");
      rejected = true;
      return;
    }
    Serial.println("[OTA] Начата загрузка прошивки");
  }

  if (rejected) return;

  if (Update.write(data, len) != len)
    Serial.printf("[OTA] write() ошибка: %s\n", Update.errorString());

  // прогресс на страницу (грубо: multipart добавляет байты к полезной нагрузке,
  // поэтому 100% может прийти чуть раньше — точный прогресс считает браузер)
  int pct = -1;
  size_t total = request->contentLength();
  if (total > 0) pct = (int)(100.0f * (index + len) / total);
  if (pct >= 0 && millis() - lastProgMs >= 250) {
    lastProgMs = millis();
    char buf[48];
    snprintf(buf, sizeof(buf), "{\"cmd\":\"otaProg\",\"val\":%d}", pct);
    ws.textAll(buf);
  }

  if (final) {
    bool ok = Update.end(true);
    if (ok) {
      // ставим флаг "не подтверждено": после перезагрузки откроется окно на 3 мин
      Preferences p; p.begin("ota", false); p.putBool("pend", true); p.end();
      Serial.println("[OTA] Прошивка записана, перезагрузка через 1 с");
      request->send(200, "text/plain", "OK");
      ws.textAll("{\"cmd\":\"otaDone\",\"val\":1}");
      rebootAt = millis() + 1000;
    } else {
      Serial.printf("[OTA] end() ошибка: %s\n", Update.errorString());
      request->send(500, "text/plain", Update.errorString());
    }
  }
}

// =================================================================
// API
// =================================================================
void otaInit(AsyncWebServer& server) {
  server.on("/update", HTTP_POST,
            [](AsyncWebServerRequest *request) { /* ответ уже отправлен в onUpload */ },
            onUpload);
}

void otaConfirm() {
  // Помечаем текущий образ как подтверждённый в otadata:
  // именно этот статус ищет findRollbackTarget() при откате
  esp_ota_mark_app_valid_cancel_rollback();
  Preferences p; p.begin("ota", false); p.putBool("pend", false); p.end();
  pendingUntil = 0;
  Serial.println("[OTA] Прошивка подтверждена оператором");
}


void otaRollback() { doRollback(true); }

void otaBootCheck() {
  pinMode(0, INPUT_PULLUP);      // BOOT = GPIO0
  delay(50);
  if (digitalRead(0) == LOW) {
    Serial.println("[OTA] BOOT зажат при старте — принудительный переход на factory");
    const esp_partition_t* f = esp_partition_find_first(ESP_PARTITION_TYPE_APP,
                                                        ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
    if (f) {
      esp_ota_set_boot_partition(f);
      Preferences p; p.begin("ota", false); p.putBool("pend", false); p.end();
      delay(100);
      ESP.restart();
    }
  }
}

void otaService() {
  // отложенная перезагрузка после успешной заливки/отката
  if (rebootAt && millis() >= rebootAt) {
    rebootAt = 0;
    Serial.println("[OTA] Перезагрузка...");
    delay(100);
    ESP.restart();
  }

  // окно подтверждения: раз в секунду — обратный отсчёт на страницу
  if (pendingUntil) {
    static uint32_t lastTick = 0;
    if (millis() - lastTick >= 1000) { lastTick = millis(); sendFwInfo(); }
    if (millis() >= pendingUntil) {
      Serial.println("[OTA] Время подтверждения истекло — откат");
      doRollback(false);
    }
  }
}

void sendFwInfo() {
  const esp_partition_t* p = esp_ota_get_running_partition();
  Preferences pref; pref.begin("ota", true);
  bool pend = pref.getBool("pend", false);
  pref.end();

  char buf[192];
  snprintf(buf, sizeof(buf),
           "{\"cmd\":\"fw\",\"ver\":\"%s\",\"build\":\"%s\",\"part\":\"%s\",\"pend\":%d,\"left\":%d}",
           FW_VERSION, FW_BUILD, p->label, pend ? 1 : 0,
           pend ? (int)((pendingUntil - millis()) / 1000) : 0);
  ws.textAll(buf);
}

// вызывается из setup(), если во флеше стоит флаг "не подтверждено"
void otaPendingStart() {
  Preferences p; p.begin("ota", true);
  bool pend = p.getBool("pend", false);
  p.end();
  if (pend) {
    pendingUntil = millis() + OTA_CONFIRM_MS;
    Serial.println("[OTA] Новая прошивка: окно подтверждения 3 минуты");
  }
}
