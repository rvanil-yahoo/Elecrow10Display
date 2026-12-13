#include "PhotoStorage.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "FrameStorage.h"
#include <TJpg_Decoder.h>
#include <driver/sdmmc_host.h>
#include <esp_err.h>
#include <esp_display_panel.hpp>
#include <esp_heap_caps.h>
#include <esp_ldo_regulator.h>
#include <esp_random.h>
#include <esp_vfs_fat.h>
#include <freertos/task.h>
#include <lvgl.h>
#include <sdmmc_cmd.h>

#include "FrameConfig.h"
#include "lvgl_v8_port.h"

namespace odf {

namespace {

std::unique_ptr<esp_panel::board::Board> gDisplayBoard;
esp_panel::drivers::LCD* gLcd = nullptr;
esp_panel::drivers::Touch* gTouch = nullptr;
lv_obj_t* gLvImage = nullptr;
lv_obj_t* gLvMessageOverlay = nullptr;
lv_obj_t* gLvMessageTitle = nullptr;
lv_obj_t* gLvMessageBody = nullptr;
lv_obj_t* gLvMessageCountdown = nullptr;
String gLvMessageShownTitle;
String gLvMessageShownBody;
uint32_t gLvMessageShownCountdown = UINT32_MAX;
lv_color_t* gLvImageBuffer = nullptr;
lv_img_dsc_t gLvImageDescriptor = {};
uint16_t gLvImageWidth = 0;
uint16_t gLvImageHeight = 0;
bool gLvglInitialized = false;
sdmmc_card_t* gSdCard = nullptr;

bool enablePanelPower() {
  static esp_ldo_channel_handle_t ldo3Handle = nullptr;
  static esp_ldo_channel_handle_t ldo4Handle = nullptr;
  const esp_ldo_channel_config_t ldo3Config = {
      .chan_id = 3,
      .voltage_mv = 2500,
  };
  const esp_ldo_channel_config_t ldo4Config = {
      .chan_id = 4,
      .voltage_mv = 3300,
  };

  esp_err_t result = esp_ldo_acquire_channel(&ldo3Config, &ldo3Handle);
  if (result != ESP_OK) {
    Serial.printf("[Display] Failed to enable MIPI LDO3: %s\n", esp_err_to_name(result));
    return false;
  }
  result = esp_ldo_acquire_channel(&ldo4Config, &ldo4Handle);
  if (result != ESP_OK) {
    Serial.printf("[Display] Failed to enable touch LDO4: %s\n", esp_err_to_name(result));
    return false;
  }
  return true;
}

bool isJpegFile(const String& path) {
  String lower = path;
  lower.toLowerCase();
  return lower.endsWith(".jpg") || lower.endsWith(".jpeg");
}

struct DecodedImageBuffer {
  uint16_t* pixels = nullptr;
  uint16_t width = 0;
  uint16_t height = 0;
  bool active = false;
};

DecodedImageBuffer gDecodedImage;

bool tftOutputBuffer(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t* bitmap) {
  if (bitmap == nullptr || w == 0 || h == 0 || !gDecodedImage.active || gDecodedImage.pixels == nullptr ||
      gDecodedImage.width == 0 || gDecodedImage.height == 0) {
    return false;
  }

  if (x < 0 || y < 0) {
    return true;
  }

  const uint16_t maxX = static_cast<uint16_t>(std::min<int>(x + w, gDecodedImage.width));
  const uint16_t maxY = static_cast<uint16_t>(std::min<int>(y + h, gDecodedImage.height));
  const size_t sourcePixelCount = static_cast<size_t>(w) * h;
  for (uint16_t row = y; row < maxY; ++row) {
    const uint16_t srcRow = row - y;
    const size_t dstIndex = static_cast<size_t>(row) * gDecodedImage.width;
    const size_t srcOffset = static_cast<size_t>(srcRow) * w;
    for (uint16_t col = x; col < maxX; ++col) {
      const uint16_t srcCol = col - x;
      const size_t srcIndex = srcOffset + srcCol;
      if (srcIndex < sourcePixelCount) {
        gDecodedImage.pixels[dstIndex + col] = bitmap[srcIndex];
      }
    }
  }

  return true;
}

uint8_t chooseJpegScale(uint16_t sourceW, uint16_t sourceH, int frameW, int frameH) {
  const int panelW = std::max(1, frameW);
  const int panelH = std::max(1, frameH);

  uint8_t scale = 0;
  while (scale < 3) {
    const uint16_t nextW = sourceW >> (scale + 1);
    const uint16_t nextH = sourceH >> (scale + 1);
    if (nextW >= static_cast<uint16_t>(panelW) &&
        nextH >= static_cast<uint16_t>(panelH)) {
      ++scale;
    } else {
      break;
    }
  }

  return scale;
}

uint16_t scaledDimension(uint16_t value, uint8_t scale) {
  const uint16_t result = value >> scale;
  return result == 0 ? 1 : result;
}

class LvglLockGuard {
 public:
  LvglLockGuard() : locked_(lvgl_port_lock(-1)) {}
  ~LvglLockGuard() {
    if (locked_) {
      lvgl_port_unlock();
    }
  }

