#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <esp_heap_caps.h>

// =====================================================
//                 WIFI CONFIGURATION
// =====================================================

const char* ssid = "ERakshya";
const char* password = "REPLACE_WITH_NEW_HOTSPOT_PASSWORD";

// Static IP configuration
IPAddress local_IP(10, 133, 165, 164);
IPAddress gateway(10, 133, 165, 84);
IPAddress subnet(255, 255, 255, 0);
IPAddress primaryDNS(10, 133, 165, 84);

// =====================================================
//                 CAMERA SECURITY KEY
// =====================================================

// Must exactly match the NEW camera key in main ESP32.

const char* cameraKey =
    "REPLACE_WITH_NEW_CAMERA_KEY";

// =====================================================
//                WHATSAPP CLOUD API
// =====================================================

const char* whatsappToken =
    "REPLACE_WITH_NEW_WHATSAPP_ACCESS_TOKEN";

const char* phoneNumberID =
    "REPLACE_WITH_PHONE_NUMBER_ID";

const char* recipientNumber =
    "REPLACE_WITH_RECIPIENT_NUMBER_WITH_COUNTRY_CODE";

const char* graphVersion = "v23.0";

// =====================================================
//                    HTTP SERVER
// =====================================================

WebServer server(80);

const char* headerKeys[] = {
    "X-Camera-Key"
};

// =====================================================
//              AI THINKER CAMERA PINS
// =====================================================

#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// =====================================================
//                 CAMERA INITIALIZATION
// =====================================================

bool initializeCamera() {

    camera_config_t config = {};

    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer = LEDC_TIMER_0;

    config.pin_d0 = Y2_GPIO_NUM;
    config.pin_d1 = Y3_GPIO_NUM;
    config.pin_d2 = Y4_GPIO_NUM;
    config.pin_d3 = Y5_GPIO_NUM;
    config.pin_d4 = Y6_GPIO_NUM;
    config.pin_d5 = Y7_GPIO_NUM;
    config.pin_d6 = Y8_GPIO_NUM;
    config.pin_d7 = Y9_GPIO_NUM;

    config.pin_xclk = XCLK_GPIO_NUM;
    config.pin_pclk = PCLK_GPIO_NUM;
    config.pin_vsync = VSYNC_GPIO_NUM;
    config.pin_href = HREF_GPIO_NUM;

    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;

    config.pin_pwdn = PWDN_GPIO_NUM;
    config.pin_reset = RESET_GPIO_NUM;

    config.xclk_freq_hz = 20000000;

    config.pixel_format = PIXFORMAT_JPEG;

    // Use the settings that successfully detected OV3660.
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;

    config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

    if (psramFound()) {

        Serial.println("PSRAM detected");

        config.fb_location = CAMERA_FB_IN_PSRAM;

    } else {

        Serial.println("PSRAM not detected");

        config.fb_location = CAMERA_FB_IN_DRAM;
        config.frame_size = FRAMESIZE_QVGA;
    }

    // Do not add config.jpeg_buffer_size.
    // Your installed driver does not support that field.

    Serial.println("Initializing OV3660 camera...");

    esp_err_t result = esp_camera_init(&config);

    if (result != ESP_OK) {

        Serial.printf(
            "Camera initialization failed: 0x%x\n",
            result
        );

        return false;
    }

    Serial.println("Camera initialized successfully!");

    sensor_t* sensor = esp_camera_sensor_get();

    if (sensor != nullptr) {

        Serial.printf(
            "Camera PID: 0x%04X\n",
            sensor->id.PID
        );

        if (sensor->id.PID == 0x3660) {

            Serial.println("OV3660 sensor confirmed");

            sensor->set_vflip(sensor, 1);
            sensor->set_brightness(sensor, 1);
            sensor->set_saturation(sensor, -2);

        } else {

            Serial.println("Unexpected camera sensor!");
        }
    }

    return true;
}

// =====================================================
//              WHATSAPP MEDIA UPLOAD
// =====================================================

