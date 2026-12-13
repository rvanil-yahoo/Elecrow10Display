#include "PhotoFrameApp.h"

#include "FrameConfig.h"

namespace odf {

void PhotoFrameApp::setup() {
  Serial.begin(115200);
  Serial.println("SD Card Photo Frame booting...");
  Serial.println("Project: Elecrow ESP32-P4 digital photo frame");
  Serial.println("Photo folder: " + String(kPhotoDirectory));
}

void PhotoFrameApp::loop() {
  if (!storageReady_) {
    photoStorage_.displaySlideshow();
    const uint32_t now = millis();
    if (lastStorageRetryMs_ == 0 || now - lastStorageRetryMs_ >= 1000UL) {
      lastStorageRetryMs_ = now;
      storageReady_ = photoStorage_.begin();
    }
  } else {
    photoStorage_.displaySlideshow();
  }
  delay(16);
}

}  // namespace odf
