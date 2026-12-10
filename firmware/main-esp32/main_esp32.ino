#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <Wire.h>

// =================================================
//                 PIN CONFIGURATION
// =================================================

#define SOS_BUTTON 23
#define BUZZER     25

// UPDATED GPS PINS
// GPS TX -> GPIO32
// GPS RX -> GPIO33

#define GPS_RX 32
#define GPS_TX 33

// LCD PINS
#define LCD_SDA 21
#define LCD_SCL 22

// =================================================
//              WIFI CONFIGURATION
// =================================================

const char* ssid = "abhya-sos";

// Use your newly changed hotspot password.
const char* password = "REPLACE_WITH_NEW_HOTSPOT_PASSWORD";

// Static IP configuration
IPAddress local_IP(10, 133, 165, 163);
IPAddress gateway(10, 133, 165, 84);
IPAddress subnet(255, 255, 255, 0);
IPAddress primaryDNS(10, 133, 165, 84);

// =================================================
//             WHATSAPP CONFIGURATION
// =================================================

// Use a newly generated WhatsApp Cloud API token.
const char* accessToken =
    "REPLACE_WITH_NEW_WHATSAPP_ACCESS_TOKEN";

const char* phoneNumberID =
    "YOUR_PHONE_NUMBER_ID";

const char* recipientNumber =
    "YOUR_RECIPIENT_NUMBER_WITH_COUNTRY_CODE";

// =================================================
//              ESP32-CAM CONFIGURATION
// =================================================

const char* cameraURL =
    "http://10.133.165.164/capture";

// Must match the NEW camera key in ESP32-CAM.
const char* cameraKey =
    "REPLACE_WITH_NEW_CAMERA_KEY";

// =================================================
//                    OBJECTS
// =================================================

TinyGPSPlus gps;

HardwareSerial gpsSerial(2);

LiquidCrystal_I2C lcd(0x27, 16, 2);

// =================================================
//                   VARIABLES
// =================================================

bool lastRawButtonState = HIGH;
bool stableButtonState = HIGH;

unsigned long lastDebounceTime = 0;

const unsigned long debounceDelay = 50;

// =================================================
//                    LCD FUNCTION
// =================================================

void showLCD(String line1, String line2) {

    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print(line1.substring(0, 16));

    lcd.setCursor(0, 1);
    lcd.print(line2.substring(0, 16));
}

// =================================================
//                    GPS FUNCTION
// =================================================

void readGPS() {

    while (gpsSerial.available() > 0) {

        gps.encode(gpsSerial.read());
    }
}

String getGPSLocation() {

    unsigned long startTime = millis();

    showLCD("Getting GPS...", "Please wait");

    Serial.println("Searching for GPS location...");

    while (millis() - startTime < 15000) {

        readGPS();

        if (gps.location.isValid() &&
            gps.location.age() < 5000) {

            String latitude =
                String(gps.location.lat(), 6);

            String longitude =
                String(gps.location.lng(), 6);

            String mapLink =
                "https://www.google.com/maps?q=" +
                latitude + "," + longitude;

            Serial.println("GPS LOCATION:");
            Serial.println(mapLink);

            return mapLink;
        }

        delay(10);
    }

    Serial.println("GPS location unavailable");

    return "GPS location unavailable";
}

// =================================================
//                  WIFI FUNCTION
// =================================================

