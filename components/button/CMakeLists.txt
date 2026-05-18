
idf_component_register(
    SRCS 
        "button_adc.c"
        "button_gpio.c"
        "iot_button.c"
    INCLUDE_DIRS 
        include
        "./include"
        ${IDF_PATH}/components/driver/deprecated/driver
    REQUIRES 
        esp_adc
        esp_driver_gpio
        esp_driver_gptimer
        esp_driver_ledc
        esp_timer
        driver
)
