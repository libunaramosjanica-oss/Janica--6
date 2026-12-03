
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
// JANICA LIBUNA ESP32
// FIREBASE + DHT11 + 2 RELAYS + WIFI MANAGER
// =====================================================

// ---------------- FIREBASE CONFIG ----------------

#define API_KEY "AIzaSyAazHXV6k9HxJBV8GfHVCIDnDkaIVTytKE"

#define USER_EMAIL "libunaramosjanica@gmail.com"
#define USER_PASSWORD "0987654321jk"

#define DATABASE_URL "https://jancal-fdf43-default-rtdb.firebaseio.com"

// ---------------- HARDWARE PINS ----------------

#define DHT_PIN 4
#define DHT_TYPE DHT11

#define RELAY1_PIN 26
#define RELAY2_PIN 27

// Active LOW relay module
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// ---------------- INTERVALS ----------------

const unsigned long SENSOR_INTERVAL = 10000;
const unsigned long WIFI_RETRY_INTERVAL = 15000;

// ---------------- WIFI MANAGER ----------------

// Open AP - NO PASSWORD
const char* AP_SSID = "Janica_WiFi_Manager";

WebServer server(80);
Preferences preferences;

String savedSSID = "";
String savedPassword = "";

unsigned long lastWiFiAttempt = 0;
unsigned long lastSensorUpload = 0;

bool firebaseInitialized = false;
bool relayStreamStarted = false;

// ---------------- SENSOR ----------------

DHT dht(DHT_PIN, DHT_TYPE);

float temperature = 0;
float humidity = 0;

// ---------------- RELAY STATES ----------------

bool relay1State = false;
bool relay2State = false;

// ---------------- FIREBASE CLIENTS ----------------

WiFiClientSecure ssl_client;
WiFiClientSecure stream_ssl_client;

using AsyncClient = AsyncClientClass;

AsyncClient aClient(ssl_client);
AsyncClient streamClient(stream_ssl_client);

UserAuth user_auth(
  API_KEY,
  USER_EMAIL,
  USER_PASSWORD
);

FirebaseApp app;
RealtimeDatabase Database;

// =====================================================
// FUNCTION DECLARATIONS
// =====================================================

void processData(AsyncResult &aResult);
void processRelayStream(AsyncResult &aResult);

void loadWiFiCredentials();
void saveWiFiCredentials(String ssid, String password);

void startWiFiAccessPoint();
void connectToSavedWiFi();

void setupWiFiManager();
void handleWiFiManager();
void maintainWiFi();

void setupFirebase();
void startRelayStream();

void setRelay1(bool state);
void setRelay2(bool state);

void uploadSensorData();

String getDateString();
String getTimeString();

String getContentType(String filename);

// =====================================================
// LOAD WIFI CREDENTIALS
// =====================================================

void loadWiFiCredentials() {

  preferences.begin("janica-wifi", true);

  savedSSID = preferences.getString("ssid", "");
  savedPassword = preferences.getString("password", "");

  preferences.end();

  Serial.println();
  Serial.println("========== SAVED WIFI ==========");

  if (savedSSID.length() > 0) {
    Serial.print("WiFi Name: ");
    Serial.println(savedSSID);
  } else {
    Serial.println("No saved WiFi.");
  }

  Serial.println("================================");
}

// =====================================================
// SAVE WIFI CREDENTIALS
// =====================================================

void saveWiFiCredentials(String ssid, String password) {

  preferences.begin("janica-wifi", false);

  preferences.putString("ssid", ssid);
  preferences.putString("password", password);

  preferences.end();

  savedSSID = ssid;
  savedPassword = password;

  Serial.println("WiFi credentials saved.");
}

// =====================================================
// START OPEN WIFI ACCESS POINT
// =====================================================

