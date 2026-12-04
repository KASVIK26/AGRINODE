# Earlier work (outside this repository)

Sketch paths are on the owner's PC. Several contain WiFi credentials in plain
text: remove them before copying any code into this repository.

| Topic | Location |
|---|---|
| Sensor dashboard (I2C + soil, WiFi) | Downloads\AgriNode_Final_Presentation_Dashboard_FINAL |
| Soil sensor Modbus diagnostic | OneDrive\Documents\Arduino\sketch_aug17a |
| Battery gauge | OneDrive\Documents\Arduino\sketch_aug14a |
| GNSS tests | OneDrive\Documents\Arduino\sketch_aug13a, sketch_aug13d |
| Camera still photo (indoor tuning) | OneDrive\Documents\Arduino\sketch_aug13c_fixed |
| Camera live view, low heat | OneDrive\Documents\Arduino\sketch_stream_cool |
| Camera live view, low latency | OneDrive\Documents\Arduino\sketch_stream_smooth |
| Waveshare demo code | Downloads\ESP32-S3-A-SIM7670X-4G-V2 |

## Camera lessons
- V2 pins: XCLK 39, SIOD 15, SIOC 16, Y2-Y9 7-14, VSYNC 42, HREF 41, PCLK 46.
- PSRAM disabled in Tools makes camera sketches fail.
- PWDN is not wired; OV5640 software standby (register 0x3008 = 0x42) before
  deinit works, and a later init wakes it.
- Indoors: 8x gain ceiling, longer exposure and more warm-up frames removed most
  vertical lines.
- Owner reports the low-heat stream runs cool but was laggy. Feedback on the
  low-latency version is not recorded.
