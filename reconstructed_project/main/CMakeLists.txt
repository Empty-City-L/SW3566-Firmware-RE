file(GLOB_RECURSE APP_SOURCES "../src/*.cpp")

idf_component_register(
    SRCS ${APP_SOURCES}
    INCLUDE_DIRS "../include" "include"
    REQUIRES
        esp_driver_gpio
        esp_driver_i2c
        esp_driver_spi
        esp_driver_ledc
        esp_http_server
        esp_wifi
        esp_netif
        esp_event
        esp_timer
        nvs_flash
        mbedtls
        json
        lwip
        lvgl
)
