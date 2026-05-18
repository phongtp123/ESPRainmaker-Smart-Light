
set(srcs
    "app_main.c"
    "app_driver.c"
)

set(include_dirs
    "include"
)

set(DEVELOPMENT_BOARD "board_esp32c3_devkitc.h")

# Khai báo thêm thư mục chứa các components riêng
set(EXTRA_COMPONENT_DIRS
    "${CMAKE_CURRENT_LIST_DIR}/../components"
)
# set(EXTRA_COMPONENT_DIRS
#     "E:/hk9/t4_pbl5/esp-rainmaker/components"
# )

idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS ${include_dirs}
    PRIV_REQUIRES esp_wifi nvs_flash button driver
    REQUIRES wifi_provisioning app_storage light_driver
)

idf_build_set_property(COMPILE_DEFINITIONS
    "-DDEVELOPMENT_BOARD=\"${DEVELOPMENT_BOARD}\""
    APPEND
)

