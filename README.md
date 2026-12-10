# अभया · Abhaya SOS

## IoT-Based Women’s Safety and Emergency Alert System

Abhaya SOS is a student-built IoT prototype that lets a user trigger an emergency workflow with one physical button. The system combines an ESP32 controller, GPS location, a local buzzer and LCD, an ESP32-CAM, Wi-Fi, and the WhatsApp Cloud API to send an emergency text alert, a Google Maps location link, and a camera image to a configured contact.

> **Project status:** Prototype / educational project. Do not rely on this system as the only way to request emergency assistance. Internet access, GPS reception, power, API availability, and camera operation can all affect delivery.

## What “Abhaya” means

**अभया (Abhayā)** is a Sanskrit name associated with fearlessness and freedom from fear. It reflects the project’s goal of helping a person quickly communicate that they may need assistance.

## Features

- One-button SOS activation.
- Audible local alert through a buzzer.
- 16×2 I2C LCD status display.
- GPS coordinate acquisition and Google Maps link generation.
- WhatsApp Cloud API text notification.
- ESP32-CAM image capture and WhatsApp image notification.
- Wi-Fi communication between the main ESP32 and the camera board.
- Separate subsystems so the controller, GPS, camera, and messaging path can be tested independently.

## System overview

```text
 NEO-6M GPS ──UART2 (GPIO32/33)──► ┌──────────────────────────────┐
 SOS button ──GPIO23──────────────► │ Main ESP32                  │
 LCD ────────I2C (GPIO21/22) ◄──── │ GPS · button · LCD · buzzer  │
 Buzzer ─────GPIO25───────────────► │ Wi-Fi · text alert control   │
                                   │ 10.133.165.163               │
                                   └──────────────┬───────────────┘
                                                  │
                         HTTPS JSON /messages     │ text + map link
                                                  ▼
                                        ┌────────────────────────┐
                                        │ WhatsApp Cloud API     │
                                        └───────────┬────────────┘
                                                    │
                                                    ▼
                                             Emergency recipient

 Main ESP32 ──HTTP POST /capture + X-Camera-Key──► ┌─────────────────────┐
                                                   │ ESP32-CAM           │
                                                   │ AI Thinker · OV3660 │
                                                   │ 10.133.165.164      │
                                                   └──────────┬──────────┘
                                                              │
                                      HTTPS multipart /media   │ JPEG upload
                                                              ▼
                                                   WhatsApp Cloud API
                                                   media ID + image
```

### Implemented data paths

1. The NEO-6M GPS sends coordinates to the main ESP32 over UART2: GPS TX → GPIO32 and GPS RX → GPIO33.
2. The SOS button on GPIO23 starts the workflow. The main ESP32 drives the LCD over I2C (GPIO21/GPIO22) and the buzzer on GPIO25.
3. The main ESP32 connects to the `ERakshya` Wi-Fi network and sends the text alert, including the Google Maps link, to the WhatsApp Cloud API over HTTPS.
4. The main ESP32 sends an authenticated HTTP `POST /capture` request to the ESP32-CAM at the configured camera URL. The shared `X-Camera-Key` prevents unauthorised local capture requests.
5. The ESP32-CAM captures a JPEG from the OV3660, uploads it to the WhatsApp `/media` endpoint as multipart form data, receives a media ID, and sends the image through the WhatsApp `/messages` endpoint.
6. Both boards use the same Wi-Fi hotspot; they do not require a direct UART connection to each other during normal operation.

### Current firmware network map

| Node | Address / endpoint | Role |
| --- | --- | --- |
| Main ESP32 | `10.133.165.163` in the current sketch | GPS, SOS input, LCD, buzzer, text alert, camera trigger |
| ESP32-CAM | `10.133.165.164` in the current sketch | OV3660 capture, authenticated `/capture` endpoint, image upload |
| WhatsApp Cloud API | `https://graph.facebook.com/v23.0/{PHONE_NUMBER_ID}/messages` | Text and image message requests |
| Camera trigger | `http://CAMERA_IP/capture` | Local HTTP `POST` from the main ESP32 to the camera |

The static IPs above are specific to the supplied hotspot configuration. If the network changes, update both firmware sketches together or replace the static configuration with DHCP and copy the camera’s assigned IP into the main ESP32 configuration.

### Alert sequence

