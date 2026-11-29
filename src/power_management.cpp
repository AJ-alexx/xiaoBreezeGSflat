#include "power_management.h"

#include <WiFi.h>
#include <esp_bt.h>
#include <esp_wifi.h>
#include <time.h>

extern Settings settings;
extern const char* ntpServer;

void configureTimeZoneFromLocation() {
  char tzBuffer[40];
  bool inEurope = settings.latitude >= 35.0f && settings.latitude <= 72.0f &&
                  settings.longitude >= -10.0f && settings.longitude <= 40.0f;
  int roundedOffset = (int)lroundf(settings.longitude / 15.0f);
  if (inEurope) {
    roundedOffset = constrain(roundedOffset, 0, 3);
    snprintf(tzBuffer, sizeof(tzBuffer), "LOC%+dLOCST,M3.5.0/2,M10.5.0/3", -roundedOffset);
  } else {
    roundedOffset = constrain(roundedOffset, -12, 12);
    snprintf(tzBuffer, sizeof(tzBuffer), "UTC%+d", -roundedOffset);
  }
  configTzTime(tzBuffer, ntpServer);
}

void disableBluetoothForPowerSave() {
  esp_bt_controller_status_t status = esp_bt_controller_get_status();
  if (status == ESP_BT_CONTROLLER_STATUS_ENABLED) {
    esp_err_t err = esp_bt_controller_disable();
    if (err != ESP_OK) {
      Serial.printf("BT disable failed: %d\n", (int)err);
      return;
    }
    status = esp_bt_controller_get_status();
  }
  if (status == ESP_BT_CONTROLLER_STATUS_INITED) {
    esp_err_t err = esp_bt_controller_deinit();
    if (err != ESP_OK) {
      Serial.printf("BT deinit failed: %d\n", (int)err);
      return;
    }
  }
  esp_err_t err = esp_bt_mem_release(ESP_BT_MODE_BLE);
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    Serial.printf("BT memory release failed: %d\n", (int)err);
  }
}

void initPowerManagementHardware() {
  if (!setCpuFrequencyMhz(80)) Serial.println("CPU frequency configuration failed.");
  disableBluetoothForPowerSave();
}

float getBatteryVoltage() { return NAN; }

void handleBatteryAndSleep() {
  if (settings.batteryPowered || settings.sleepScheduleEnabled) {
    Serial.println("XIAO has no battery voltage divider; battery sleep disabled.");
    settings.batteryPowered = false;
    settings.sleepScheduleEnabled = false;
  }
}

void handleLowBatteryAtStartup() {
  Serial.println("XIAO: battery voltage sensing and low-battery protection unavailable.");
  handleBatteryAndSleep();
}
