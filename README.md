# lock001 — ESP32 Wi-Fi to Ethernet bridge

Connect a phone, tablet, or computer to an ESP32 access point and reach a
private server over Ethernet. The ESP32 routes IPv4 traffic using source NAT,
so the wired server sees requests coming from **10.0.0.1**.

Built with **ESP-IDF v6.1.1** for the original **ESP32**, using an
ESP32-ETH01 V1.4 / WT32-ETH01-compatible Ethernet board.

## Network setup

```text
Wi-Fi clients                  ESP32                         Private server
192.168.4.x  <-- lock001 -->  Wi-Fi: 192.168.4.1
                             Ethernet: 10.0.0.1  <-- RJ45 -->  10.0.0.2
                                                             HTTP: 8021
                                                             WebSocket: 9001
```

| Setting | Default |
| --- | --- |
| Wi-Fi network | `lock001` |
| Wi-Fi password | `0123456789` |
| Wi-Fi security / channel | WPA2-PSK / channel 1, 2.4 GHz |
| Maximum connected devices | 4 |
| Client addresses | DHCP on `192.168.4.0/24` |
| Wi-Fi gateway | `192.168.4.1` |
| ESP32 Ethernet address | `10.0.0.1` |
| Ethernet subnet mask | `255.255.255.0` |
| Wired server address | `10.0.0.2` |

After connecting to Wi-Fi, open:

- Website: **http://10.0.0.2:8021/index.html**
- WebSocket: **ws://10.0.0.2:9001/**, with the application's actual path if needed.

Traffic is forwarded at the IP layer. HTTP paths, queries, and WebSocket data
are preserved. All application ports can pass through; the two port settings
in the project configuration only control the URLs printed at startup.

The server must listen on `10.0.0.2` or `0.0.0.0`, use a subnet mask that
places `10.0.0.1` on its local subnet, and allow the application ports through
its firewall. The ESP32 uses a static Ethernet address and does not request a
DHCP lease from the server. Replies to its NAT address do not require a new
server default gateway.

## Hardware and power

You need an original ESP32 with a compatible RMII Ethernet PHY, an Ethernet
cable, and a USB-to-UART programming adapter or matching programming base.
The configured board profile is:

| Signal | Configuration |
| --- | --- |
| PHY | LAN8720 family, using ESP-IDF's generic IEEE 802.3 PHY driver |
| PHY address | 1 |
| MDC / MDIO | GPIO23 / GPIO18 |
| PHY / oscillator enable | GPIO16, active high |
| Reference clock | External 50 MHz input on GPIO0 |
| PHY reset | No dedicated GPIO |
| Flash | 8 MB, DIO mode, Boya support enabled |

The profile matches the photographed **ESP32 V1.4** board's layout and
WT32-style header labels. Check your board's schematic before using another
revision. SPI Ethernet controllers such as W5500 require a different driver.

For standalone operation, connect a **regulated 5 V supply** to the board's
**5V** and **GND** pins. Use a supply capable of at least **500 mA**; 1 A gives
margin. Disconnect the programming base before switching to this arrangement.
The saved firmware starts automatically when powered.

For a separate UART adapter, connect ESP32 **TX0 → adapter RX**,
**RX0 → adapter TX**, and common **GND**. UART signals must use **3.3 V logic**.
Do not apply 5 V to the 3V3 pin or GPIOs.

