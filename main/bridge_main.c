#include <assert.h>
#include <stdbool.h>
#include "ethernet_board.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static const char *TAG = "lock001";
static bool ethernet_ready;

static void network_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == ETH_EVENT) {
        if (id == ETHERNET_EVENT_CONNECTED) {
            ESP_LOGI(TAG, "Ethernet link UP: ESP32 10.0.0.1 -> server 10.0.0.2");
        } else if (id == ETHERNET_EVENT_DISCONNECTED) {
            ESP_LOGW(TAG, "Ethernet link DOWN; Wi-Fi remains available");
        }
    } else if (base == WIFI_EVENT) {
        if (id == WIFI_EVENT_AP_START) {
            ESP_LOGI(TAG, "AP lock001 ready at 192.168.4.1");
            // This handler is registered after the default AP handler, so
            // the interface is up before NAPT is enabled (an API requirement).
            if (ethernet_ready) {
                ESP_ERROR_CHECK(esp_netif_napt_enable((esp_netif_t *)arg));
                ESP_LOGI(TAG, "Wi-Fi to Ethernet NAT enabled");
            }
        } else if (id == WIFI_EVENT_AP_STACONNECTED) {
            ESP_LOGI(TAG, "Wi-Fi client connected");
        } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
            ESP_LOGI(TAG, "Wi-Fi client disconnected");
        }
    } else if (base == IP_EVENT && id == IP_EVENT_ASSIGNED_IP_TO_CLIENT) {
        ip_event_assigned_ip_to_client_t *event = data;
        ESP_LOGI(TAG, "Wi-Fi client assigned " IPSTR, IP2STR(&event->ip));
    }
}

static void start_access_point(void)
{
    esp_netif_t *ap = esp_netif_create_default_wifi_ap();
    assert(ap != NULL);
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                              network_event, ap));
    // Separate subnets are essential: clients must route 10.0.0.2 via the AP.
    esp_err_t err = esp_netif_dhcps_stop(ap);
    if (err != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) {
        ESP_ERROR_CHECK(err);
    }
    esp_netif_ip_info_t ip = {0};
    ESP_ERROR_CHECK(esp_netif_str_to_ip4("192.168.4.1", &ip.ip));
    ip.gw = ip.ip;
    ESP_ERROR_CHECK(esp_netif_str_to_ip4("255.255.255.0", &ip.netmask));
    ESP_ERROR_CHECK(esp_netif_set_ip_info(ap, &ip));
    ESP_ERROR_CHECK(esp_netif_dhcps_start(ap));

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    wifi_config_t config = {
        .ap = {
            .ssid = "lock001",
            .ssid_len = sizeof("lock001") - 1,
            .password = "0123456789",
            .channel = 1,
            .max_connection = 4,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .pmf_cfg = {.required = false},
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID,
                                              network_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_ASSIGNED_IP_TO_CLIENT,
                                              network_event, NULL));
#ifndef CONFIG_BRIDGE_ETH_WIRING_CONFIRMED
    ESP_LOGW(TAG, "Wi-Fi only: Ethernet wiring is unconfirmed.");
    ESP_LOGW(TAG, "Verify PHY, MDC/MDIO, clock, reset/power pins in SDK Configuration -> Lock001 bridge.");
    start_access_point();
    return;
#endif

    esp_netif_t *ethernet = NULL;
    err = bridge_ethernet_start(&ethernet);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Ethernet initialization failed: %s; Wi-Fi AP remains available.",
                 esp_err_to_name(err));
        start_access_point();
        return;
    }
    ethernet_ready = true;
    start_access_point();
    ESP_LOGI(TAG, "Website: http://10.0.0.2:%d/", CONFIG_BRIDGE_WEBSITE_PORT);
    ESP_LOGI(TAG, "WebSockets: ws://10.0.0.2:%d/<your-websocket-path>",
             CONFIG_BRIDGE_WEBSOCKET_PORT);
}
