
#define ENABLE_USER_AUTH
#define ENABLE_DATABASE

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <FirebaseClient.h>
#include <DHT.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <Preferences.h>
#include <time.h>

// =====================================================
// PAULENE ACTIVITY 7
// DHT11 + PIR + TWO INDEPENDENT LEDS
// FIREBASE REALTIME DATABASE
// =====================================================

// =====================================================
// FIREBASE CONFIGURATION
// =====================================================

#define API_KEY "AIzaSyBNI3pcIJ-KY76QxgVEs-WRBn6yXtMZ3-4"
#define USER_EMAIL "pauleneconsular0987@gmail.com"

// Ilagay rito ang BAGONG Firebase password.
#define USER_PASSWORD "PAULENEJOY0987"

#define DATABASE_URL "https://paulene-15bb9-default-rtdb.europe-west1.firebasedatabase.app"

// =====================================================
// WIFI MANAGER CONFIGURATION
// =====================================================

#define AP_SSID "Paulene_WiFi_"
#define PREFERENCES_NAMESPACE "paulene-wifi"

// =====================================================
// HARDWARE PIN CONFIGURATION
// =====================================================

#define DHT_PIN 4
#define DHT_TYPE DHT11

#define PIR_PIN 27

#define LED1_PIN 25
#define LED2_PIN 26

// =====================================================
// TIMING
// =====================================================

const unsigned long SENSOR_INTERVAL = 10000;
const unsigned long PIR_CHECK_INTERVAL = 50;
const unsigned long PIR_WARMUP_TIME = 30000;

// =====================================================
// FIREBASE OBJECTS
// =====================================================

UserAuth user_auth(API_KEY, USER_EMAIL, USER_PASSWORD);

FirebaseApp app;
RealtimeDatabase Database;

WiFiClientSecure ssl_client;
WiFiClientSecure led1_ssl_client;
WiFiClientSecure led2_ssl_client;

AsyncClientClass aClient(ssl_client);
AsyncClientClass led1Client(led1_ssl_client);
AsyncClientClass led2Client(led2_ssl_client);

// =====================================================
// OTHER OBJECTS
// =====================================================

DHT dht(DHT_PIN, DHT_TYPE);
WebServer server(80);
Preferences preferences;

// =====================================================
// WIFI VARIABLES
// =====================================================

String savedSSID = "";
String savedPassword = "";

bool wifiConnected = false;
bool firebaseInitialized = false;
bool firebaseStreamsStarted = false;
bool provisioningMode = false;
bool timeConfigured = false;

// =====================================================
// SENSOR VARIABLES
// =====================================================

float temperature = 0.0;
float humidity = 0.0;

unsigned long lastSensorRead = 0;
unsigned long lastPIRCheck = 0;
unsigned long pirWarmupStarted = 0;

// =====================================================
// LED CONTROL VARIABLES
// =====================================================

bool manualLED1 = false;
bool manualLED2 = false;

bool actualLED1 = false;
bool actualLED2 = false;

// =====================================================
// PIR VARIABLES
// =====================================================

bool motionDetected = false;
bool pirArmed = false;
bool previousPIRReading = false;

// =====================================================
// FUNCTION DECLARATIONS
// =====================================================

void startAccessPoint();
void connectSavedWiFi();
void loadWiFiCredentials();
void saveWiFiCredentials(String ssid, String password);

void initializeFirebase();
void checkWiFiConnection();
void startFirebaseStreams();

void processFirebaseResult(AsyncResult &aResult);
void processLED1Stream(AsyncResult &aResult);
void processLED2Stream(AsyncResult &aResult);

void readSensor();
void uploadSensorData();

void checkPIRSensor();
void applyLEDOutputs();
void uploadDeviceStatuses();

void setupTime();
String getDateString();
String getTimeString();

void setupWebServer();
void handleSaveWiFi();
void handleRoot();
void handleWiFiPage();
void handleLEDStatus();

void serveFile(String path);
String getContentType(String filename);

// =====================================================
// FIREBASE CALLBACK
// =====================================================

