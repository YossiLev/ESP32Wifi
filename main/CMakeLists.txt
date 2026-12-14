idf_component_register(SRCS "bridge_main.c" "ethernet_board.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_wifi esp_eth esp_netif esp_event
                                     nvs_flash esp_driver_gpio freertos log esp_common)