void connectWiFi() {

    if (WiFi.status() == WL_CONNECTED) {
        return;
    }

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);

    // Configure static IP BEFORE WiFi.begin()
    if (!WiFi.config(
            local_IP,
            gateway,
            subnet,
            primaryDNS
        )) {

        Serial.println("Static IP configuration failed!");
    }

    WiFi.begin(ssid, password);

    showLCD("Connecting WiFi", "Please wait");

    Serial.println("Connecting to WiFi...");

    unsigned long startTime = millis();

    while (WiFi.status() != WL_CONNECTED &&
           millis() - startTime < 20000) {

        readGPS();

        Serial.print(".");
        delay(500);
    }

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println("\nWiFi Connected!");

        Serial.print("Main ESP32 IP: ");
        Serial.println(WiFi.localIP());

        Serial.print("Gateway IP: ");
        Serial.println(WiFi.gatewayIP());

        Serial.print("Subnet Mask: ");
        Serial.println(WiFi.subnetMask());

        Serial.print("DNS IP: ");
        Serial.println(WiFi.dnsIP());

        showLCD(
            "WiFi Connected",
            WiFi.localIP().toString()
        );

    } else {

        Serial.println("\nWiFi Connection Failed!");

        showLCD("WiFi Failed", "Check Hotspot");
    }
}

// =================================================
//                WHATSAPP FUNCTION
// =================================================

bool sendWhatsApp(String message) {

    if (WiFi.status() != WL_CONNECTED) {

        Serial.println("WiFi not connected!");
        return false;
    }

    WiFiClientSecure client;

    // Prototype testing only.
    // This skips HTTPS certificate verification.
    client.setInsecure();

    HTTPClient https;

    String url =
        "https://graph.facebook.com/v23.0/" +
        String(phoneNumberID) + "/messages";

    if (!https.begin(client, url)) {

        Serial.println("WhatsApp connection failed!");
        return false;
    }

    https.addHeader(
        "Authorization",
        "Bearer " + String(accessToken)
    );

    https.addHeader(
        "Content-Type",
        "application/json"
    );

    JsonDocument doc;

    doc["messaging_product"] = "whatsapp";
    doc["to"] = recipientNumber;
    doc["type"] = "text";
    doc["text"]["body"] = message;

    String requestBody;

    serializeJson(doc, requestBody);

    Serial.println("Sending WhatsApp emergency alert...");

    https.setTimeout(30000);

    int httpCode = https.POST(requestBody);

    Serial.print("WhatsApp HTTP Code: ");
    Serial.println(httpCode);

    String response = https.getString();

    Serial.println("WhatsApp API Response:");
    Serial.println(response);

    https.end();

    return (httpCode >= 200 && httpCode < 300);
}

// =================================================
//                  CAMERA FUNCTION
// =================================================

bool triggerCamera() {

    if (WiFi.status() != WL_CONNECTED) {

        Serial.println("WiFi not connected!");
        return false;
    }

    HTTPClient http;

    WiFiClient cameraClient;

    // Allow time for camera capture and upload.
    http.setTimeout(60000);

    if (!http.begin(cameraClient, cameraURL)) {

        Serial.println("Camera connection failed!");
        return false;
    }

    http.addHeader(
        "X-Camera-Key",
        cameraKey
    );

    Serial.println("Sending camera request...");

    int httpCode = http.POST("");

    Serial.print("Camera HTTP Code: ");
    Serial.println(httpCode);

    String response = http.getString();

    Serial.println("Camera Response:");
    Serial.println(response);

    http.end();

    return (httpCode == 200);
}

// =================================================
//                  BUZZER FUNCTION
// =================================================

// For an active buzzer module.

void buzzerOn() {

    digitalWrite(BUZZER, HIGH);
}

void buzzerOff() {

    digitalWrite(BUZZER, LOW);
}

// =================================================
//                    SOS FUNCTION
// =================================================