void processFirebaseResult(AsyncResult &aResult) {

    if (aResult.isError()) {
        Serial.printf(
            "[FIREBASE ERROR] %s\n",
            aResult.error().message().c_str()
        );
        return;
    }

    if (aResult.available()) {
        Serial.println("[FIREBASE] Task completed.");
    }
}

// =====================================================
// LED 1 FIREBASE STREAM
// =====================================================

void processLED1Stream(AsyncResult &aResult) {

    if (aResult.isError()) {
        Serial.printf(
            "[LED 1 STREAM ERROR] %s\n",
            aResult.error().message().c_str()
        );
        return;
    }

    if (!aResult.available()) return;

    RealtimeDatabaseResult &stream =
        aResult.to<RealtimeDatabaseResult>();

    if (stream.isStream()) {

        String value = stream.to<String>();
        value.trim();

        if (value == "true") {
            manualLED1 = true;
        } else if (value == "false") {
            manualLED1 = false;
        } else {
            return;
        }

        Serial.printf(
            "[FIREBASE] LED 1 manual command: %s\n",
            manualLED1 ? "ON" : "OFF"
        );

        applyLEDOutputs();
        uploadDeviceStatuses();
    }
}

// =====================================================
// LED 2 FIREBASE STREAM
// =====================================================

void processLED2Stream(AsyncResult &aResult) {

    if (aResult.isError()) {
        Serial.printf(
            "[LED 2 STREAM ERROR] %s\n",
            aResult.error().message().c_str()
        );
        return;
    }

    if (!aResult.available()) return;

    RealtimeDatabaseResult &stream =
        aResult.to<RealtimeDatabaseResult>();

    if (stream.isStream()) {

        String value = stream.to<String>();
        value.trim();

        if (value == "true") {
            manualLED2 = true;
        } else if (value == "false") {
            manualLED2 = false;
        } else {
            return;
        }

        Serial.printf(
            "[FIREBASE] LED 2 manual command: %s\n",
            manualLED2 ? "ON" : "OFF"
        );

        applyLEDOutputs();
        uploadDeviceStatuses();
    }
}

// =====================================================
// LOAD WIFI CREDENTIALS
// =====================================================

void loadWiFiCredentials() {

    preferences.begin(PREFERENCES_NAMESPACE, true);

    savedSSID = preferences.getString("ssid", "");
    savedPassword = preferences.getString("password", "");

    preferences.end();

    Serial.println();
    Serial.println("========== SAVED WIFI ==========");

    if (savedSSID.length() > 0) {
        Serial.print("SSID: ");
        Serial.println(savedSSID);
    } else {
        Serial.println("No saved WiFi credentials.");
    }

    Serial.println("================================");
}

// =====================================================
// SAVE WIFI CREDENTIALS
// =====================================================

void saveWiFiCredentials(String ssid, String password) {

    preferences.begin(PREFERENCES_NAMESPACE, false);

    preferences.putString("ssid", ssid);
    preferences.putString("password", password);

    preferences.end();

    Serial.println("[WIFI] Credentials saved.");
}

// =====================================================
// START OPEN WIFI MANAGER ACCESS POINT
// =====================================================

void startAccessPoint() {

    Serial.println();
    Serial.println("[WIFI] Starting WiFi Manager...");

    provisioningMode = true;
    wifiConnected = false;

    WiFi.disconnect(true);
    delay(500);

    WiFi.mode(WIFI_AP);

    // Open WiFi - walang password.
    WiFi.softAP(AP_SSID);

    delay(500);

    Serial.println("[WIFI] Access Point Started.");
    Serial.println("[WIFI] No password required.");

    Serial.print("[WIFI] AP Name: ");
    Serial.println(AP_SSID);

    Serial.print("[WIFI] WiFi Manager IP: ");
    Serial.println(WiFi.softAPIP());

    Serial.println("[WIFI] Connect to the ESP32 WiFi.");
    Serial.println("[WIFI] Then open http://192.168.4.1");
}

