# components/edge_impulse/CMakeLists.txt

# 1. Gather Edge Impulse source files
file(GLOB_RECURSE COMPONENT_SRCS
    "edge-impulse-sdk/*.cpp"
    "edge-impulse-sdk/*.cc"
    "edge-impulse-sdk/*.c"

    "model-parameters/*.cpp"
    "model-parameters/*.cc"
    "model-parameters/*.c"

    "tflite-model/*.cpp"
    "tflite-model/*.cc"
    "tflite-model/*.c"
)

# 2. Remove platform porting folders that are NOT ESP32 / ESP-IDF
foreach(src ${COMPONENT_SRCS})
    if(${src} MATCHES "edge-impulse-sdk/porting/arduino" OR
       ${src} MATCHES "edge-impulse-sdk/porting/mbed" OR
       ${src} MATCHES "edge-impulse-sdk/porting/raspberry" OR
       ${src} MATCHES "edge-impulse-sdk/porting/zephyr" OR
       ${src} MATCHES "edge-impulse-sdk/porting/stm32" OR
       ${src} MATCHES "edge-impulse-sdk/porting/nordic" OR
       ${src} MATCHES "edge-impulse-sdk/porting/renesas" OR
       ${src} MATCHES "edge-impulse-sdk/porting/sony" OR
       ${src} MATCHES "edge-impulse-sdk/porting/silabs" OR
       ${src} MATCHES "edge-impulse-sdk/porting/ambiq" OR
       ${src} MATCHES "edge-impulse-sdk/porting/himax" OR
       ${src} MATCHES "edge-impulse-sdk/porting/ti" OR
       ${src} MATCHES "edge-impulse-sdk/porting/seeed" OR
       ${src} MATCHES "edge-impulse-sdk/porting/posix" OR
       ${src} MATCHES "edge-impulse-sdk/third_party/mbedtls" OR
       ${src} MATCHES "edge-impulse-sdk/porting/espressif/esp-dsp")
        list(REMOVE_ITEM COMPONENT_SRCS ${src})
    endif()
endforeach()

# 3. Add the ESP-IDF / Espressif Edge Impulse porting file
list(APPEND COMPONENT_SRCS
    "edge-impulse-sdk/porting/espressif/ei_classifier_porting.cpp"
)

# 4. Register component
idf_component_register(
    SRCS ${COMPONENT_SRCS}

    INCLUDE_DIRS
        "."
        "edge-impulse-sdk"
        "edge-impulse-sdk/classifier"
        "edge-impulse-sdk/dsp"
        "edge-impulse-sdk/dsp/kissfft"
        "edge-impulse-sdk/porting/espressif"
        "edge-impulse-sdk/third_party"
        "edge-impulse-sdk/third_party/flatbuffers/include"
        "edge-impulse-sdk/third_party/gemmlowp"
        "edge-impulse-sdk/third_party/ruy"
        "model-parameters"
        "tflite-model"

    REQUIRES
        esp_timer
        espressif__esp-dsp
)

# 5. Compiler options
target_compile_options(${COMPONENT_LIB} PRIVATE
    -DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN=1

    -Wno-error=sign-compare
    -Wno-error=attributes
    -Wno-error=unused-variable
    -Wno-unused-variable
    -Wno-error=unused-function
    -Wno-unused-function
    -Wno-error=deprecated-declarations
    -Wno-deprecated-declarations
    -Wno-error=missing-field-initializers
    -Wno-missing-field-initializers
    -Wno-error=maybe-uninitialized
    -Wno-maybe-uninitialized
)