void startWiFiAccessPoint() {

  WiFi.mode(WIFI_AP_STA);

  // Open Access Point - NO PASSWORD
  bool result = WiFi.softAP(AP_SSID);

  if (result) {

    Serial.println();
    Serial.println("========== JANICA WIFI MANAGER ==========");

    Serial.print("WiFi Name: ");
    Serial.println(AP_SSID);

    Serial.println("Password: NONE");

    Serial.print("WiFi Manager IP: http://");
    Serial.println(WiFi.softAPIP());

    Serial.println("=========================================");

  } else {

    Serial.println("Failed to start WiFi Access Point.");

  }
}

// =====================================================
// CONNECT TO SAVED HOME WIFI
// =====================================================

void connectToSavedWiFi() {

  if (savedSSID.length() == 0) {

    Serial.println("No saved WiFi credentials.");
    Serial.println("Connect to Janica_WiFi_Manager to configure WiFi.");

    return;
  }

  Serial.println();
  Serial.print("Connecting to home WiFi: ");
  Serial.println(savedSSID);

  WiFi.begin(
    savedSSID.c_str(),
    savedPassword.c_str()
  );

  unsigned long startTime = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startTime < 15000
  ) {

    Serial.print(".");
    delay(500);

  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println();
    Serial.println("========== HOME WIFI CONNECTED ==========");

    Serial.print("WiFi Name: ");
    Serial.println(WiFi.SSID());

    Serial.print("Dashboard IP: http://");
    Serial.println(WiFi.localIP());

    Serial.println("=========================================");

  } else {

    Serial.println("Home WiFi connection failed.");
    Serial.println("Use Janica_WiFi_Manager to configure WiFi.");

  }
}

// =====================================================
// DETERMINE FILE CONTENT TYPE
// =====================================================

String getContentType(String filename) {

  if (filename.endsWith(".html")) {
    return "text/html";
  }

  if (filename.endsWith(".css")) {
    return "text/css";
  }

  if (filename.endsWith(".js")) {
    return "application/javascript";
  }

  if (filename.endsWith(".json")) {
    return "application/json";
  }

  if (filename.endsWith(".png")) {
    return "image/png";
  }

  if (filename.endsWith(".jpg") || filename.endsWith(".jpeg")) {
    return "image/jpeg";
  }

  if (filename.endsWith(".svg")) {
    return "image/svg+xml";
  }

  if (filename.endsWith(".ico")) {
    return "image/x-icon";
  }

  return "text/plain";
}

// =====================================================
// WIFI MANAGER + DASHBOARD WEB SERVER
// =====================================================