1. The controller initializes the LCD, GPS UART, button, buzzer, and Wi-Fi.
2. A debounced SOS button press starts the alert sequence and activates the buzzer.
3. The controller reads the most recent valid GPS fix and builds a map URL.
4. A WhatsApp text alert is sent through the WhatsApp Cloud API.
5. The controller requests `/capture` from the ESP32-CAM over the local Wi-Fi network using `X-Camera-Key`.
6. The camera captures an OV3660 JPEG, uploads it to `/media`, obtains a media ID, and sends the image through `/messages`.
7. The LCD and buzzer report success or failure, then the system returns to monitoring.

## Hardware

| Subsystem | Component | Purpose |
| --- | --- | --- |
| Controller | ESP32 Dev Module | Main control logic, Wi-Fi, button, LCD, buzzer, and API request |
| Camera | AI Thinker-style ESP32-CAM with OV3660 | Captures the incident image |
| Location | NEO-6M or compatible UART GPS | Provides latitude and longitude |
| Display | 16×2 I2C LCD | Shows connection and alert state |
| Input | Momentary SOS push button | Starts the emergency workflow |
| Local alert | Passive buzzer with suitable driver | Provides audible feedback |
| Network | 2.4 GHz Wi-Fi hotspot/router | Connects the boards and internet service |
| Power | Stable regulated supply / power bank | Powers the boards and camera under load |

## Main ESP32 pin map

The supplied test notes identify GPIO32/GPIO33 as the latest GPS UART assignment. Confirm the constants in the firmware before wiring or flashing.

| Device signal | ESP32 pin | Notes |
| --- | --- | --- |
| GPS TX → ESP32 RX | GPIO32 | UART receive |
| GPS RX ← ESP32 TX | GPIO33 | UART transmit; optional on some GPS modules |
| LCD SDA | GPIO21 | I2C data |
| LCD SCL | GPIO22 | I2C clock |
| SOS button | GPIO23 | Active-low with `INPUT_PULLUP`; other terminal to GND |
| Buzzer driver input | GPIO25 | Use a suitable transistor driver where required |

### Electrical safety

- ESP32 GPIOs are 3.3 V logic and are not 5 V tolerant.
- Check the LCD backpack pull-up voltage. Use a bidirectional level shifter or 3.3 V-compatible pull-ups if required.
- Power the ESP32-CAM from a stable supply capable of handling Wi-Fi and camera-current peaks.
- Do not connect a high-current or 5 V buzzer directly to an ESP32 GPIO.
- Join grounds only where the circuit design requires a shared reference, and disconnect power before changing wiring.

## Software

- Arduino IDE.
- ESP32 Arduino board support package.
- C/C++ firmware for the main ESP32 and ESP32-CAM.
- Serial Monitor at 115200 baud for diagnostics.

### Libraries and facilities

Main controller:

- `WiFi.h`
- `WiFiClientSecure.h`
- `HTTPClient.h`
- `TinyGPS++.h`
- `HardwareSerial.h`
- `LiquidCrystal_I2C.h`
- `ArduinoJson.h`
- `Wire.h`

Camera controller:

- `esp_camera.h`
- `WiFi.h`
- `WebServer.h` or the web-server library used by the firmware
- `HTTPClient.h` / `WiFiClientSecure.h` when the camera uploads media directly

## Configuration

Keep credentials in a local, ignored configuration file. Never commit real Wi-Fi passwords, WhatsApp access tokens, phone-number IDs, camera keys, personal phone numbers, or private GPS data.

Use placeholders similar to these in a local configuration file:

```cpp
const char* WIFI_SSID       = "YOUR_WIFI_SSID";
const char* WIFI_PASSWORD   = "YOUR_WIFI_PASSWORD";
const char* WHATSAPP_TOKEN  = "YOUR_ACCESS_TOKEN";
const char* PHONE_NUMBER_ID = "YOUR_PHONE_NUMBER_ID";
const char* RECIPIENT       = "COUNTRY_CODE_AND_NUMBER";
const char* CAMERA_URL      = "http://CAMERA_IP/capture";
const char* CAMERA_KEY      = "YOUR_PRIVATE_CAMERA_KEY";
```

The WhatsApp Cloud API workflow requires a valid Meta developer application, access token, phone-number ID, and an approved recipient/test setup. Depending on the messaging window and account configuration, approved templates may be required. An HTTP 2xx response means the API accepted a request; it is not by itself proof of final delivery.

