idf_component_register(
    SRCS "bootloader_rtc_lib.c" "rtc_lib_impl.c"
    INCLUDE_DIRS "../../components/rtc_lib/include"
)

# Add linker script for RTC lib sections
target_linker_script(${COMPONENT_LIB} INTERFACE "${CMAKE_CURRENT_LIST_DIR}/rtc_lib.ld")

# Force linker to include the whole archive (hooks are weak symbols)
target_link_libraries(${COMPONENT_LIB} INTERFACE
    "-Wl,--whole-archive" ${COMPONENT_LIB} "-Wl,--no-whole-archive"
)