// =====================================================
// CONNECT TO SAVED WIFI
// =====================================================

void connectSavedWiFi() {

    loadWiFiCredentials();

    if (savedSSID.length() == 0) {

        Serial.println("[WIFI] No saved network.");
        startAccessPoint();
        return;
    }

    Serial.println();
    Serial.println("[WIFI] Connecting to saved WiFi...");

    provisioningMode = false;

    WiFi.mode(WIFI_STA);

    WiFi.begin(
        savedSSID.c_str(),
        savedPassword.c_str()
    );

    unsigned long startAttempt = millis();

    while (
        WiFi.status() != WL_CONNECTED &&
        millis() - startAttempt < 20000
    ) {
        delay(500);
        Serial.print(".");
    }

    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {

        wifiConnected = true;

        Serial.println("[WIFI] Connected successfully.");

        Serial.print("[WIFI] Dashboard IP: ");
        Serial.println(WiFi.localIP());

        Serial.println("[WIFI] Open this IP in Chrome:");
        Serial.print("http://");
        Serial.println(WiFi.localIP());

    } else {

        wifiConnected = false;

        Serial.println("[WIFI] Connection failed.");
        Serial.println("[WIFI] Starting WiFi Manager...");

        startAccessPoint();
    }
}

// =====================================================
// CHECK WIFI CONNECTION
// =====================================================

void checkWiFiConnection() {

    if (WiFi.status() == WL_CONNECTED) {

        if (!wifiConnected) {

            wifiConnected = true;

            Serial.println("[WIFI] WiFi connected.");

            Serial.print("[WIFI] Dashboard IP: ");
            Serial.println(WiFi.localIP());

            Serial.print("[WIFI] Open: http://");
            Serial.println(WiFi.localIP());
        }

        if (!timeConfigured) {
            setupTime();
        }

        if (!firebaseInitialized) {
            initializeFirebase();
        }

    } else {

        if (wifiConnected) {

            wifiConnected = false;
            firebaseInitialized = false;
            firebaseStreamsStarted = false;
            timeConfigured = false;

            Serial.println("[WIFI] Connection lost.");
        }
    }
}

// =====================================================
// FIREBASE INITIALIZATION
// =====================================================

void initializeFirebase() {

    if (firebaseInitialized) return;
    if (WiFi.status() != WL_CONNECTED) return;

    Serial.println();
    Serial.println("[FIREBASE] Initializing Firebase...");

    ssl_client.setInsecure();
    led1_ssl_client.setInsecure();
    led2_ssl_client.setInsecure();

    initializeApp(
        aClient,
        app,
        getAuth(user_auth)
    );

    app.getApp<RealtimeDatabase>(Database);

    Database.url(DATABASE_URL);

    firebaseInitialized = true;

    Serial.println("[FIREBASE] Initialization started.");
}

// =====================================================
// START FIREBASE STREAMS
// =====================================================

void startFirebaseStreams() {

    if (firebaseStreamsStarted) return;
    if (!app.ready()) return;

    Serial.println("[FIREBASE] Starting LED control streams...");

    Database.get(
        led1Client,
        "/LED_Control/LED1",
        processLED1Stream,
        true,
        "led1Stream"
    );

    Database.get(
        led2Client,
        "/LED_Control/LED2",
        processLED2Stream,
        true,
        "led2Stream"
    );

    firebaseStreamsStarted = true;

    Serial.println("[FIREBASE] LED streams started.");
}

// =====================================================
// APPLY LED OUTPUTS
// =====================================================

