# main/CMakeLists.txt

idf_component_register(
    SRCS "dataset_recorder.cpp"
    INCLUDE_DIRS "."
    REQUIRES edge_impulse driver fatfs sdmmc esp_driver_spi
    PRIV_REQUIRES esp_driver_i2s esp_driver_gpio esp_timer 
)

target_compile_options(${COMPONENT_LIB} PRIVATE
    "-Wno-error=missing-field-initializers"
    "-Wno-missing-field-initializers"
    "-Wno-error=deprecated-declarations"
)