void setupWiFiManager() {

  // ---------------------------------------------------
  // ROOT PAGE
  // AP CLIENT      = wifi.html
  // HOME WIFI CLIENT = index.html
  // ---------------------------------------------------

  server.on("/", HTTP_GET, []() {

    IPAddress remoteIP = server.client().remoteIP();
    IPAddress apIP = WiFi.softAPIP();

    bool fromAccessPoint =
      remoteIP[0] == apIP[0] &&
      remoteIP[1] == apIP[1] &&
      remoteIP[2] == apIP[2];

    String pagePath;

    if (fromAccessPoint) {

      pagePath = "/wifi.html";

      Serial.println("[WEB] WiFi Manager opened.");

    } else {

      pagePath = "/index.html";

      Serial.println("[WEB] Janica Dashboard opened.");

    }

    if (!LittleFS.exists(pagePath)) {

      server.send(
        404,
        "text/plain",
        pagePath + " not found. Please upload LittleFS files."
      );

      return;
    }

    File file = LittleFS.open(pagePath, "r");

    if (!file) {

      server.send(500, "text/plain", "Unable to open webpage.");

      return;
    }

    server.streamFile(file, "text/html");

    file.close();

  });

  // ---------------------------------------------------
  // SAVE HOME WIFI SETTINGS
  // ---------------------------------------------------

  server.on("/save-wifi", HTTP_POST, []() {

    String newSSID = server.arg("ssid");
    String newPassword = server.arg("password");

    newSSID.trim();

    if (newSSID.length() == 0) {

      server.send(
        400,
        "text/plain",
        "WiFi name is required."
      );

      return;
    }

    saveWiFiCredentials(newSSID, newPassword);

    server.send(
      200,
      "text/html",
      "<!DOCTYPE html>"
      "<html>"
      "<head>"
      "<meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>Janica WiFi Setup</title>"
      "</head>"
      "<body style='font-family:Arial;text-align:center;"
      "padding:40px;background:#f4f0ec;color:#344773'>"
      "<h2>WiFi Settings Saved!</h2>"
      "<p>Your ESP32 is restarting.</p>"
      "<p>Reconnect your device to your home WiFi.</p>"
      "<p>Check the Arduino Serial Monitor for the new ESP32 IP address.</p>"
      "</body>"
      "</html>"
    );

    delay(2000);

    ESP.restart();

  });

  // ---------------------------------------------------
  // OPEN WIFI MANAGER FROM DASHBOARD
  // ---------------------------------------------------

  server.on("/change-wifi", HTTP_GET, []() {

    if (!LittleFS.exists("/wifi.html")) {

      server.send(
        404,
        "text/plain",
        "wifi.html not found."
      );

      return;
    }

    File file = LittleFS.open("/wifi.html", "r");

    server.streamFile(file, "text/html");

    file.close();

  });

  // ---------------------------------------------------
  // SERVE CSS, JAVASCRIPT AND OTHER FILES
  // ---------------------------------------------------

  server.onNotFound([]() {

    String path = server.uri();

    if (path == "/favicon.ico") {

      server.send(204, "text/plain", "");

      return;
    }

    if (!LittleFS.exists(path)) {

      server.send(
        404,
        "text/plain",
        "File not found: " + path
      );

      return;
    }

    File file = LittleFS.open(path, "r");

    if (!file) {

      server.send(
        500,
        "text/plain",
        "Unable to open file."
      );

      return;
    }

    server.streamFile(file, getContentType(path));

    file.close();

  });

  server.begin();

  Serial.println("Janica Web Server started.");

}

// =====================================================
// HANDLE WEB SERVER
// =====================================================

void handleWiFiManager() {

  server.handleClient();

}

// =====================================================
// MAINTAIN HOME WIFI CONNECTION
// =====================================================

void maintainWiFi() {

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  if (savedSSID.length() == 0) {
    return;
  }

  if (millis() - lastWiFiAttempt >= WIFI_RETRY_INTERVAL) {

    lastWiFiAttempt = millis();

    Serial.println("Home WiFi disconnected. Reconnecting...");

    WiFi.begin(
      savedSSID.c_str(),
      savedPassword.c_str()
    );

  }

}

// =====================================================
// FIREBASE INITIALIZATION
// =====================================================

