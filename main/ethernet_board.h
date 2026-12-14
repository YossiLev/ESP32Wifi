#pragma once

#include "esp_eth.h"
#include "esp_netif.h"

// Creates and starts Ethernet with static 10.0.0.1; no DHCP client.
esp_err_t bridge_ethernet_start(esp_netif_t **netif_out);
