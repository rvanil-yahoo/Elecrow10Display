#pragma once

#include <Arduino.h>
#include <FS.h>
#include <memory>
#include <vector>

namespace odf {

struct PsramPixelDeleter {
  void operator()(uint16_t* pixels) const;
};

using PixelBuffer = std::unique_ptr<uint16_t[], PsramPixelDeleter>;

class PhotoStorage {
 public:
  bool begin();
  void displaySlideshow();

 private:
  bool indexPhotoBatch(size_t maxEntries);
  bool selectNextPhoto(String& path, size_t& photoCount);
  bool preparePhoto(const String& path, PixelBuffer& pixels, uint16_t& width, uint16_t& height);
  bool showPreparedPhoto(const String& path, const PixelBuffer& pixels, uint16_t width, uint16_t height);
  bool showPhoto(const String& path);
  bool decodeJpegToRgb565(const String& sourcePath, uint16_t targetW, uint16_t targetH,
                          PixelBuffer& pixels, uint16_t& outW, uint16_t& outH);

  bool isMounted_ = false;
  bool displayInitialized_ = false;
  uint32_t lastSlideAtMs_ = 0;
  uint32_t lastPreparationMs_ = 0;
  String currentPhotoPath_;
  std::vector<String> photoPaths_;
  File photoDirectory_;
  bool indexingComplete_ = false;
};

}  // namespace odf
