#pragma once

#include "PhotoStorage.h"

namespace odf {

class PhotoFrameApp {
 public:
  void setup();
  void loop();

 private:
  PhotoStorage photoStorage_;
  bool storageReady_ = false;
  uint32_t lastStorageRetryMs_ = 0;
};

}  // namespace odf
