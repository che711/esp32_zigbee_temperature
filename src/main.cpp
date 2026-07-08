#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>

#include "config.h"
#include "sensor.h"
#include "battery.h"
#include "webserver.h"
#include "mqtt.h"
#include "sysinfo.h"

// ============================================================
//  main.cpp  —  точка входа, WiFi, OTA, главный цикл
// ============================================================

// Глобальные буферы (пишет sensor/battery, читают web + mqtt)
static SensorData  latestData{};
static BatteryData latestBattery{};
static unsigned long lastSensorRead = 0;

// ── Статус LED (WS2812 на GPIO8) ──────────────────────────────
static void ledColor(uint8_t r, uint8_t g, uint8_t b) {
    // rgbLedWrite сам настраивает пин под RMT.
    // ВАЖНО: pinMode(LED_PIN, OUTPUT) вызывать НЕЛЬЗЯ —
    // это ломает RMT-конфигурацию адресного светодиода.
    rgbLedWrite(LED_PIN, r, g, b);
}

// ── WiFi ──────────────────────────────────────────────────────
static void wifiConnect() {
    Serial.printf("[WiFi] Подключение к %s", WIFI_SSID);
    WiFi.setHostname(DEVICE_HOSTNAME);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    ledColor(0, 0, 20);   // синий — идёт подключение

    int attempts = 0;
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        if (++attempts > 40) {
            Serial.println("\n[WiFi] Не удалось подключиться! Перезагрузка...");
            ESP.restart();
        }
    }
    Serial.printf("\n[WiFi] Подключено. IP: %s\n", WiFi.localIP().toString().c_str());
    ledColor(0, 10, 0);   // зелёный — подключено
}

// ── mDNS ─────────────────────────────────────────────────────
static void mdnsInit() {
    if (MDNS.begin(DEVICE_HOSTNAME)) {
        MDNS.addService("http", "tcp", 80);
        Serial.printf("[mDNS] Доступен: http://%s.local\n", DEVICE_HOSTNAME);
    }
}

// ── OTA ──────────────────────────────────────────────────────
static void otaInit() {
#if OTA_ENABLED
    ArduinoOTA.setHostname(DEVICE_HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);

    ArduinoOTA.onStart([]() {
        ledColor(20, 10, 0);  // оранжевый — OTA
        Serial.println("[OTA] Начало обновления...");
    });
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        Serial.printf("[OTA] %u%%\r", progress * 100 / total);
    });
    ArduinoOTA.onEnd([]() {
        Serial.println("\n[OTA] Завершено. Перезагрузка.");
        ledColor(0, 20, 0);
    });
    ArduinoOTA.onError([](ota_error_t err) {
        ledColor(20, 0, 0);   // красный — ошибка
        Serial.printf("[OTA] Ошибка[%u]: ", err);
        switch (err) {
            case OTA_AUTH_ERROR:    Serial.println("Auth Failed");    break;
            case OTA_BEGIN_ERROR:   Serial.println("Begin Failed");   break;
            case OTA_CONNECT_ERROR: Serial.println("Connect Failed"); break;
            case OTA_RECEIVE_ERROR: Serial.println("Receive Failed"); break;
            case OTA_END_ERROR:     Serial.println("End Failed");     break;
        }
    });

    ArduinoOTA.begin();
    Serial.println("[OTA] Готов к обновлениям по воздуху.");
#endif
}

// ── Печать данных в Serial ───────────────────────────────────
static void printData(const SensorData& d, const BatteryData& bat) {
    if (!d.valid) {
        Serial.println("[Sensor] Нет данных.");
        return;
    }

    // Метеоданные
    Serial.println("─────────────────────────────────────────");
    Serial.printf("[Погода]  T: %.2f°C  |  P: %.2f гПа (%.1f мм.рт.ст.)\n",
                  d.temperature, d.pressure, d.pressureMmHg);
    Serial.printf("[Погода]  Alt: %.1f м  |  QNH: %.2f гПа  |  ρ: %.4f кг/м³\n",
                  d.altitude, d.pressureQnh, d.airDensity);

    char trendSign = d.pressureTrend >= 0 ? '+' : ' ';
    Serial.printf("[Погода]  Тренд: %c%.3f гПа/ч  |  Прогноз: %s %s\n",
                  trendSign, d.pressureTrend,
                  forecastEmoji(d.forecastIcon), forecastText(d.forecastIcon));

    // Питание
#if BATTERY_ENABLED
    if (bat.valid) {
        Serial.printf("[Питание] АКБ: %.2f В (%u%%)%s\n",
                      bat.voltage, bat.percent,
                      bat.low ? "  ⚠ РАЗРЯЖЕНА" : "");
    } else {
        Serial.println("[Питание] USB / АКБ не обнаружена");
    }
#endif

    // Системная информация
    SysInfo sys = sysInfoRead();
    Serial.printf("[Система] Чип: %.1f°C  |  CPU: %lu МГц  |  Heap: %lu кБ свободно (%u%%)\n",
                  sys.chipTempC, (unsigned long)sys.cpuFreqMHz,
                  (unsigned long)(sys.freeHeap / 1024), sys.heapUsedPct);
    Serial.printf("[Сеть]    %s  |  IP: %s  |  RSSI: %ld dBm (%u%%) %s\n",
                  sys.ssid.c_str(), sys.ip.c_str(),
                  (long)sys.rssi, sys.rssiPct, rssiQuality(sys.rssi));
}

// ─────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n\n=== ESP32-C6 Weather Station ===");

    ledColor(0, 0, 5);   // dim синий при старте

    // Сенсор
    if (!sensorInit()) {
        // Мигаем красным при ошибке сенсора, но продолжаем
        for (int i = 0; i < 5; i++) {
            ledColor(20, 0, 0); delay(200);
            ledColor(0, 0, 0);  delay(200);
        }
    }

    // Батарея
    batteryInit();

    // Первое чтение сразу
    latestData    = sensorRead();
    latestBattery = batteryRead();
    printData(latestData, latestBattery);

    wifiConnect();
    sysInfoInit();
    mdnsInit();
    otaInit();

    webServerInit(&latestData, &latestBattery);

#if MQTT_ENABLED
    mqttInit();
#endif

    Serial.println("[Setup] Готово!\n");
}

void loop() {
    // OTA
#if OTA_ENABLED
    ArduinoOTA.handle();
#endif

    // Веб-сервер
    webServerHandle();

    // Опрос сенсора и батареи по таймеру
    unsigned long now = millis();
    if (now - lastSensorRead >= SENSOR_INTERVAL_MS) {
        lastSensorRead = now;
        latestData    = sensorRead();
        latestBattery = batteryRead();
        printData(latestData, latestBattery);

        // Индикация: зелёный — норма, жёлтый — АКБ разряжена,
        // красный — ошибка сенсора
        if (!latestData.valid) {
            ledColor(3, 0, 0);
        } else if (latestBattery.valid && latestBattery.low) {
            ledColor(6, 3, 0);
            delay(50);
            ledColor(0, 0, 0);
        } else {
            ledColor(0, 3, 0);
            delay(50);
            ledColor(0, 0, 0);
        }
    }

    // MQTT
#if MQTT_ENABLED
    mqttLoop(latestData, latestBattery);
#endif
}