void applyLEDOutputs() {

    // PIR motion has priority over manual LED commands.
    if (motionDetected) {

        actualLED1 = true;
        actualLED2 = true;

    } else {

        // Independent manual LED states.
        actualLED1 = manualLED1;
        actualLED2 = manualLED2;
    }

    // Direct LEDs are ACTIVE HIGH.
    digitalWrite(LED1_PIN, actualLED1 ? HIGH : LOW);
    digitalWrite(LED2_PIN, actualLED2 ? HIGH : LOW);

    Serial.println();
    Serial.println("========== LED STATUS ==========");

    Serial.printf(
        "Manual LED 1: %s\n",
        manualLED1 ? "ON" : "OFF"
    );

    Serial.printf(
        "Manual LED 2: %s\n",
        manualLED2 ? "ON" : "OFF"
    );

    Serial.printf(
        "Motion: %s\n",
        motionDetected ? "DETECTED" : "NONE"
    );

    Serial.printf(
        "Actual LED 1: %s\n",
        actualLED1 ? "ON" : "OFF"
    );

    Serial.printf(
        "Actual LED 2: %s\n",
        actualLED2 ? "ON" : "OFF"
    );

    Serial.println("================================");
}

// =====================================================
// UPLOAD LED AND MOTION STATUS
// =====================================================

void uploadDeviceStatuses() {

    if (!app.ready()) return;

    Database.set<bool>(
        aClient,
        "/LED_Status/LED1",
        actualLED1,
        processFirebaseResult,
        "led1StatusUpload"
    );

    Database.set<bool>(
        aClient,
        "/LED_Status/LED2",
        actualLED2,
        processFirebaseResult,
        "led2StatusUpload"
    );

    Database.set<bool>(
        aClient,
        "/Motion_Status/detected",
        motionDetected,
        processFirebaseResult,
        "motionStatusUpload"
    );
}

// =====================================================
// PIR SENSOR CHECK
// =====================================================

void checkPIRSensor() {

    if (millis() - lastPIRCheck < PIR_CHECK_INTERVAL) {
        return;
    }

    lastPIRCheck = millis();

    bool currentReading = digitalRead(PIR_PIN) == HIGH;

    // Wait for PIR warm-up.
    if (millis() - pirWarmupStarted < PIR_WARMUP_TIME) {
        return;
    }

    // Arm only after PIR output becomes LOW.
    if (!pirArmed) {

        if (!currentReading) {

            pirArmed = true;
            previousPIRReading = false;
            motionDetected = false;

            Serial.println("[PIR] Sensor armed.");

            applyLEDOutputs();
            uploadDeviceStatuses();
        }

        return;
    }

    // Detect PIR state changes.
    if (currentReading != previousPIRReading) {

        previousPIRReading = currentReading;
        motionDetected = currentReading;

        if (motionDetected) {
            Serial.println("[PIR] MOTION DETECTED!");
        } else {
            Serial.println("[PIR] NO MOTION.");
        }

        applyLEDOutputs();
        uploadDeviceStatuses();
    }
}

// =====================================================
// DHT11 SENSOR READING
// =====================================================

void readSensor() {

    if (millis() - lastSensorRead < SENSOR_INTERVAL) {
        return;
    }

    lastSensorRead = millis();

    float newHumidity = dht.readHumidity();
    float newTemperature = dht.readTemperature();

    if (isnan(newHumidity) || isnan(newTemperature)) {

        Serial.println("[DHT11] Failed to read sensor.");
        return;
    }

    temperature = newTemperature;
    humidity = newHumidity;

    Serial.println();
    Serial.println("========== SENSOR READING ==========");

    Serial.print("Temperature: ");
    Serial.print(temperature, 1);
    Serial.println(" C");

    Serial.print("Humidity: ");
    Serial.print(humidity, 1);
    Serial.println(" %");

    Serial.println("====================================");

    uploadSensorData();
}

// =====================================================
// PHILIPPINE DATE
// =====================================================

String getDateString() {

    struct tm timeinfo;

    if (!getLocalTime(&timeinfo)) {
        return "1970-01-01";
    }

    char dateBuffer[11];

    strftime(
        dateBuffer,
        sizeof(dateBuffer),
        "%Y-%m-%d",
        &timeinfo
    );

    return String(dateBuffer);
}

// =====================================================
// PHILIPPINE TIME
// =====================================================

