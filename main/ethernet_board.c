#include "ethernet_board.h"

#include "driver/gpio.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "bridge_eth";

esp_err_t bridge_ethernet_start(esp_netif_t **netif_out)
{
    ESP_LOGI(TAG, "RMII: PHY addr=%d, MDC=%d, MDIO=%d, power GPIO=%d, reset GPIO=%d",
             CONFIG_BRIDGE_ETH_PHY_ADDR, CONFIG_BRIDGE_ETH_MDC_GPIO,
             CONFIG_BRIDGE_ETH_MDIO_GPIO, CONFIG_BRIDGE_ETH_POWER_GPIO,
             CONFIG_BRIDGE_ETH_RESET_GPIO);
    if (CONFIG_BRIDGE_ETH_POWER_GPIO >= 0) {
        ESP_RETURN_ON_ERROR(gpio_set_direction(CONFIG_BRIDGE_ETH_POWER_GPIO,
                                              GPIO_MODE_OUTPUT), TAG, "enable pin");
#ifdef CONFIG_BRIDGE_ETH_POWER_ACTIVE_LOW
        const int enable_level = 0;
#else
        const int enable_level = 1;
#endif
        ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_BRIDGE_ETH_POWER_GPIO,
                                          enable_level), TAG, "enable PHY");
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = CONFIG_BRIDGE_ETH_PHY_ADDR;
    phy_config.reset_gpio_num = CONFIG_BRIDGE_ETH_RESET_GPIO;

    eth_esp32_emac_config_t emac = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    emac.smi_gpio.mdc_num = CONFIG_BRIDGE_ETH_MDC_GPIO;
    emac.smi_gpio.mdio_num = CONFIG_BRIDGE_ETH_MDIO_GPIO;
    emac.interface = EMAC_DATA_INTERFACE_RMII;
#if CONFIG_BRIDGE_ETH_CLOCK_INPUT_GPIO0
    emac.clock_config.rmii.clock_mode = EMAC_CLK_EXT_IN;
    emac.clock_config.rmii.clock_gpio = 0;
#else
    emac.clock_config.rmii.clock_mode = EMAC_CLK_OUT;
#if CONFIG_BRIDGE_ETH_CLOCK_OUTPUT_GPIO16
    emac.clock_config.rmii.clock_gpio = 16;
#elif CONFIG_BRIDGE_ETH_CLOCK_OUTPUT_GPIO17
    emac.clock_config.rmii.clock_gpio = 17;
#else
    emac.clock_config.rmii.clock_gpio = 0;
#endif
#endif

    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&emac, &mac_config);
    ESP_RETURN_ON_FALSE(mac != NULL, ESP_ERR_NO_MEM, TAG, "create EMAC");
    esp_eth_phy_t *phy = esp_eth_phy_new_generic(&phy_config);
    if (phy == NULL) {
        mac->del(mac);
        return ESP_ERR_NO_MEM;
    }
    esp_eth_handle_t handle = NULL;
    esp_eth_config_t driver = ETH_DEFAULT_CONFIG(mac, phy);
    esp_err_t err = esp_eth_driver_install(&driver, &handle);
    if (err != ESP_OK) {
        phy->del(phy);
        mac->del(mac);
        return err;
    }

    // The server owns 10.0.0.2. This board always owns 10.0.0.1 on the cable.
    esp_netif_ip_info_t ip = {0};
    ESP_RETURN_ON_ERROR(esp_netif_str_to_ip4("10.0.0.1", &ip.ip), TAG, "Ethernet IP");
    ESP_RETURN_ON_ERROR(esp_netif_str_to_ip4(CONFIG_BRIDGE_ETH_NETMASK,
                                          &ip.netmask), TAG, "Ethernet netmask");
    // No upstream router: server is directly connected on this subnet.
    esp_netif_inherent_config_t base = ESP_NETIF_INHERENT_DEFAULT_ETH();
    base.flags &= ~ESP_NETIF_DHCP_CLIENT;
    base.ip_info = &ip;
    esp_netif_config_t config = {
        .base = &base,
        .stack = ESP_NETIF_NETSTACK_DEFAULT_ETH,
    };
    esp_netif_t *netif = esp_netif_new(&config);
    ESP_RETURN_ON_FALSE(netif != NULL, ESP_ERR_NO_MEM, TAG, "create Ethernet netif");
    esp_eth_netif_glue_handle_t glue = esp_eth_new_netif_glue(handle);
    ESP_RETURN_ON_FALSE(glue != NULL, ESP_ERR_NO_MEM, TAG, "create Ethernet glue");
    ESP_RETURN_ON_ERROR(esp_netif_attach(netif, glue), TAG, "attach Ethernet");
    ESP_RETURN_ON_ERROR(esp_netif_set_default_netif(netif), TAG, "set wired route");
    ESP_RETURN_ON_ERROR(esp_eth_start(handle), TAG, "start Ethernet");
    *netif_out = netif;
    return ESP_OK;
}
