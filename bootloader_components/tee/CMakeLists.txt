idf_build_get_property(target IDF_TARGET)

set(priv_includes "src/include"
             "src/include/${target}")

idf_component_register(
    SRCS "src/bootloader.c"
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS ${priv_includes}
    PRIV_REQUIRES bootloader_support bootloader esp_app_format soc esp_hw_support esp_system hal esp_security xtensa esp_rom tee_blob
)