void sendSOS() {

    Serial.println();
    Serial.println("================================");
    Serial.println("SOS ACTIVATED!");
    Serial.println("E-RAKSHYA EMERGENCY SYSTEM");
    Serial.println("================================");

    showLCD("SOS ACTIVATED!", "Sending Alert");

    buzzerOn();

    // STEP 1: GET GPS LOCATION

    Serial.println("STEP 1: Getting GPS location");

    String location = getGPSLocation();

    // STEP 2: PREPARE WHATSAPP MESSAGE

    String message =
        "E-RAKSHYA EMERGENCY ALERT!\n"
        "An SOS alert has been activated.\n"
        "Current Location: " + location;

    Serial.println("STEP 2: Sending WhatsApp alert");

    showLCD("Sending WhatsApp", "Please wait");

    // STEP 3: SEND WHATSAPP TEXT

    bool messageSent = sendWhatsApp(message);

    // STEP 4: REQUEST ESP32-CAM

    Serial.println("STEP 3: Requesting ESP32-CAM");

    showLCD("Camera Request", "Please wait");

    bool cameraSuccess = triggerCamera();

    // STEP 5: PRINT RESULTS

    Serial.println();
    Serial.println("========== SOS RESULT ==========");

    Serial.print("WhatsApp API accepted: ");
    Serial.println(messageSent ? "YES" : "NO");

    Serial.print("Camera request successful: ");
    Serial.println(cameraSuccess ? "YES" : "NO");

    buzzerOff();

    // STEP 6: LCD RESULT

    if (messageSent && cameraSuccess) {

        showLCD("Alert API Sent", "Photo Requested");

    } else if (messageSent) {

        showLCD("Alert API Sent", "Camera Failed");

    } else if (cameraSuccess) {

        showLCD("Message Failed", "Photo Requested");

    } else {

        showLCD("SOS Failed", "Check Connection");
    }

    delay(3000);

    showLCD("E-RAKSHYA", "System Ready");

    Serial.println("System ready for next SOS");
}

// =================================================
//                       SETUP
// =================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("================================");
    Serial.println("       E-RAKSHYA SYSTEM");
    Serial.println("================================");

    // GPS INITIALIZATION

    gpsSerial.begin(
        9600,
        SERIAL_8N1,
        GPS_RX,
        GPS_TX
    );

    Serial.println("GPS initialized on GPIO32 and GPIO33");

    // SOS BUTTON

    pinMode(SOS_BUTTON, INPUT_PULLUP);

    // Initialize stable button readings
    lastRawButtonState = digitalRead(SOS_BUTTON);
    stableButtonState = lastRawButtonState;

    // BUZZER

    pinMode(BUZZER, OUTPUT);

    buzzerOff();

    // LCD INITIALIZATION

    Wire.begin(LCD_SDA, LCD_SCL);

    lcd.init();
    lcd.backlight();

    showLCD("E-RAKSHYA", "Starting...");

    Serial.println("LCD initialized");
    Serial.println("SOS button initialized");
    Serial.println("Buzzer initialized");

    delay(1500);

    // CONNECT WIFI

    connectWiFi();

    delay(2000);

    if (WiFi.status() == WL_CONNECTED) {

        showLCD("E-RAKSHYA", "System Ready");

        Serial.println();
        Serial.println("E-RAKSHYA SYSTEM READY");

    } else {

        showLCD("WiFi Failed", "Check Hotspot");
    }
}

// =================================================
//                        LOOP
// =================================================

void loop() {

    // CONTINUOUS GPS READING

    readGPS();

    // READ SOS BUTTON

    bool reading = digitalRead(SOS_BUTTON);

    // DETECT RAW BUTTON CHANGE

    if (reading != lastRawButtonState) {

        lastRawButtonState = reading;

        lastDebounceTime = millis();
    }

    // CHECK STABLE BUTTON STATE

    if (millis() - lastDebounceTime >= debounceDelay) {

        if (reading != stableButtonState) {

            stableButtonState = reading;

            // TRIGGER ONCE WHEN BUTTON IS PRESSED

            if (stableButtonState == LOW) {

                Serial.println();
                Serial.println("SOS BUTTON PRESSED!");

                sendSOS();
            }

            if (stableButtonState == HIGH) {

                Serial.println("SOS BUTTON RELEASED");
            }
        }
    }

    // WIFI RECONNECTION

    if (WiFi.status() != WL_CONNECTED) {

        Serial.println("WiFi disconnected!");

        connectWiFi();
    }

    delay(10);
}
