# TEE Blob Component
#
# Builds the TEE code as a standalone binary blob that gets linked into
# RTC Fast memory. All code in src/ automatically goes to the correct sections.

# Register as ESP-IDF component first (required for bootloader build system)
idf_component_register(
    PRIV_REQUIRES bootloader_support soc esp_hw_support hal
)

# The rest only runs during actual build, not during requirements gathering
if(NOT CMAKE_BUILD_EARLY_EXPANSION)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
idf_build_get_property(target IDF_TARGET)
idf_build_get_property(idf_path IDF_PATH)

# Get the cross-compiler prefix
if(target STREQUAL "esp32s3")
    set(CROSS_COMPILE "xtensa-esp32s3-elf-")
elseif(target STREQUAL "esp32")
    set(CROSS_COMPILE "xtensa-esp32-elf-")
elseif(target STREQUAL "esp32c3")
    set(CROSS_COMPILE "riscv32-esp-elf-")
else()
    message(FATAL_ERROR "Unsupported target: ${target}")
endif()

# Paths
set(TEE_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src")
set(TEE_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/tee_build")
set(TEE_LD "${CMAKE_CURRENT_SOURCE_DIR}/tee.ld")
set(TEE_ELF "${TEE_BUILD_DIR}/tee.elf")
set(TEE_BIN "${TEE_BUILD_DIR}/tee.bin")
set(TEE_HEADER "${CMAKE_CURRENT_BINARY_DIR}/include/tee_blob_data.h")

# Source files for the TEE blob
set(TEE_SOURCES
    ${TEE_SRC_DIR}/xtensa_vectors.S
    ${TEE_SRC_DIR}/syscall_dispatch.c
)

# Include directories for TEE blob compilation
set(TEE_INCLUDES
    ${TEE_SRC_DIR}/include
    ${TEE_SRC_DIR}/include/${target}
    ${idf_path}/components/xtensa/include
    ${idf_path}/components/xtensa/${target}/include
    ${CMAKE_BINARY_DIR}/config
)

# Compiler flags
set(TEE_COMMON_FLAGS
    -mlongcalls
    -ffunction-sections
    -fdata-sections
    -Os
    -g
)

set(TEE_C_FLAGS ${TEE_COMMON_FLAGS}
    -std=gnu17
    -fno-builtin
)

set(TEE_ASM_FLAGS ${TEE_COMMON_FLAGS})

# Build include path string
set(TEE_INCLUDE_FLAGS "")
foreach(inc ${TEE_INCLUDES})
    list(APPEND TEE_INCLUDE_FLAGS "-I${inc}")
endforeach()

# Create build directory
file(MAKE_DIRECTORY ${TEE_BUILD_DIR})
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/include)

# Object files
set(TEE_OBJECTS "")
foreach(src ${TEE_SOURCES})
    get_filename_component(src_name ${src} NAME_WE)
    get_filename_component(src_ext ${src} EXT)
    set(obj_file "${TEE_BUILD_DIR}/${src_name}.o")
    list(APPEND TEE_OBJECTS ${obj_file})

    if(src_ext STREQUAL ".S" OR src_ext STREQUAL ".s")
        # Assembly file
        add_custom_command(
            OUTPUT ${obj_file}
            COMMAND ${CROSS_COMPILE}gcc ${TEE_ASM_FLAGS} ${TEE_INCLUDE_FLAGS}
                    -c ${src} -o ${obj_file}
            DEPENDS ${src}
            COMMENT "Assembling TEE: ${src_name}${src_ext}"
            VERBATIM
        )
    else()
        # C file
        add_custom_command(
            OUTPUT ${obj_file}
            COMMAND ${CROSS_COMPILE}gcc ${TEE_C_FLAGS} ${TEE_INCLUDE_FLAGS}
                    -c ${src} -o ${obj_file}
            DEPENDS ${src}
            COMMENT "Compiling TEE: ${src_name}${src_ext}"
            VERBATIM
        )
    endif()
endforeach()

# Link to ELF
add_custom_command(
    OUTPUT ${TEE_ELF}
    COMMAND ${CROSS_COMPILE}ld -T ${TEE_LD} -o ${TEE_ELF} ${TEE_OBJECTS}
    DEPENDS ${TEE_OBJECTS} ${TEE_LD}
    COMMENT "Linking TEE blob"
    VERBATIM
)

# Convert to raw binary
add_custom_command(
    OUTPUT ${TEE_BIN}
    COMMAND ${CROSS_COMPILE}objcopy -O binary ${TEE_ELF} ${TEE_BIN}
    DEPENDS ${TEE_ELF}
    COMMENT "Creating TEE binary"
    VERBATIM
)

# Generate C header with blob data using Python script
set(TEE_GEN_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/gen_blob_header.py")
add_custom_command(
    OUTPUT ${TEE_HEADER}
    COMMAND ${Python3_EXECUTABLE} ${TEE_GEN_SCRIPT} ${TEE_BIN} ${TEE_ELF} ${TEE_HEADER}
    DEPENDS ${TEE_BIN} ${TEE_ELF} ${TEE_GEN_SCRIPT}
    COMMENT "Generating TEE blob header"
    VERBATIM
)

# Custom target for the blob
add_custom_target(tee_blob_gen ALL
    DEPENDS ${TEE_HEADER}
)

# Make the generated header available
target_include_directories(${COMPONENT_LIB} INTERFACE
    ${CMAKE_CURRENT_BINARY_DIR}/include
)

# Ensure blob is built before component
add_dependencies(${COMPONENT_LIB} tee_blob_gen)

endif()  # NOT CMAKE_BUILD_EARLY_EXPANSION