String getTimeString() {

    struct tm timeinfo;

    if (!getLocalTime(&timeinfo)) {
        return "00:00:00";
    }

    char timeBuffer[9];

    strftime(
        timeBuffer,
        sizeof(timeBuffer),
        "%H:%M:%S",
        &timeinfo
    );

    return String(timeBuffer);
}

// =====================================================
// TIME CONFIGURATION
// =====================================================

void setupTime() {

    if (WiFi.status() != WL_CONNECTED) return;

    Serial.println("[TIME] Configuring Philippine time...");

    configTime(
        8 * 3600,
        0,
        "pool.ntp.org",
        "time.nist.gov",
        "time.google.com"
    );

    struct tm timeinfo;

    int attempts = 0;

    while (
        !getLocalTime(&timeinfo) &&
        attempts < 20
    ) {
        delay(500);
        attempts++;
        Serial.print(".");
    }

    Serial.println();

    if (getLocalTime(&timeinfo)) {

        timeConfigured = true;

        Serial.println("[TIME] Time synchronized.");

        Serial.print("[TIME] Date: ");
        Serial.println(getDateString());

        Serial.print("[TIME] Time: ");
        Serial.println(getTimeString());

    } else {

        Serial.println("[TIME] Synchronization failed.");
    }
}

// =====================================================
// UPLOAD SENSOR DATA
// DATABASE:
// ESP32_Data/YYYY-MM-DD/HH:MM:SS/
//   temperature
//   humidity
// =====================================================

void uploadSensorData() {

    if (!app.ready()) {

        Serial.println(
            "[FIREBASE] Not ready for sensor upload."
        );

        return;
    }

    if (!timeConfigured) {

        Serial.println(
            "[FIREBASE] Waiting for time synchronization."
        );

        return;
    }

    String date = getDateString();
    String time = getTimeString();

    String path = "/ESP32_Data/" + date + "/" + time;

    object_t sensorObject;
    JsonWriter writer;

    writer.create(
        sensorObject,
        "temperature",
        temperature
    );

    writer.create(
        sensorObject,
        "humidity",
        humidity
    );

    Serial.print("[FIREBASE] Uploading sensor data: ");
    Serial.println(path);

    Database.set<object_t>(
        aClient,
        path,
        sensorObject,
        processFirebaseResult,
        "sensorUpload"
    );
}

// =====================================================
// CONTENT TYPE
// =====================================================

String getContentType(String filename) {

    if (filename.endsWith(".html")) return "text/html";
    if (filename.endsWith(".css")) return "text/css";
    if (filename.endsWith(".js")) return "application/javascript";
    if (filename.endsWith(".json")) return "application/json";
    if (filename.endsWith(".png")) return "image/png";
    if (filename.endsWith(".jpg")) return "image/jpeg";
    if (filename.endsWith(".ico")) return "image/x-icon";

    return "text/plain";
}

// =====================================================
// SERVE FILE FROM LITTLEFS
// =====================================================

void serveFile(String path) {

    if (path.endsWith("/")) {
        path += "index.html";
    }

    String contentType = getContentType(path);

    if (!LittleFS.exists(path)) {

        server.send(
            404,
            "text/plain",
            "File not found: " + path
        );

        return;
    }

    File file = LittleFS.open(path, "r");

    server.streamFile(file, contentType);

    file.close();
}

// =====================================================
// ROOT PAGE
// WIFI MANAGER OR DASHBOARD
// =====================================================

void handleRoot() {

    if (provisioningMode) {
        serveFile("/wifi.html");
    } else {
        serveFile("/index.html");
    }
}

// =====================================================
// WIFI PAGE
// =====================================================

void handleWiFiPage() {

    if (provisioningMode) {
        serveFile("/wifi.html");
    } else {
        serveFile("/index.html");
    }
}

// =====================================================
// SAVE WIFI SETTINGS
// =====================================================