  explicit operator bool() const { return locked_; }

 private:
  bool locked_;
};

bool ensureLvglDisplay() {
  if (gLvglInitialized) {
    return true;
  }

  LvglLockGuard lock;
  if (!lock) {
    return false;
  }

  lv_obj_set_style_bg_color(lv_scr_act(), lv_color_black(), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(lv_scr_act(), LV_OPA_COVER, LV_PART_MAIN);

  gLvglInitialized = true;
  Serial.println("[LVGL] Display UI initialized on the MIPI-DSI driver.");
  return true;
}

bool updateLvglImage(const uint16_t* imagePixels, uint16_t imageW, uint16_t imageH) {
  if (!gLvglInitialized && !ensureLvglDisplay()) {
    return false;
  }
  LvglLockGuard lock;
  if (!lock) {
    return false;
  }

  if (imagePixels == nullptr || imageW == 0 || imageH == 0) {
    Serial.println("[LVGL] Invalid image buffer or dimensions.");
    return false;
  }

  if (gLvImage == nullptr) {
    gLvImage = lv_img_create(lv_scr_act());
    if (gLvImage == nullptr) {
      Serial.println("[LVGL] Failed to create image widget.");
      return false;
    }
  }

  if (gLvImageWidth != imageW || gLvImageHeight != imageH || gLvImageBuffer == nullptr) {
    const size_t imageBytes = static_cast<size_t>(imageW) * imageH * sizeof(lv_color_t);
    auto* newBuffer = static_cast<lv_color_t*>(heap_caps_malloc(imageBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (newBuffer == nullptr) {
      newBuffer = static_cast<lv_color_t*>(malloc(imageBytes));
    }
    if (newBuffer == nullptr) {
      Serial.println("[LVGL] Failed to allocate image buffer.");
      return false;
    }
    lv_img_cache_invalidate_src(&gLvImageDescriptor);
    heap_caps_free(gLvImageBuffer);
    gLvImageBuffer = newBuffer;
    gLvImageWidth = imageW;
    gLvImageHeight = imageH;
  }

  const size_t pixelCount = static_cast<size_t>(imageW) * imageH;
  for (size_t i = 0; i < pixelCount; ++i) {
    const uint16_t pixel = imagePixels[i];
    const uint8_t r = static_cast<uint8_t>(((pixel >> 11) & 0x1F) * 255 / 31);
    const uint8_t g = static_cast<uint8_t>(((pixel >> 5) & 0x3F) * 255 / 63);
    const uint8_t b = static_cast<uint8_t>((pixel & 0x1F) * 255 / 31);
    gLvImageBuffer[i] = lv_color_make(r, g, b);
  }

  gLvImageDescriptor.header.always_zero = 0;
  gLvImageDescriptor.header.w = imageW;
  gLvImageDescriptor.header.h = imageH;
  gLvImageDescriptor.header.cf = LV_IMG_CF_TRUE_COLOR;
  gLvImageDescriptor.data_size = static_cast<uint32_t>(pixelCount * sizeof(lv_color_t));
  gLvImageDescriptor.data = reinterpret_cast<const uint8_t*>(gLvImageBuffer);

  lv_img_cache_invalidate_src(&gLvImageDescriptor);
  lv_img_set_src(gLvImage, &gLvImageDescriptor);
  lv_obj_set_size(gLvImage, imageW, imageH);
  lv_obj_center(gLvImage);
  lv_obj_invalidate(gLvImage);
  lv_refr_now(nullptr);
  return true;
}

bool drawRgb565Direct(const uint16_t* imagePixels, uint16_t imageW, uint16_t imageH) {
  if (gLcd == nullptr || imagePixels == nullptr || imageW == 0 || imageH == 0) {
    return false;
  }

  const int frameWidth = gLcd->getFrameWidth();
  const int frameHeight = gLcd->getFrameHeight();
  if (frameWidth <= 0 || frameHeight <= 0 || imageW > frameWidth || imageH > frameHeight) {
    return false;
  }

  constexpr int kClearRows = 20;
  PixelBuffer blackRows(static_cast<uint16_t*>(heap_caps_calloc(
      static_cast<size_t>(frameWidth) * kClearRows, sizeof(uint16_t),
      MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
  if (blackRows == nullptr) {
    return false;
  }

  for (int y = 0; y < frameHeight; y += kClearRows) {
    const int rows = std::min(kClearRows, frameHeight - y);
    bool drawn = false;
    for (int attempt = 0; attempt < 30 && !drawn; ++attempt) {
      drawn = gLcd->drawBitmap(
          0, y, frameWidth, rows,
          reinterpret_cast<const uint8_t*>(blackRows.get()), -1);
      if (!drawn) {
        delay(100);
      }
    }
    if (!drawn) {
      return false;
    }
  }

  const int x = (frameWidth - imageW) / 2;
  const int y = (frameHeight - imageH) / 2;
  for (int attempt = 0; attempt < 30; ++attempt) {
    if (gLcd->drawBitmap(
            x, y, imageW, imageH,
            reinterpret_cast<const uint8_t*>(imagePixels), -1)) {
      return true;
    }
    delay(100);
  }
  return false;
}

bool renderUserMessage(const String& title, const String& body, uint32_t remainingSeconds) {
  if (!gLvglInitialized && !ensureLvglDisplay()) {
    return false;
  }
  LvglLockGuard lock;
  if (!lock) {
    return false;
  }
  if (gLvMessageOverlay == nullptr) {
    gLvMessageOverlay = lv_obj_create(lv_scr_act());
    gLvMessageTitle = lv_label_create(gLvMessageOverlay);
    gLvMessageBody = lv_label_create(gLvMessageOverlay);
    gLvMessageCountdown = lv_label_create(gLvMessageOverlay);
    if (gLvMessageOverlay == nullptr || gLvMessageTitle == nullptr || gLvMessageBody == nullptr ||
        gLvMessageCountdown == nullptr) {
      return false;
    }
    lv_obj_remove_style_all(gLvMessageOverlay);
    lv_obj_set_size(gLvMessageOverlay, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(gLvMessageOverlay, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(gLvMessageOverlay, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_pad_all(gLvMessageOverlay, 48, LV_PART_MAIN);
    lv_obj_set_flex_flow(gLvMessageOverlay, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(gLvMessageOverlay, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(gLvMessageOverlay, 28, LV_PART_MAIN);

    lv_obj_set_width(gLvMessageTitle, LV_PCT(92));
    lv_obj_set_style_text_color(gLvMessageTitle, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(gLvMessageTitle, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_set_style_text_align(gLvMessageTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    lv_obj_set_width(gLvMessageBody, LV_PCT(92));
    lv_label_set_long_mode(gLvMessageBody, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(gLvMessageBody, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_align(gLvMessageBody, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    lv_obj_set_width(gLvMessageCountdown, LV_PCT(92));
    lv_obj_set_style_text_color(gLvMessageCountdown, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_text_font(gLvMessageCountdown, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_set_style_text_align(gLvMessageCountdown, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  }

  if (gLvMessageShownTitle == title && gLvMessageShownBody == body &&
      gLvMessageShownCountdown == remainingSeconds) {
    return true;
  }
  lv_label_set_text(gLvMessageTitle, title.c_str());
  lv_label_set_text(gLvMessageBody, body.c_str());
  char countdown[48];
  if (remainingSeconds == 0) {
    snprintf(countdown, sizeof(countdown), "Waiting...");
  } else {
    snprintf(countdown, sizeof(countdown), "Slideshow resumes in %lu seconds",
             static_cast<unsigned long>(remainingSeconds));
  }
  lv_label_set_text(gLvMessageCountdown, countdown);
  lv_obj_move_foreground(gLvMessageOverlay);
  lv_obj_invalidate(gLvMessageOverlay);
  lv_refr_now(nullptr);
  gLvMessageShownTitle = title;
  gLvMessageShownBody = body;
  gLvMessageShownCountdown = remainingSeconds;
  return true;
}

void dismissUserMessageOverlay() {
  LvglLockGuard lock;
  if (!lock) {
    return;
  }
  if (gLvMessageOverlay != nullptr) {
    lv_obj_del(gLvMessageOverlay);
    gLvMessageOverlay = nullptr;
    gLvMessageTitle = nullptr;
    gLvMessageBody = nullptr;
    gLvMessageCountdown = nullptr;
    gLvMessageShownTitle = "";
    gLvMessageShownBody = "";
    gLvMessageShownCountdown = UINT32_MAX;
    lv_obj_invalidate(lv_scr_act());
    lv_refr_now(nullptr);
  }
}

void resizeRgb565Bilinear(const uint16_t* src, uint16_t srcW, uint16_t srcH,
                          uint16_t dstW, uint16_t dstH, uint16_t* dst) {
  if (src == nullptr || dst == nullptr || srcW == 0 || srcH == 0 || dstW == 0 || dstH == 0) {
    return;
  }

  for (uint16_t y = 0; y < dstH; ++y) {
    const uint32_t sourceY = dstH > 1
        ? static_cast<uint32_t>(y) * (srcH - 1) * 256 / (dstH - 1)
        : 0;
    const uint16_t y0 = static_cast<uint16_t>(sourceY >> 8);
    const uint16_t y1 = std::min<uint16_t>(static_cast<uint16_t>(y0 + 1), srcH - 1);
    const uint16_t fy = static_cast<uint16_t>(sourceY & 0xFF);

    for (uint16_t x = 0; x < dstW; ++x) {
      const uint32_t sourceX = dstW > 1
          ? static_cast<uint32_t>(x) * (srcW - 1) * 256 / (dstW - 1)
          : 0;
      const uint16_t x0 = static_cast<uint16_t>(sourceX >> 8);
      const uint16_t x1 = std::min<uint16_t>(static_cast<uint16_t>(x0 + 1), srcW - 1);
      const uint16_t fx = static_cast<uint16_t>(sourceX & 0xFF);

      const uint16_t p00 = src[static_cast<size_t>(y0) * srcW + x0];
      const uint16_t p10 = src[static_cast<size_t>(y0) * srcW + x1];
      const uint16_t p01 = src[static_cast<size_t>(y1) * srcW + x0];
      const uint16_t p11 = src[static_cast<size_t>(y1) * srcW + x1];

      const uint32_t topR = (p00 >> 11) * (256 - fx) + (p10 >> 11) * fx;
      const uint32_t topG = ((p00 >> 5) & 0x3F) * (256 - fx) +
                            ((p10 >> 5) & 0x3F) * fx;
      const uint32_t topB = (p00 & 0x1F) * (256 - fx) + (p10 & 0x1F) * fx;
      const uint32_t bottomR = (p01 >> 11) * (256 - fx) + (p11 >> 11) * fx;
      const uint32_t bottomG = ((p01 >> 5) & 0x3F) * (256 - fx) +
                               ((p11 >> 5) & 0x3F) * fx;
      const uint32_t bottomB = (p01 & 0x1F) * (256 - fx) + (p11 & 0x1F) * fx;

      const uint16_t r = static_cast<uint16_t>(
          (topR * (256 - fy) + bottomR * fy) >> 16);
      const uint16_t g = static_cast<uint16_t>(
          (topG * (256 - fy) + bottomG * fy) >> 16);
      const uint16_t b = static_cast<uint16_t>(
          (topB * (256 - fy) + bottomB * fy) >> 16);
      dst[static_cast<size_t>(y) * dstW + x] =
          static_cast<uint16_t>((r << 11) | (g << 5) | b);
    }
    if ((y % 32) == 0) {
      vTaskDelay(1);
    }
  }
}

}  // namespace

void PsramPixelDeleter::operator()(uint16_t* pixels) const {
  heap_caps_free(pixels);
}

bool PhotoStorage::begin() {
  if (isMounted_) {
    return true;
  }

  Serial.println("[Storage] Initializing SD_MMC one-bit bus...");
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.slot = SDMMC_HOST_SLOT_0;
  host.max_freq_khz = kSdMmcFrequencyKhz;

  sdmmc_slot_config_t slotConfig = SDMMC_SLOT_CONFIG_DEFAULT();
  slotConfig.clk = static_cast<gpio_num_t>(kSdMmcClockPin);
  slotConfig.cmd = static_cast<gpio_num_t>(kSdMmcCommandPin);
  slotConfig.d0 = static_cast<gpio_num_t>(kSdMmcData0Pin);
  slotConfig.width = 1;
  slotConfig.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

  const esp_vfs_fat_sdmmc_mount_config_t mountConfig = {
      .format_if_mount_failed = kSdFormatIfEmpty,
      .max_files = 5,
      .allocation_unit_size = 16 * 1024,
  };

  Serial.print("[Storage] Trying SD_MMC mount at ");
  Serial.print(kSdMmcFrequencyKhz);
  Serial.println(" kHz");
  const esp_err_t mountResult =
      esp_vfs_fat_sdmmc_mount("/sd", &host, &slotConfig, &mountConfig, &gSdCard);
  if (mountResult != ESP_OK) {
    Serial.printf("[Storage] Failed to mount SD card over SD_MMC: %s\n",
                  esp_err_to_name(mountResult));
    Serial.print("[Storage] CLK/CMD/D0 pins: ");
    Serial.print(kSdMmcClockPin);
    Serial.print("/");
    Serial.print(kSdMmcCommandPin);
    Serial.print("/");
    Serial.println(kSdMmcData0Pin);
    return false;
  }
  frameStorage().setMountpoint("/sd");

  Serial.println("[Storage] SD_MMC card mounted.");

  if (!frameStorage().exists(kPhotoDirectory)) {
    Serial.print("[Storage] Creating photo directory: ");
    Serial.println(kPhotoDirectory);
    if (!frameStorage().mkdir(kPhotoDirectory)) {
      Serial.println("[Storage] Failed to create photo directory.");
      return false;
    }
  }

  isMounted_ = true;
  photoDirectory_ = frameStorage().open(kPhotoDirectory);
  indexingComplete_ = !photoDirectory_ || !photoDirectory_.isDirectory();
  if (!indexPhotoBatch(50)) {
    Serial.println("[Storage] Initial photo index batch is empty.");
  }
  Serial.printf("[Storage] SD ready at %lu ms.\n", static_cast<unsigned long>(millis()));
  return true;
}

bool PhotoStorage::decodeJpegToRgb565(const String& sourcePath, uint16_t targetW, uint16_t targetH,
                                      PixelBuffer& pixels, uint16_t& outW, uint16_t& outH) {
  if (targetW == 0 || targetH == 0) {
    return false;
  }

  uint16_t srcW = 0;
  uint16_t srcH = 0;
  const JRESULT sizeResult = TJpgDec.getFsJpgSize(&srcW, &srcH, sourcePath.c_str(), frameStorage());
  if (sizeResult != JDR_OK) {
    Serial.print("[Display] Failed to read JPEG size for ");
    Serial.print(sourcePath);
    Serial.print(" (JRESULT=");
    Serial.print(static_cast<int>(sizeResult));
    Serial.println(")");
    Serial.println("[Display] The source file is not a valid JPEG for display; keeping the original.");
    return false;
  }

  if (srcW == 0 || srcH == 0) {
    Serial.println("[Display] Invalid JPEG dimensions.");
    return false;
  }
  if (static_cast<uint32_t>(srcW) * targetH >= static_cast<uint32_t>(srcH) * targetW) {
    targetH = static_cast<uint16_t>(std::max<uint32_t>(1U, static_cast<uint32_t>(srcH) * targetW / srcW));
  } else {
    targetW = static_cast<uint16_t>(std::max<uint32_t>(1U, static_cast<uint32_t>(srcW) * targetH / srcH));
  }
  const uint8_t jpegScale = chooseJpegScale(srcW, srcH, targetW, targetH);
  const uint16_t scaledW = scaledDimension(srcW, jpegScale);
  const uint16_t scaledH = scaledDimension(srcH, jpegScale);

  pixels = PixelBuffer(static_cast<uint16_t*>(
      heap_caps_malloc(static_cast<size_t>(scaledW) * scaledH * sizeof(uint16_t),
                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
  if (pixels == nullptr || scaledW == 0 || scaledH == 0) {
    return false;
  }

  gDecodedImage.width = scaledW;
  gDecodedImage.height = scaledH;
  gDecodedImage.pixels = pixels.get();
  gDecodedImage.active = true;

  TJpgDec.setSwapBytes(false);
  TJpgDec.setJpgScale(static_cast<uint8_t>(1U << jpegScale));
  TJpgDec.setCallback([](int16_t x, int16_t y, uint16_t blockW, uint16_t blockH, uint16_t* bitmap) {
    if (bitmap == nullptr || !gDecodedImage.active || gDecodedImage.pixels == nullptr) {
      return false;
    }

    if (x < 0 || y < 0 || x >= static_cast<int16_t>(gDecodedImage.width) || y >= static_cast<int16_t>(gDecodedImage.height)) {
      return true;
    }

    for (uint16_t row = 0; row < blockH; ++row) {
      const int16_t drawY = y + row;
      if (drawY < 0 || drawY >= static_cast<int16_t>(gDecodedImage.height)) {
        continue;
      }
      for (uint16_t col = 0; col < blockW; ++col) {
        const int16_t drawX = x + col;
        if (drawX < 0 || drawX >= static_cast<int16_t>(gDecodedImage.width)) {
          continue;
        }
        gDecodedImage.pixels[static_cast<size_t>(drawY) * gDecodedImage.width + drawX] = bitmap[row * blockW + col];
      }
    }
    static uint32_t lastYieldMs = 0;
    if (millis() - lastYieldMs >= 10UL) {
      vTaskDelay(1);
      lastYieldMs = millis();
    }
    return true;
  });

  const JRESULT renderResult = TJpgDec.drawFsJpg(0, 0, sourcePath.c_str(), frameStorage());
  gDecodedImage.active = false;
  gDecodedImage.pixels = nullptr;
  gDecodedImage.width = 0;
  gDecodedImage.height = 0;

  if (renderResult != JDR_OK) {
    Serial.print("[Display] JPEG decode failed for: ");
    Serial.print(sourcePath);
    Serial.print(" (JRESULT=");
    Serial.print(static_cast<int>(renderResult));
    Serial.println(")");
    Serial.println("[Display] Keeping the original source file so the slideshow can continue.");
    return false;
  }

  if (scaledW == targetW && scaledH == targetH) {
    outW = scaledW;
    outH = scaledH;
    return true;
  }

  PixelBuffer resized(static_cast<uint16_t*>(
      heap_caps_malloc(static_cast<size_t>(targetW) * targetH * sizeof(uint16_t),
                       MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)));
  if (resized == nullptr) {
    return false;
  }

  resizeRgb565Bilinear(pixels.get(), scaledW, scaledH, targetW, targetH, resized.get());
  pixels = std::move(resized);
  outW = targetW;
  outH = targetH;
  return true;
}

bool PhotoStorage::indexPhotoBatch(size_t maxEntries) {
  if (indexingComplete_) {
    return !photoPaths_.empty();
  }
  if (!photoDirectory_ || !photoDirectory_.isDirectory()) {
    Serial.println("[Display] Cannot open /photos directory.");
    indexingComplete_ = true;
    return false;
  }

  File entry;
  for (size_t indexed = 0; indexed < maxEntries; ++indexed) {
    entry = photoDirectory_.openNextFile();
    if (!entry) {
      indexingComplete_ = true;
      photoDirectory_.close();
      break;
    }
    if (!entry.isDirectory()) {
      String candidatePath = String(entry.path());
      if (isJpegFile(candidatePath)) {
        photoPaths_.push_back(candidatePath);
      }
    }
    entry.close();
  }
  if (indexingComplete_) {
    Serial.printf("[Storage] Indexed %u JPEG paths.\n",
                  static_cast<unsigned>(photoPaths_.size()));
  }
  return !photoPaths_.empty();
}

bool PhotoStorage::selectNextPhoto(String& path, size_t& photoCount) {
  path = "";
  photoCount = photoPaths_.size();
  if (photoPaths_.empty()) {
    return false;
  }

  uint32_t index = esp_random() % photoPaths_.size();
  if (photoPaths_.size() > 1 && photoPaths_[index] == currentPhotoPath_) {
    index = (index + 1 + (esp_random() % (photoPaths_.size() - 1))) %
            photoPaths_.size();
  }
  path = photoPaths_[index];
  return true;
}

bool pollDoubleTap() {
  static bool touchWasDown = false;
  static uint32_t lastTapMs = 0;
  static int lastTapX = 0;
  static int lastTapY = 0;

  if (gTouch == nullptr) {
    return false;
  }

  esp_panel::drivers::TouchPoint point;
  const int count = gTouch->readPoints(&point, 1, 0);
  const bool touchIsDown = count > 0;
  bool doubleTap = false;

  if (touchIsDown && !touchWasDown) {
    const uint32_t now = millis();
    const uint32_t elapsed = lastTapMs == 0 ? UINT32_MAX : now - lastTapMs;
    const int deltaX = point.x - lastTapX;
    const int deltaY = point.y - lastTapY;
    const uint32_t distanceSquared =
        static_cast<uint32_t>(deltaX * deltaX + deltaY * deltaY);
    const uint32_t maxDistanceSquared =
        static_cast<uint32_t>(kDoubleTapMaxDistance) * kDoubleTapMaxDistance;

    if (elapsed >= kDoubleTapMinMs && elapsed <= kDoubleTapMaxMs &&
        distanceSquared <= maxDistanceSquared) {
      doubleTap = true;
      lastTapMs = 0;
    } else {
      lastTapMs = now;
      lastTapX = point.x;
      lastTapY = point.y;
    }
  }

  touchWasDown = touchIsDown;
  return doubleTap;
}

bool PhotoStorage::preparePhoto(const String& path, PixelBuffer& pixels, uint16_t& width,
                                uint16_t& height) {
  if (!kEnableDisplayOutput) {
    return true;
  }

  if (gLcd == nullptr) {
    Serial.println("[Display] LCD not ready; cannot render: " + path);
    return false;
  }

  const int frameWidth = gLcd->getFrameWidth();
  const int frameHeight = gLcd->getFrameHeight();
  if (frameWidth <= 0 || frameHeight <= 0) {
    Serial.println("[Display] Invalid LCD frame dimensions.");
    return false;
  }

  width = static_cast<uint16_t>(frameWidth);
  height = static_cast<uint16_t>(frameHeight);
  pixels.reset();
  if (!decodeJpegToRgb565(path, width, height, pixels, width, height)) {
    Serial.print("[Display] Failed to decode image for display: ");
    Serial.println(path);
    return false;
  }
  return true;
}

bool PhotoStorage::showPreparedPhoto(const String& path, const PixelBuffer& pixels, uint16_t width,
                                     uint16_t height) {
  if (!kEnableDisplayOutput) {
    Serial.println("[Display] Output disabled; slideshow selected: " + path);
    return true;
  }
  Serial.print("[Display] Render ");
  Serial.print(path);
  Serial.print(" target=");
  Serial.print(width);
  Serial.print("x");
  Serial.println(height);
  if (!drawRgb565Direct(pixels.get(), width, height)) {
    return false;
  }
  Serial.println("[Display] Showing decoded image via MIPI direct draw: " + path);
  return true;
}

bool PhotoStorage::showPhoto(const String& path) {
  PixelBuffer pixels;
  uint16_t width = 0;
  uint16_t height = 0;
  return preparePhoto(path, pixels, width, height) && showPreparedPhoto(path, pixels, width, height);
}

void PhotoStorage::displaySlideshow() {
  if (!displayInitialized_) {
    if (kEnableDisplayOutput) {
      if (!psramFound()) {
        Serial.println("[Display] PSRAM not detected. MIPI display setup may fail.");
      } else {
        Serial.print("[Display] PSRAM detected (bytes): ");
        Serial.println(ESP.getPsramSize());
      }
      if (!enablePanelPower()) {
        return;
      }
      gDisplayBoard = std::make_unique<esp_panel::board::Board>();
      if (!gDisplayBoard->init()) {
        Serial.println("[Display] Failed to initialize MIPI display board metadata.");
        return;
      }

      if (!gDisplayBoard->begin()) {
        Serial.println("[Display] Failed to start MIPI display board.");
        return;
      }
      auto* backlight = gDisplayBoard->getBacklight();
      if (backlight != nullptr &&
          !backlight->setBrightness(kBacklightBrightnessPercent)) {
        Serial.println("[Display] Failed to set backlight brightness.");
        return;
      }
      gLcd = gDisplayBoard->getLCD();
      gTouch = gDisplayBoard->getTouch();
      if (gLcd == nullptr) {
        Serial.println("[Display] LCD driver unavailable after board init.");
        return;
      }
      TJpgDec.setSwapBytes(false);
      Serial.println("[Display] 1024x600 MIPI-DSI direct drawing initialized for slideshow.");
    } else {
      Serial.println("[Display] Slideshow output is disabled in FrameConfig.");
    }
    displayInitialized_ = true;
  }

  if (!isMounted_) {
    Serial.println("[Display] Waiting for SD card; no display transaction started.");
    return;
  }

  indexPhotoBatch(25);
  const uint32_t now = millis();
  const bool advanceRequested = pollDoubleTap();
  const uint32_t minimumHoldMs =
      lastPreparationMs_ < kSlideDurationMs ? kSlideDurationMs - lastPreparationMs_ : 0;
  if (!advanceRequested && lastSlideAtMs_ != 0 &&
      (now - lastSlideAtMs_) < minimumHoldMs) {
    return;
  }

  String path;
  size_t photoFileCount = 0;
  const bool selected = selectNextPhoto(path, photoFileCount);
  if (!selected) {
    static uint32_t lastNoPhotoLogMs = 0;
    if (lastNoPhotoLogMs == 0 || now - lastNoPhotoLogMs > 10000UL) {
      Serial.println("[Display] No JPEG photos available for slideshow.");
      lastNoPhotoLogMs = now;
    }
    return;
  }

  currentPhotoPath_ = path;
  const uint32_t scanDoneMs = millis();
  if (showPhoto(path)) {
    const uint32_t slideCommittedMs = millis();
    lastSlideAtMs_ = slideCommittedMs;
    lastPreparationMs_ = slideCommittedMs - now;
    Serial.printf("[Display] Slide committed at %lu ms (%u files): scan %lu ms, render %lu ms; target cadence %lu ms.\n",
                  static_cast<unsigned long>(slideCommittedMs),
                  static_cast<unsigned>(photoFileCount),
                  static_cast<unsigned long>(scanDoneMs - now),
                  static_cast<unsigned long>(slideCommittedMs - scanDoneMs),
                  static_cast<unsigned long>(kSlideDurationMs));
  } else {
    lastSlideAtMs_ = millis();
    lastPreparationMs_ = 0;
    Serial.println("[Display] Render failed; waiting one slide interval before trying again.");
  }
}

}  // namespace odf