Board references:
[Espressif's WT32-ETH01 pin definitions](https://github.com/espressif/arduino-esp32/blob/master/variants/wt32-eth01/pins_arduino.h)
and [Wireless-Tag's power and pin descriptions](https://wiki.wireless-tag.com/docs/en/WT32-ETH01/board_features.html).

## Build and upload

### VS Code

1. Install the **Espressif ESP-IDF** extension.
2. Run **ESP-IDF: Open ESP-IDF Installation Manager** from the Command Palette
   (**Ctrl+Shift+P**) and install ESP-IDF **v6.1.1** with ESP32 tools.
   If the tools are already installed, skip this step.
3. Open this repository's root folder, containing `CMakeLists.txt`.
4. Run **ESP-IDF: Select Current ESP-IDF Version** and select the installation.
5. Run **ESP-IDF: Set Espressif Device Target** and select **esp32**.
6. Connect the programming base and run **ESP-IDF: Select Port to Use**.
7. Run **ESP-IDF: Select Flash Method** and choose **UART**.
8. Run **ESP-IDF: Build, Flash and Start a Monitor on Your Device**.

On later uploads, repeat the last command. Port and UART settings remain saved
locally unless you change them. **Build Your Project** compiles without uploading.

### Command line

In a terminal with the ESP-IDF environment activated, from the repository root:

```bash
# First-time target setup:
idf.py set-target esp32

idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

Replace `/dev/ttyUSB0` with your adapter's port (for example `/dev/ttyUSB1`,
`/dev/ttyACM0`, or `COM3`). Serial monitoring uses **115200 baud**.
Exit the monitor with **Ctrl+]**.

If upload remains at `Connecting...`, hold **BOOT**, press and release **RST**,
then release **BOOT** when writing starts. Reset again after uploading if needed.
BOOT pulls GPIO0 low; programming mode is selected when the ESP32 resets with
GPIO0 low.

See [Espressif's extension setup guide](https://docs.espressif.com/projects/vscode-esp-idf-extension/en/latest/installation.html)
for installation details.

## Configuration

- **Wi-Fi name, password, channel, client limit, and Wi-Fi subnet:** edit
  [main/bridge_main.c](main/bridge_main.c). Defaults include a public example
  password; set the credentials appropriate for your installation.
- **Ethernet wiring, wired subnet mask, and printed application ports:** use
  **ESP-IDF: SDK Configuration Editor → Lock001 bridge**, or
  `idf.py menuconfig`.
- **Defaults for a fresh checkout:** update [sdkconfig.defaults](sdkconfig.defaults).
  The generated `sdkconfig` is local and takes precedence over these defaults.
  `idf.py save-defconfig` can save the current configuration as defaults;
  review the resulting changes before committing.
- **Ethernet address:** currently set to `10.0.0.1` in
  [main/ethernet_board.c](main/ethernet_board.c).
- **Wi-Fi only:** disable **Enable Ethernet with the configured board wiring**.
  The AP still starts, but the wired server is unreachable.

If Ethernet initialization fails, the firmware logs the error and starts the
Wi-Fi AP without routing. If the cable is disconnected after successful
initialization, the AP stays available; applications may need to reconnect
their TCP/WebSocket sessions when the link returns.

## Troubleshooting and checks

1. Connect Ethernet to the powered server. Look for **Ethernet link UP** and
   **Wi-Fi to Ethernet NAT enabled** in the serial monitor.
2. Join **lock001**. A **no Internet** warning is expected: this network serves
   the private server. Choose to stay connected.
3. Confirm the client received a `192.168.4.x` address and gateway
   `192.168.4.1`.
4. Open **http://10.0.0.2:8021/index.html**. Include `http://` and port `8021`.
5. Verify the application's WebSocket connection to port `9001` and messages
   in both directions. Check server logs to confirm source IP `10.0.0.1`.

If a phone or tablet keeps loading, temporarily disable cellular data and
disconnect any VPN to check for routing conflicts. An iPad in this setup
successfully reached the site after cellular data was disabled.

The website must work without Internet access. Serve required JavaScript,
fonts, styles, and other assets from the private server. Configure browser
WebSocket URLs to use `10.0.0.2` (or the page's hostname), rather than
`localhost`.

For a Linux serial-port `Permission denied` error, check the port's group
with `ls -l /dev/ttyUSB0` using your actual device path. On systems using
`dialout`, an administrator can add your account with
`sudo usermod -aG dialout "$USER"`; log out and back in afterward.

## Limitations and verification

- This is IPv4 routing with NAT. Broadcast discovery, mDNS, and server-initiated
  connections to Wi-Fi clients are not configured.
- Four devices can associate with the AP in the current firmware. Additional
  devices must retry after a slot becomes available. Bandwidth and ESP32
  resources are shared.
- Firmware has compiled successfully with ESP-IDF v6.1.1 and fits the default
  1 MB application partition. Wi-Fi association and website access were
  confirmed on a phone and iPad.
- WebSocket load, maximum-client performance, and extended reliability have
  not been formally validated.

## Repository layout

```text
CMakeLists.txt           ESP-IDF project entry
sdkconfig.defaults       Shared configuration defaults
main/
  CMakeLists.txt         Component dependencies
  Kconfig.projbuild      Project configuration menu
  bridge_main.c          Wi-Fi AP, DHCP, events, and NAT
  ethernet_board.c       Ethernet driver and static address
  ethernet_board.h       Ethernet initialization interface
```

Generated builds, local SDK configuration, and machine-specific editor settings
are excluded by `.gitignore`. The shared VS Code extension recommendation is
included.
