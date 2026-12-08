#ifndef OTA_H
#define OTA_H

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

// Регистрирует HTTP-обработчик /update (POST, multipart)
void otaInit(AsyncWebServer& server);
// Неблокирующий сервис: окно подтверждения и отложенная перезагрузка
void otaService();
// Подтверждение новой прошивки оператором (снятие флага)
void otaConfirm();
// Ручной откат: на предыдущий слот, если он валиден, иначе на factory
void otaRollback();
// Проверка BOOT-кнопки: зажата при подаче питания -> принудительный factory
void otaBootCheck();
// Отправка версии/раздела/статуса на страницу
void sendFwInfo();
// запуск 3-минутного окна, если флаг стоит
void  otaPendingStart();   


#endif
