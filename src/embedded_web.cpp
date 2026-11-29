#include <Arduino.h>
#include <LittleFS.h>
#include <esp_partition.h>

#include "board_config.h"
#include "embedded_web.h"
#include "web_assets.h"

bool installEmbeddedWeb() {
  const esp_partition_t* partition = esp_partition_find_first(
      ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!partition || partition->address != 0x670000 || partition->size != 0x180000) {
    Serial.println("Wrong partition scheme: select Default with spiffs (3MB APP/1.5MB SPIFFS), 8MB flash, and upload again.");
    return false;
  }
  if (!LittleFS.begin(true)) {
    Serial.println("Embedded web UI: LittleFS mount/format failed.");
    return false;
  }

  File marker = LittleFS.open("/embedded-version.txt", "r");
  String installed = marker ? marker.readString() : String();
  marker.close();
  bool complete = installed == EMBEDDED_WEB_VERSION;
  for (const EmbeddedWebAsset& asset : EMBEDDED_WEB_ASSETS) {
    File existing = LittleFS.open(asset.path, "r");
    if (!existing || existing.size() != asset.size ||
        LittleFS.exists(asset.plainPath)) complete = false;
    existing.close();
  }
  if (complete) return true;

  for (const EmbeddedWebAsset& asset : EMBEDDED_WEB_ASSETS) {
    File file = LittleFS.open(asset.path, "w");
    if (!file || file.write(asset.data, asset.size) != asset.size) {
      Serial.printf("Embedded web UI: writing %s failed.\n", asset.path);
      file.close();
      return false;
    }
    file.close();
    // The static server prefers an old uncompressed file over our gzip copy.
    if (LittleFS.exists(asset.plainPath) && !LittleFS.remove(asset.plainPath)) {
      Serial.printf("Embedded web UI: removing obsolete %s failed.\n", asset.plainPath);
      return false;
    }
  }
  marker = LittleFS.open("/embedded-version.txt", "w");
  if (!marker || marker.print(EMBEDDED_WEB_VERSION) != strlen(EMBEDDED_WEB_VERSION)) {
    Serial.println("Embedded web UI: writing version marker failed.");
    marker.close();
    return false;
  }
  marker.close();
  Serial.println("Embedded web UI installed. No filesystem upload required.");
  return true;
}