## ESP32-CAM programming notes

1. Select the correct AI Thinker ESP32-CAM board profile and actual serial port.
2. Use 3.3 V UART logic, common ground, and a stable 5 V camera supply.
3. Pull `IO0` to GND only while flashing.
4. After upload, remove the `IO0` connection and restart the camera board.
5. Read the camera IP from the Serial Monitor and update the main controller configuration.

## Reported test evidence

The supplied project documentation reports the following end-to-end result:

- SOS button activation worked.
- GPS coordinates were obtained and included as a Google Maps link.
- The WhatsApp text alert was accepted by the Cloud API and received.
- The ESP32-CAM with OV3660 captured a photograph.
- The photograph was received by the configured WhatsApp recipient.

The supplied project-information notes also list camera upload and integrated testing as items requiring confirmation. This README therefore treats the result above as **reported prototype evidence**, not a production reliability claim. Repeat the complete test with a fresh log before publishing a final release.

### Serial Monitor / terminal result

The following is a README-ready summary of the terminal output supplied with the project. Dynamic values are intentionally represented by placeholders.

```text
MAIN ESP32 — STARTUP AND NETWORK
--------------------------------
WIFI CONNECTED!
ESP32 IP: <assigned-main-ESP32-IP>
Gateway: <hotspot-gateway-IP>
Subnet: 255.255.255.0
GPS initialized: GPIO32 / GPIO33
Camera network test successful!

ESP32-CAM — CAMERA INITIALIZATION
---------------------------------
Camera PID: 0x3660
OV3660 sensor confirmed
Camera initialized successfully!
HTTP server started
Camera ready for SOS requests
Camera IP: <assigned-camera-IP>
Capture path: /capture

SOS ALERT — END-TO-END TEST
---------------------------
SOS button pressed
GPS location obtained
WhatsApp text alert received
Camera photo captured and uploaded
WhatsApp photo received

WHATSAPP CLOUD API — RESPONSE CHECK
-----------------------------------
HTTP Status: 200
API response: accepted
Message ID: <message-id-returned-by-API>
```

### WhatsApp evidence screenshot

The screenshot below is the image supplied for this project’s test evidence. It shows emergency messages with map links and camera-image messages. The messages still use the earlier `E-RAKSHYA` label; update the firmware text to `ABHAYA SOS` if the renamed system is being tested.

![WhatsApp emergency alert and camera evidence](assets/abhaya-sos-whatsapp-alert-original.jpeg)

> **Privacy check before publishing:** Review the screenshot and replace or redact the visible test phone number, map coordinates, timestamps, and any personal or location information before making a public GitHub repository. The repository name is now `abhaya-sos`, but the historical screenshot retains the original message label for evidence fidelity.

## Suggested repository layout

```text
abhaya-sos/
├── README.md
├── assets/
│   └── abhaya-sos-whatsapp-alert-original.jpeg
├── firmware/
│   ├── main-esp32/
│   └── esp32-cam/
├── docs/
│   ├── wiring.md
│   └── test-results.md
└── .gitignore
```

## Limitations

- Requires Wi-Fi and internet access.
- GPS may not obtain a fix indoors or under poor sky visibility.
- WhatsApp API acceptance does not guarantee recipient delivery.
- Camera capture, power stability, and local-network reachability must be tested on the actual hardware.
- The prototype does not provide certified emergency dispatch, automatic police notification, cellular SMS, or guaranteed voice calling.
- The current design uses local HTTP for the camera trigger and must be hardened before production use.
- The prototype is not a substitute for emergency services or a certified personal-safety device.

## Future improvements

- Use approved WhatsApp templates and delivery-status webhooks.
- Add retries, offline fallback, and multiple trusted contacts.
- Replace insecure local camera HTTP with authenticated TLS where practical.
- Add protected battery management and a compact enclosure.
- Add automated hardware-in-the-loop tests and fresh serial-log captures.
- Consider optional presence or motion sensing only after privacy, reliability, and false-alarm testing.

## Safety and responsible use

Test only with consenting participants and controlled data. Do not publish credentials, private phone numbers, private coordinates, or identifiable camera images. In a real emergency, contact local emergency services using the appropriate official channel.

## License

No license was specified in the supplied project materials. Add a license that matches the author’s intended reuse terms before publishing the repository.