void setupFirebase() {

  if (firebaseInitialized) {
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  Serial.println();
  Serial.println("Initializing Firebase...");

  ssl_client.setInsecure();
  stream_ssl_client.setInsecure();

  initializeApp(
    aClient,
    app,
    getAuth(user_auth),
    processData,
    "authTask"
  );

  app.getApp<RealtimeDatabase>(Database);

  Database.url(DATABASE_URL);

  firebaseInitialized = true;

  Serial.println("Firebase initialization submitted.");

}

// =====================================================
// START FIREBASE RELAY STREAM
// =====================================================

void startRelayStream() {

  if (relayStreamStarted || !app.ready()) {
    return;
  }

  Serial.println("Starting Relay_Control stream...");

  streamClient.setSSEFilters(
    "get,put,patch,keep-alive,cancel,auth_revoked"
  );

  Database.get(
    streamClient,
    "/Relay_Control",
    processRelayStream,
    true,
    "relayControlStream"
  );

  relayStreamStarted = true;

  Serial.println("Relay stream started.");

}

// =====================================================
// GENERAL FIREBASE CALLBACK
// =====================================================

void processData(AsyncResult &aResult) {

  if (!aResult.isResult()) {
    return;
  }

  if (aResult.isEvent()) {

    Serial.printf(
      "[FIREBASE EVENT] %s: %s\n",
      aResult.uid().c_str(),
      aResult.eventLog().message().c_str()
    );

  }

  if (aResult.isDebug()) {

    Serial.printf(
      "[FIREBASE DEBUG] %s\n",
      aResult.debug().c_str()
    );

  }

  if (aResult.isError()) {

    Serial.printf(
      "[FIREBASE ERROR] %s: %s\n",
      aResult.uid().c_str(),
      aResult.error().message().c_str()
    );

  }

}

// =====================================================
// FIREBASE RELAY STREAM CALLBACK
// =====================================================

void processRelayStream(AsyncResult &aResult) {

  if (!aResult.isResult()) {
    return;
  }

  if (aResult.isError()) {

    Serial.print("[RELAY STREAM ERROR] ");
    Serial.println(aResult.error().message());

    return;
  }

  if (!aResult.available()) {
    return;
  }

  RealtimeDatabaseResult &stream =
    aResult.to<RealtimeDatabaseResult>();

  if (!stream.isStream()) {
    return;
  }

  String dataPath = stream.dataPath();
  String rawValue = stream.to<String>();

  dataPath.trim();
  rawValue.trim();

  Serial.println();
  Serial.println("========== RELAY STREAM ==========");

  Serial.print("Event: ");
  Serial.println(stream.event());

  Serial.print("Path: ");
  Serial.println(dataPath);

  Serial.print("Value: ");
  Serial.println(rawValue);

  Serial.println("==================================");

  // Ignore parent object, null and non-boolean values.

  if (rawValue != "true" && rawValue != "false") {
    return;
  }

  // RELAY 1

  if (dataPath == "/LED1") {

    setRelay1(rawValue == "true");

  }

  // RELAY 2

  else if (dataPath == "/LED2") {

    setRelay2(rawValue == "true");

  }

}

// =====================================================
// RELAY 1
// =====================================================

void setRelay1(bool state) {

  relay1State = state;

  digitalWrite(
    RELAY1_PIN,
    state ? RELAY_ON : RELAY_OFF
  );

  Serial.print("[RELAY 1] ");

  Serial.println(state ? "ON" : "OFF");

  if (app.ready()) {

    Database.set<bool>(
      aClient,
      "/Relay_Status/LED1",
      state,
      processData,
      "relay1Status"
    );

  }

}

// =====================================================
// RELAY 2
// =====================================================

void setRelay2(bool state) {

  relay2State = state;

  digitalWrite(
    RELAY2_PIN,
    state ? RELAY_ON : RELAY_OFF
  );

  Serial.print("[RELAY 2] ");

  Serial.println(state ? "ON" : "OFF");

  if (app.ready()) {

    Database.set<bool>(
      aClient,
      "/Relay_Status/LED2",
      state,
      processData,
      "relay2Status"
    );

  }

}

// =====================================================
// GET PHILIPPINE DATE
// =====================================================

String getDateString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 1000)) {
    return "";
  }

  char buffer[12];

  strftime(
    buffer,
    sizeof(buffer),
    "%Y-%m-%d",
    &timeinfo
  );

  return String(buffer);

}

// =====================================================
// GET PHILIPPINE TIME
// =====================================================

String getTimeString() {

  struct tm timeinfo;

  if (!getLocalTime(&timeinfo, 1000)) {
    return "";
  }

  char buffer[12];

  strftime(
    buffer,
    sizeof(buffer),
    "%H:%M:%S",
    &timeinfo
  );

  return String(buffer);

}

// =====================================================
// UPLOAD DHT11 DATA TO FIREBASE
// =====================================================

