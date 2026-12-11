# Shim for ESP-IDF 5.5: esp_video 2.6 asks for "esp_hal_cam", the camera HAL
# that ESP-IDF 6 split out of "hal". On 5.5 those headers live in "hal".
idf_component_register(REQUIRES hal)
