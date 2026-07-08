#pragma once

// ============================================================
//  config.h  —  все пользовательские настройки в одном месте
// ============================================================

// ── WiFi ────────────────────────────────────────────────────
#define WIFI_SSID     "SkyNet"
#define WIFI_PASSWORD "password"

// Hostname (mDNS: http://weather-station.local)
#define DEVICE_HOSTNAME "weather-station"

// ── MQTT ────────────────────────────────────────────────────
#define MQTT_ENABLED   false          // false — отключить MQTT полностью
#define MQTT_SERVER    "192.168.1.10" // IP брокера (Home Assistant / Mosquitto)
#define MQTT_PORT      1883
#define MQTT_USER      ""             // пусто, если без авторизации
#define MQTT_PASSWORD  ""
#define MQTT_CLIENT_ID "esp32c6-weather"

// Автоматическая регистрация сенсоров в Home Assistant (MQTT Discovery)
#define MQTT_HA_DISCOVERY true

// Топики
#define MQTT_TOPIC_STATE    "weather/station/state"    // JSON payload
#define MQTT_TOPIC_TEMP     "weather/station/temperature"
#define MQTT_TOPIC_PRESSURE "weather/station/pressure"
#define MQTT_TOPIC_ALTITUDE "weather/station/altitude"
#define MQTT_TOPIC_BATTERY  "weather/station/battery"          // %
#define MQTT_TOPIC_BAT_V    "weather/station/battery_voltage"  // В
#define MQTT_TOPIC_STATUS   "weather/station/status"   // online / offline

// ── BMP280 ──────────────────────────────────────────────────
// I²C на ESP32-C6-Zero: SDA=GPIO4, SCL=GPIO5
#define BMP280_SDA_PIN  4
#define BMP280_SCL_PIN  5
// Адрес: 0x76 (SDO → GND, типично для модулей)
//        0x77 (SDO → VCC или не подключён)
#define BMP280_I2C_ADDR 0x76

// Давление на уровне моря для расчёта высоты (гПа)
#define SEA_LEVEL_HPA   1013.25f

// ── Батарея 18650 ────────────────────────────────────────────
// Делитель напряжения:
//   BAT+ ──[100 кОм]──●──[100 кОм]── GND
//                     │
//                 GPIO2 (ADC1_CH2)
// Рекомендуется керамика 100 нФ со средней точки на GND (сглаживание АЦП).
// Постоянный ток через делитель: 4.2В / 200кОм ≈ 21 мкА — пренебрежимо.
#define BATTERY_ENABLED   true
#define BATTERY_ADC_PIN   2       // любой из GPIO0..GPIO6 (ADC1), кроме занятых 4/5
#define BATTERY_DIVIDER   2.0f    // (R1+R2)/R2 = (100к+100к)/100к
#define BATTERY_CAL       1.0f    // калибровка: V_мультиметр / V_показанное
#define BATTERY_SAMPLES   16      // усреднение АЦП
#define BATTERY_LOW_V     3.30f   // порог «разряжена» → красная индикация

// ── Onboard WS2812 RGB LED ───────────────────────────────────
#define LED_PIN         8   // GPIO8 на ESP32-C6-Zero

// ── Интервалы ────────────────────────────────────────────────
#define SENSOR_INTERVAL_MS   10000UL  // опрос сенсора, мс
#define MQTT_INTERVAL_MS     30000UL  // публикация MQTT, мс (≥ SENSOR_INTERVAL)
#define MQTT_RECONNECT_MS     5000UL  // пауза между попытками реконнекта

// История давления для тренда/прогноза:
// точка раз в 5 минут × 12 точек = окно в 1 час
#define PRESSURE_HISTORY_INTERVAL_MS 300000UL

// ── OTA ──────────────────────────────────────────────────────
#define OTA_ENABLED  true
#define OTA_PASSWORD "ota_password"   // пароль для ArduinoOTA