void uploadSensorData() {

  if (!app.ready()) {
    return;
  }

  float newHumidity = dht.readHumidity();
  float newTemperature = dht.readTemperature();

  if (isnan(newHumidity) || isnan(newTemperature)) {

    Serial.println("[DHT11 ERROR] Sensor reading failed.");

    return;
  }

  humidity = newHumidity;
  temperature = newTemperature;

  String date = getDateString();
  String time = getTimeString();

  if (date.length() == 0 || time.length() == 0) {

    Serial.println("Waiting for Philippine time synchronization.");

    return;
  }

  String firebasePath =
    "/ESP32_Data/" + date + "/" + time;

  JsonWriter writer;

  object_t json;
  object_t tempObject;
  object_t humidityObject;

  writer.create(
    tempObject,
    "temperature",
    temperature
  );

  writer.create(
    humidityObject,
    "humidity",
    humidity
  );

  writer.join(
    json,
    2,
    tempObject,
    humidityObject
  );

  Serial.println();
  Serial.println("========== SENSOR DATA ==========");

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  Serial.print("Firebase path: ");
  Serial.println(firebasePath);

  Database.set<object_t>(
    aClient,
    firebasePath,
    json,
    processData,
    "sensorUpload"
  );

  Serial.println("Sensor upload request submitted.");

  Serial.println("=================================");

}

// =====================================================
// SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("======================================");
  Serial.println(" JANICA ESP32 FIREBASE MONITORING");
  Serial.println(" DHT11 + TWO RELAYS + WIFI MANAGER");
  Serial.println("======================================");

  // ---------------- RELAYS ----------------

  pinMode(RELAY1_PIN, OUTPUT);
  pinMode(RELAY2_PIN, OUTPUT);

  // Both relays initially OFF

  digitalWrite(RELAY1_PIN, RELAY_OFF);
  digitalWrite(RELAY2_PIN, RELAY_OFF);

  // ---------------- DHT11 ----------------

  dht.begin();

  Serial.println("DHT11 initialized.");

  // ---------------- LITTLEFS ----------------

  if (!LittleFS.begin(true)) {

    Serial.println("LittleFS initialization failed!");

  } else {

    Serial.println("LittleFS initialized.");

  }

  // ---------------- WIFI ----------------

  loadWiFiCredentials();

  // Start open ESP32 WiFi first

  startWiFiAccessPoint();

  // Start web server

  setupWiFiManager();

  // Connect to saved home WiFi, if available

  connectToSavedWiFi();

  // ---------------- TIME ----------------

  if (WiFi.status() == WL_CONNECTED) {

    configTime(
      8 * 3600,
      0,
      "pool.ntp.org",
      "time.google.com",
      "time.nist.gov"
    );

    Serial.println("Philippine time synchronization started.");

  }

  // ---------------- FIREBASE ----------------

  if (WiFi.status() == WL_CONNECTED) {

    setupFirebase();

  }

  Serial.println();
  Serial.println("========== JANICA ESP32 READY ==========");

  Serial.print("WiFi Manager: http://");
  Serial.println(WiFi.softAPIP());

  if (WiFi.status() == WL_CONNECTED) {

    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("Dashboard waiting for home WiFi setup.");

  }

  Serial.println("========================================");

}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

  // Handle WiFi Manager and Dashboard requests

  handleWiFiManager();

  // Maintain home WiFi connection

  maintainWiFi();

  // Firebase tasks only when connected to home WiFi

  if (WiFi.status() == WL_CONNECTED) {

    if (!firebaseInitialized) {

      setupFirebase();

    }

    if (firebaseInitialized) {

      // Firebase background tasks

      app.loop();

      // Start relay stream after authentication

      if (app.ready()) {

        startRelayStream();

      }

      // Upload sensor data every 10 seconds

      if (
        app.ready() &&
        millis() - lastSensorUpload >= SENSOR_INTERVAL
      ) {

        lastSensorUpload = millis();

        uploadSensorData();

      }

    }

  }

  delay(5);

}
