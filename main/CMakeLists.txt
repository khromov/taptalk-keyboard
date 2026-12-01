idf_component_register(
    SRCS
        "app_main.c"
        "app_sm.c"
        "board.c"
        "config_store.c"
        "provisioning.c"
        "pmic.c"
        "ui/ui.cpp"
        "ui/src/halo_assets.cpp"
        "audio_capture.c"
        "beeper.c"
        "diagnostics.c"
        "net_wifi.c"
        "stt_client.c"
        "hid_kbd.c"
        "hw_button.c"
        "ble_kbd.c"
        "orient.c"
    INCLUDE_DIRS "."
    LDFRAGMENTS "linker.lf"
    REQUIRES
        core
        halo
        esp_wifi
        esp_netif
        esp_http_server
        esp_http_client
        esp_app_format
        nvs_flash
        esp-tls
        esp_timer
        lwip
        driver
        esp_driver_i2c
        esp_driver_i2s
        esp_driver_gpio
        esp_driver_usb_serial_jtag
        vfs
        bt
        esp_hid
)

# The screens draw every frame, and the big button's wave is rasterised per pixel by code in this file: built at the
# project's debug level (-Og) one frame of it took the whole 16 ms. -O2 for this one file, as the display engine
# (components/halo) is built optimised whatever the project's level.
set_source_files_properties("ui/ui.cpp" PROPERTIES COMPILE_OPTIONS "-O2")
