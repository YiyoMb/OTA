idf_component_register(
    SRCS "app_main.c"
    INCLUDE_DIRS "."
    REQUIRES 
        esp_wifi 
        esp_http_client 
        esp_https_ota 
        nvs_flash 
        driver 
        esp_timer
        esp_netif
        esp_event
        app_update
        mbedtls        
)