String uploadImageToWhatsApp(camera_fb_t* fb) {

    if (fb == nullptr || fb->len == 0) {

        Serial.println("Invalid camera image");

        return "";
    }

    WiFiClientSecure client;

    // Prototype testing only.
    // This skips HTTPS certificate verification.
    client.setInsecure();

    HTTPClient https;

    String mediaURL =
        String("https://graph.facebook.com/") +
        graphVersion + "/" +
        phoneNumberID + "/media";

    if (!https.begin(client, mediaURL)) {

        Serial.println("Media HTTPS connection failed");

        return "";
    }

    String boundary = "----ERakshyaBoundary987654";

    https.addHeader(
        "Authorization",
        String("Bearer ") + whatsappToken
    );

    https.addHeader(
        "Content-Type",
        String("multipart/form-data; boundary=") + boundary
    );

    // Multipart field: messaging_product
    String part1 =
        "--" + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"messaging_product\"\r\n\r\n"
        "whatsapp\r\n";

    // Multipart field: MIME type
    String part2 =
        "--" + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"type\"\r\n\r\n"
        "image/jpeg\r\n";

    // Multipart field: JPEG image
    String part3 =
        "--" + boundary + "\r\n"
        "Content-Disposition: form-data; name=\"file\"; filename=\"erakshya.jpg\"\r\n"
        "Content-Type: image/jpeg\r\n\r\n";

    String part4 =
        "\r\n--" + boundary + "--\r\n";

    size_t totalLength =
        part1.length() +
        part2.length() +
        part3.length() +
        fb->len +
        part4.length();

    // Allocate image-upload buffer.
    uint8_t* payload = nullptr;

    if (psramFound()) {

        payload = (uint8_t*)heap_caps_malloc(
            totalLength,
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT
        );
    }

    // Fallback to standard heap.
    if (payload == nullptr) {

        payload = (uint8_t*)malloc(totalLength);
    }

    if (payload == nullptr) {

        Serial.println("Image upload memory allocation failed");

        https.end();

        return "";
    }

    size_t position = 0;

    memcpy(
        payload + position,
        part1.c_str(),
        part1.length()
    );

    position += part1.length();

    memcpy(
        payload + position,
        part2.c_str(),
        part2.length()
    );

    position += part2.length();

    memcpy(
        payload + position,
        part3.c_str(),
        part3.length()
    );

    position += part3.length();

    memcpy(
        payload + position,
        fb->buf,
        fb->len
    );

    position += fb->len;

    memcpy(
        payload + position,
        part4.c_str(),
        part4.length()
    );

    Serial.println("Uploading JPEG to WhatsApp...");

    Serial.printf(
        "JPEG size: %u bytes\n",
        (unsigned int)fb->len
    );

    https.setTimeout(45000);

    int httpCode = https.POST(payload, totalLength);

    String response = "";

    if (httpCode > 0) {

        response = https.getString();

        Serial.print("Media API HTTP code: ");
        Serial.println(httpCode);

        Serial.println("Media API response:");
        Serial.println(response);

    } else {

        Serial.println("Media upload connection error:");

        Serial.println(
            https.errorToString(httpCode)
        );
    }

    free(payload);

    https.end();

    if (httpCode < 200 || httpCode >= 300) {

        Serial.println("Media upload rejected");

        return "";
    }

    StaticJsonDocument<512> doc;

    DeserializationError error =
        deserializeJson(doc, response);

    if (error) {

        Serial.println("Media JSON parsing failed");

        return "";
    }

    String mediaID = doc["id"] | "";

    if (mediaID.length() == 0) {

        Serial.println("Media ID not found");

        return "";
    }

    Serial.print("Media ID received: ");
    Serial.println(mediaID);

    return mediaID;
}

// =====================================================
//                SEND WHATSAPP IMAGE
// =====================================================

bool sendWhatsAppImage(const String& mediaID) {

    if (mediaID.length() == 0) {

        Serial.println("Invalid media ID");

        return false;
    }

    WiFiClientSecure client;

    // Prototype testing only.
    client.setInsecure();

    HTTPClient https;

    String messageURL =
        String("https://graph.facebook.com/") +
        graphVersion + "/" +
        phoneNumberID + "/messages";

    if (!https.begin(client, messageURL)) {

        Serial.println("WhatsApp message connection failed");

        return false;
    }

    https.addHeader(
        "Authorization",
        String("Bearer ") + whatsappToken
    );

    https.addHeader(
        "Content-Type",
        "application/json"
    );

    StaticJsonDocument<512> doc;

    doc["messaging_product"] = "whatsapp";
    doc["recipient_type"] = "individual";
    doc["to"] = recipientNumber;
    doc["type"] = "image";

    doc["image"]["id"] = mediaID;

    doc["image"]["caption"] =
        "E-Rakshya SOS Alert - Camera Image";

    String jsonPayload;

    serializeJson(doc, jsonPayload);

    Serial.println("Sending WhatsApp image...");

    https.setTimeout(45000);

    int httpCode = https.POST(jsonPayload);

    String response = https.getString();

    Serial.print("WhatsApp image HTTP code: ");
    Serial.println(httpCode);

    Serial.println("WhatsApp image response:");
    Serial.println(response);

    https.end();

    return (httpCode >= 200 && httpCode < 300);
}

