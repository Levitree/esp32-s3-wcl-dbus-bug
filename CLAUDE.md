# Project Instructions

## ESP-IDF Environment

- Use the prerelease IDF build at `~/esp/v6.0/esp-idf`
- `idf.py` is NOT sourced by default - always source before IDF operations:
  ```bash
  source ~/esp/v6.0/esp-idf/export.sh
  ```
- **Do not flash** - building is allowed
- Use xtensa-esp32s3 utilities for inspecting compiled objects (e.g., `xtensa-esp32s3-elf-objdump`, `xtensa-esp32s3-elf-readelf`)
