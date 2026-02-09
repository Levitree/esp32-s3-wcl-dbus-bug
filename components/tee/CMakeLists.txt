idf_component_register(
    SRCS "tee_reservations.c"
    INCLUDE_DIRS "include" "../../bootloader_components/tee/include" "../../bootloader_components/tee/src/include"
    LDFRAGMENTS "linker.lf"
    PRIV_REQUIRES esp_partition
)