void handleSaveWiFi() {

    String ssid = server.arg("ssid");
    String password = server.arg("password");

    if (ssid.length() == 0) {

        server.send(
            400,
            "text/plain",
            "WiFi SSID is required."
        );

        return;
    }

    saveWiFiCredentials(ssid, password);

    server.send(
        200,
        "text/html",
        "<html>"
        "<head>"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>"
        "<title>WiFi Saved</title>"
        "</head>"
        "<body style='font-family:Arial;text-align:center;padding:35px;'>"
        "<h2>WiFi Settings Saved!</h2>"
        "<p>The ESP32 will restart and connect to your WiFi network.</p>"
        "<p>After restarting, check the Arduino Serial Monitor at 115200 baud.</p>"
        "<p>Open the new Dashboard IP address shown there in Chrome.</p>"
        "</body>"
        "</html>"
    );

    delay(2000);

    ESP.restart();
}

// =====================================================
// LOCAL LED STATUS PAGE
// =====================================================

void handleLEDStatus() {

    String response = "{";

    response += "\"LED1\":";
    response += actualLED1 ? "true" : "false";

    response += ",\"LED2\":";
    response += actualLED2 ? "true" : "false";

    response += ",\"motion\":";
    response += motionDetected ? "true" : "false";

    response += "}";

    server.send(
        200,
        "application/json",
        response
    );
}

// =====================================================
// WEB SERVER ROUTES
// =====================================================

void setupWebServer() {

    server.on("/", HTTP_GET, handleRoot);

    server.on("/wifi", HTTP_GET, handleWiFiPage);

    server.on("/save", HTTP_POST, handleSaveWiFi);

    server.on("/led-status", HTTP_GET, handleLEDStatus);

    server.onNotFound([]() {

        String path = server.uri();

        serveFile(path);
    });

    server.begin();

    Serial.println("[WEB SERVER] Started.");
}

// =====================================================
// SETUP
// =====================================================

void setup() {

    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("======================================");
    Serial.println(" PAULENE ACTIVITY 7");
    Serial.println(" DHT11 + PIR + TWO LEDS");
    Serial.println("======================================");

    // HARDWARE INITIALIZATION

    pinMode(LED1_PIN, OUTPUT);
    pinMode(LED2_PIN, OUTPUT);
    pinMode(PIR_PIN, INPUT);

    digitalWrite(LED1_PIN, LOW);
    digitalWrite(LED2_PIN, LOW);

    dht.begin();

    // LITTLEFS INITIALIZATION

    if (!LittleFS.begin(true)) {

        Serial.println("[LITTLEFS] Mount failed.");

    } else {

        Serial.println("[LITTLEFS] Mounted successfully.");
    }

    // WIFI INITIALIZATION

    connectSavedWiFi();

    // WEB SERVER

    setupWebServer();

    // TIME AND FIREBASE

    if (WiFi.status() == WL_CONNECTED) {

        setupTime();
        initializeFirebase();

    } else {

        Serial.println(
            "[FIREBASE] Waiting for WiFi connection..."
        );
    }

    // PIR WARM-UP

    pirWarmupStarted = millis();

    Serial.println();
    Serial.println("[PIR] Sensor warming up for 30 seconds...");

    Serial.println();
    Serial.println("========== SYSTEM READY ==========");
    Serial.println("DHT11: GPIO 4");
    Serial.println("PIR: GPIO 27");
    Serial.println("LED 1: GPIO 25");
    Serial.println("LED 2: GPIO 26");

    if (provisioningMode) {
        Serial.println("MODE: WIFI MANAGER");
        Serial.println("OPEN: http://192.168.4.1");
    } else {
        Serial.println("MODE: DASHBOARD");
        Serial.print("OPEN: http://");
        Serial.println(WiFi.localIP());
    }

    Serial.println("==================================");
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

    // Handle Dashboard and WiFi Manager requests.
    server.handleClient();

    // Check WiFi and initialize Firebase when connected.
    checkWiFiConnection();

    // Firebase background processing.
    if (firebaseInitialized) {

        app.loop();

        if (app.ready()) {
            startFirebaseStreams();
        }
    }

    // Read DHT11 sensor.
    readSensor();

    // Check PIR motion sensor.
    checkPIRSensor();

    delay(5);
}