// =====================================================
//              CAPTURE AND SEND IMAGE
// =====================================================

bool captureAndSendImage() {

    Serial.println();
    Serial.println("================================");
    Serial.println("E-RAKSHYA SOS CAMERA ACTIVATED");
    Serial.println("================================");

    if (WiFi.status() != WL_CONNECTED) {

        Serial.println("WiFi disconnected");

        return false;
    }

    Serial.println("Capturing OV3660 image...");

    camera_fb_t* fb = esp_camera_fb_get();

    if (fb == nullptr) {

        Serial.println("Camera capture failed");

        return false;
    }

    Serial.printf(
        "Image captured: %u bytes\n",
        (unsigned int)fb->len
    );

    // First: upload photograph and obtain media ID.
    String mediaID = uploadImageToWhatsApp(fb);

    // Release camera memory.
    esp_camera_fb_return(fb);

    if (mediaID.length() == 0) {

        Serial.println("Media upload failed");

        return false;
    }

    // Second: send the WhatsApp image message.
    bool sent = sendWhatsAppImage(mediaID);

    if (sent) {

        Serial.println("WhatsApp accepted image request");

        return true;
    }

    Serial.println("WhatsApp image sending failed");

    return false;
}

// =====================================================
//              CAMERA HTTP ENDPOINT
// =====================================================

void handleCapture() {

    Serial.println();
    Serial.println("Main ESP32 camera request received");

    String receivedKey =
        server.header("X-Camera-Key");

    if (receivedKey.length() == 0 ||
        receivedKey != String(cameraKey)) {

        Serial.println("Camera key verification failed");

        server.send(
            401,
            "text/plain",
            "Unauthorized"
        );

        return;
    }

    Serial.println("Camera key verified");

    bool success = captureAndSendImage();

    if (success) {

        server.send(
            200,
            "text/plain",
            "IMAGE_MESSAGE_ACCEPTED"
        );

    } else {

        server.send(
            502,
            "text/plain",
            "IMAGE_SENDING_FAILED"
        );
    }
}

// =====================================================
//                WIFI CONNECTION
// =====================================================

bool connectWiFi() {

    WiFi.mode(WIFI_STA);

    WiFi.setSleep(false);

    if (!WiFi.config(
            local_IP,
            gateway,
            subnet,
            primaryDNS
        )) {

        Serial.println("Static IP configuration failed");
    }

    WiFi.begin(ssid, password);

    Serial.print("Connecting to ERakshya hotspot");

    unsigned long startTime = millis();

    while (WiFi.status() != WL_CONNECTED) {

        delay(500);

        Serial.print(".");

        if (millis() - startTime > 30000) {

            Serial.println();
            Serial.println("WiFi connection timeout");

            return false;
        }
    }

    Serial.println();
    Serial.println("WiFi connected!");

    Serial.print("ESP32-CAM IP: ");
    Serial.println(WiFi.localIP());

    Serial.print("Gateway: ");
    Serial.println(WiFi.gatewayIP());

    Serial.print("Subnet: ");
    Serial.println(WiFi.subnetMask());

    return true;
}

// =====================================================
//                       SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("================================");
    Serial.println("       E-RAKSHYA ESP32-CAM");
    Serial.println("       OV3660 WHATSAPP SYSTEM");
    Serial.println("================================");

    // Initialize OV3660.
    if (!initializeCamera()) {

        Serial.println("Camera initialization failed");

        delay(5000);

        ESP.restart();
    }

    // Connect WiFi.
    if (!connectWiFi()) {

        Serial.println("WiFi connection failed");

        delay(5000);

        ESP.restart();
    }

    // Enable custom HTTP header reading.
    server.collectHeaders(headerKeys, 1);

    // Authenticated camera endpoint.
    server.on(
        "/capture",
        HTTP_POST,
        handleCapture
    );

    // Server status endpoint.
    server.on("/", HTTP_GET, []() {

        server.send(
            200,
            "text/plain",
            "E-Rakshya OV3660 Camera Ready"
        );
    });

    server.begin();

    Serial.println();
    Serial.println("================================");
    Serial.println("HTTP server started");
    Serial.println("Camera ready for SOS requests");
    Serial.println("Camera IP: 10.133.165.164");
    Serial.println("Capture path: /capture");
    Serial.println("================================");
}

// =====================================================
//                        LOOP
// =====================================================

void loop() {

    server.handleClient();

}