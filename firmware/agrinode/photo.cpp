#include "photo.h"
#include "storage.h"
#include "esp_camera.h"

namespace {
// Waveshare ESP32-S3-SIM7670G-4G V2 camera pins (tested earlier).
camera_config_t cameraConfig(uint8_t quality) {
  camera_config_t c = {};
  c.pin_pwdn = -1;
  c.pin_reset = -1;
  c.pin_xclk = 39;
  c.pin_sccb_sda = 15;
  c.pin_sccb_scl = 16;
  c.pin_d0 = 7;
  c.pin_d1 = 8;
  c.pin_d2 = 9;
  c.pin_d3 = 10;
  c.pin_d4 = 11;
  c.pin_d5 = 12;
  c.pin_d6 = 13;
  c.pin_d7 = 14;
  c.pin_vsync = 42;
  c.pin_href = 41;
  c.pin_pclk = 46;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_JPEG;
  c.frame_size = FRAMESIZE_QXGA;  // 2048 x 1536, the largest that worked reliably
  c.jpeg_quality = quality;
  c.fb_count = 1;
  c.fb_location = CAMERA_FB_IN_PSRAM;
  c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  return c;
}
// Starts the camera and returns one settled frame, or nullptr.
camera_fb_t *openAndShoot(uint8_t quality) {
  camera_config_t config = cameraConfig(quality);
  if (esp_camera_init(&config) != ESP_OK) return nullptr;
  // let exposure and white balance settle
  for (int i = 0; i < 8; i++) {
    camera_fb_t *frame = esp_camera_fb_get();
    if (frame) esp_camera_fb_return(frame);
    delay(120);
  }
  camera_fb_t *frame = esp_camera_fb_get();
  if (!frame) esp_camera_deinit();
  return frame;
}

void close(camera_fb_t *frame) {
  esp_camera_fb_return(frame);
  // PWDN is not wired: software standby is the only way to rest the sensor.
  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor && sensor->id.PID == OV5640_PID) sensor->set_reg(sensor, 0x3008, 0xFF, 0x42);
  esp_camera_deinit();
}
}  // namespace

namespace photo {

bool capture(const String &name, uint8_t quality, bool save, size_t &bytes) {
  bytes = 0;
  camera_fb_t *frame = openAndShoot(quality);
  if (!frame) return false;
  bytes = frame->len;
  bool ok = frame->len > 1000 && (!save || storage::savePhoto(name, frame->buf, frame->len));
  close(frame);
  return ok;
}

uint8_t *grab(uint8_t quality, size_t &bytes) {
  bytes = 0;
  camera_fb_t *frame = openAndShoot(quality);
  if (!frame) return nullptr;
  uint8_t *copy = (uint8_t *)ps_malloc(frame->len);
  if (copy) {
    memcpy(copy, frame->buf, frame->len);
    bytes = frame->len;
  }
  close(frame);
  return copy;
}

}  // namespace photo
