
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <time.h>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "aws.h"

// ==================================================
// AWS OBJECTS
// ==================================================

WiFiClientSecure secureClient;
PubSubClient mqttClient(secureClient);

const char* GATEWAY_ID = "ClimateGateway";

// ==================================================
// BLUETOOTH UUIDs
// ==================================================

static NimBLEUUID serviceUUID(
  "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
);

static NimBLEUUID rxUUID(
  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
);

static NimBLEUUID txUUID(
  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"
);

// ==================================================
// BLUETOOTH CLIENTS
// ==================================================

NimBLEClient* node1Client = nullptr;
NimBLEClient* node2Client = nullptr;

NimBLERemoteCharacteristic* node1RX = nullptr;
NimBLERemoteCharacteristic* node2RX = nullptr;

String node1Buffer = "";
String node2Buffer = "";

// Queue for transferring BLE data to main loop

struct TelemetryPacket {
  char message[512];
  uint8_t node;
};

QueueHandle_t telemetryQueue = nullptr;

// ==================================================
// WIFI CONNECTION
// ==================================================

void connectWiFi() {

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - start < 15000) {

    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("\nWiFi connected");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

  } else {

    Serial.println("\nWiFi connection failed");
  }
}

// ==================================================
// RECEIVE BLUETOOTH TELEMETRY
// ==================================================

void notificationCallback(
  NimBLERemoteCharacteristic* characteristic,
  uint8_t* data,
  size_t length,
  bool isNotify
) {

  NimBLEClient* client =
    characteristic->getRemoteService()->getClient();

  String* buffer = nullptr;
  uint8_t node = 0;
  if (client == node1Client) {
    buffer = &node1Buffer;
    node = 1;
  } else if (client == node2Client) {
    buffer = &node2Buffer;
    node = 2;
  } else {
    return;
  }

  Serial.printf("NODE_%03u BLE packet: %u bytes\n",
                (unsigned)node, (unsigned)length);

  // Current sensor telemetry is a flat JSON object.
  // A new opening brace resynchronizes an incomplete frame.
  for (size_t i = 0; i < length; i++) {
    char c = (char)data[i];
    if (c == '{') {
      if (buffer->length()) {
        Serial.printf("NODE_%03u incomplete frame discarded\n", (unsigned)node);
      }
      *buffer = "{";
    } else if (c == '\n') {
      if (buffer->length() && buffer->endsWith("}")) {
        TelemetryPacket packet = {};
        packet.node = node;
        buffer->toCharArray(packet.message, sizeof(packet.message));
        if (xQueueSend(telemetryQueue, &packet, 0) != pdTRUE) {
          Serial.println("Telemetry queue full");
        }
      } else if (buffer->length()) {
        Serial.println("Incomplete BLE frame discarded");
      }
      *buffer = "";
    } else if (c != '\r' && buffer->length()) {
      if (buffer->length() < 511) {
        *buffer += c;
      } else {
        *buffer = "";
        Serial.println("BLE frame overflow");
      }
    }
  }
}

// ==================================================
// CONNECT TO NRF52840 NODE
// ==================================================

bool connectNode(
  const NimBLEAdvertisedDevice* device,
  NimBLEClient*& client,
  NimBLERemoteCharacteristic*& rx
) {

  rx = nullptr;

  if (client == nullptr) {

    client = NimBLEDevice::createClient();
  }

  if (client == nullptr) {

    Serial.println("Could not create BLE client");

    return false;
  }

  Serial.print("Connecting to BLE device: ");
  Serial.println(device->getName().c_str());

  if (!client->connect(device)) {

    Serial.println("BLE connection failed");

    return false;
  }

  // Find Nordic UART service

  NimBLERemoteService* service =
    client->getService(serviceUUID);

  if (service == nullptr) {

    Serial.println("UART service not found");

    client->disconnect();

    return false;
  }

  // Find RX and TX characteristics

  rx = service->getCharacteristic(rxUUID);

  NimBLERemoteCharacteristic* tx =
    service->getCharacteristic(txUUID);

  if (rx == nullptr || tx == nullptr) {

    Serial.println("BLE characteristics not found");

    rx = nullptr;

    client->disconnect();

    return false;
  }

  // Subscribe to sensor notifications

  if (!tx->canNotify() ||
      !tx->subscribe(true, notificationCallback)) {

    Serial.println("BLE subscription failed");

    rx = nullptr;

    client->disconnect();

    return false;
  }

  Serial.print("BLE connected to: ");
  Serial.println(device->getName().c_str());

  return true;
}

// ==================================================
// SCAN FOR BOTH NRF52840 BOARDS
// ==================================================

void scanForNodes() {

  bool node1Connected =
    node1Client && node1Client->isConnected();

  bool node2Connected =
    node2Client && node2Client->isConnected();

  // No scanning needed if both nodes are connected

  if (node1Connected && node2Connected) {

    return;
  }

  if (!node1Connected) {

    node1RX = nullptr;
  }

  if (!node2Connected) {

    node2RX = nullptr;
  }

  Serial.println("Scanning for BLE nodes...");

  NimBLEScan* scanner = NimBLEDevice::getScan();

  scanner->setActiveScan(true);
  scanner->setInterval(100);
  scanner->setWindow(80);

  NimBLEScanResults results =
    scanner->getResults(3000, false);

  Serial.print("BLE devices found: ");
  Serial.println(results.getCount());

  for (int i = 0; i < results.getCount(); i++) {

    const NimBLEAdvertisedDevice* device =
      results.getDevice(i);

    if (!device->haveName()) {

      continue;
    }

    String name = device->getName().c_str();

    if (name == "NODE_001" && !node1Connected) {

      node1Connected = connectNode(
        device,
        node1Client,
        node1RX
      );

    } else if (
      name == "NODE_002" && !node2Connected
    ) {

      node2Connected = connectNode(
        device,
        node2Client,
        node2RX
      );
    }
  }

  scanner->clearResults();
}

// ==================================================
// RECEIVE AWS COMMANDS AND FORWARD OVER BLUETOOTH
// ==================================================

void mqttCallback(
  char* topic,
  byte* payload,
  unsigned int length
) {

  String message;

  for (unsigned int i = 0; i < length; i++) {

    message += (char)payload[i];
  }

  Serial.print("MQTT topic: ");
  Serial.println(topic);

  Serial.print("Command: ");
  Serial.println(message);

  // Validate JSON command

  JsonDocument doc;

  if (deserializeJson(doc, message)) {

    Serial.println("Invalid command JSON");

    return;
  }

  String deviceId = doc["deviceId"] | "";

  NimBLERemoteCharacteristic* target = nullptr;

  // Determine which node should receive command

  if (strcmp(
        topic,
        "climate/NODE_001/command"
      ) == 0 && deviceId == "NODE_001") {

    if (node1Client && node1Client->isConnected()) {

      target = node1RX;
    }

  } else if (strcmp(
               topic,
               "climate/NODE_002/command"
             ) == 0 && deviceId == "NODE_002") {

    if (node2Client && node2Client->isConnected()) {

      target = node2RX;
    }
  }

  if (target == nullptr) {

    Serial.println("Target BLE node unavailable");

    return;
  }

  // Compact JSON into a single line

  message = "";

  serializeJson(doc, message);

  message += "\n";

  bool success = true;

  // Send command in 20-byte BLE packets

  for (size_t offset = 0;
       offset < message.length();
       offset += 20) {

    size_t remaining = message.length() - offset;

    size_t chunkSize =
      remaining > 20 ? 20 : remaining;

    bool sent = target->writeValue(
      (const uint8_t*)message.c_str() + offset,
      chunkSize,
      true
    );

    if (!sent) {

      success = false;

      break;
    }
  }

  Serial.println(
    success ?
    "Command forwarded over BLE" :
    "BLE command forwarding failed"
  );
}

// ==================================================
// AWS CONNECTION
// ==================================================

void connectAWS() {

  if (WiFi.status() != WL_CONNECTED) {

    return;
  }

  if (mqttClient.connected()) {

    return;
  }

  Serial.println("Connecting to AWS IoT...");

  if (mqttClient.connect(GATEWAY_ID)) {

    Serial.println("AWS IoT connected!");

    bool node1Subscribed = mqttClient.subscribe(
      "climate/NODE_001/command"
    );

    bool node2Subscribed = mqttClient.subscribe(
      "climate/NODE_002/command"
    );

    Serial.println(
      node1Subscribed ?
      "NODE_001 subscription requested" :
      "NODE_001 subscription failed"
    );

    Serial.println(
      node2Subscribed ?
      "NODE_002 subscription requested" :
      "NODE_002 subscription failed"
    );

  } else {

    Serial.print("MQTT error: ");
    Serial.println(mqttClient.state());

    char errorBuffer[256] = {0};

    int tlsError = secureClient.lastError(
      errorBuffer,
      sizeof(errorBuffer)
    );

    Serial.print("TLS error code: ");
    Serial.println(tlsError);

    Serial.print("TLS error description: ");
    Serial.println(errorBuffer);
  }
}

// ==================================================
// PUBLISH REAL SENSOR DATA TO AWS
// ==================================================

void publishTelemetry(String message, uint8_t sourceNode) {

  JsonDocument doc;

  if (deserializeJson(doc, message)) {

    Serial.println("Invalid telemetry JSON");

    return;
  }

  String deviceId = doc["deviceId"] | "";

  if (deviceId != "NODE_001" &&
      deviceId != "NODE_002") {

    Serial.println("Invalid device ID");

    return;
  }

  const char* expected = sourceNode == 1 ? "NODE_001" : "NODE_002";
  if (deviceId != expected || !doc["temperature"].is<float>() ||
      !doc["humidity"].is<float>()) {
    Serial.println("Telemetry source or sensor fields invalid");
    return;
  }

  String topic =
    "climate/" + deviceId + "/telemetry";

  if (mqttClient.connected()) {

    bool success = mqttClient.publish(
      topic.c_str(),
      message.c_str()
    );

    Serial.println(
      success ?
      "Telemetry published" :
      "Telemetry publish failed"
    );

    Serial.print("Topic: ");
    Serial.println(topic);

    Serial.print("Payload: ");
    Serial.println(message);

  } else {

    Serial.println("AWS disconnected; telemetry skipped");
  }
}

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  delay(2000);

  Serial.println("========================");
  Serial.println("Climate Gateway Starting - BLE FRAME FIX V2");
  Serial.println("========================");

  // Connect to WiFi

  connectWiFi();

  // Synchronize system time for TLS

  configTime(
    0,
    0,
    "pool.ntp.org",
    "time.nist.gov"
  );

  // Configure AWS certificates

  secureClient.setCACert(AWS_ROOT_CA);

  secureClient.setCertificate(AWS_CERT);

  secureClient.setPrivateKey(AWS_PRIVATE_KEY);

  // Configure MQTT

  mqttClient.setServer(AWS_ENDPOINT, 8883);

  mqttClient.setCallback(mqttCallback);

  mqttClient.setBufferSize(1024);

  mqttClient.setKeepAlive(60);

  // Create Bluetooth telemetry queue

  telemetryQueue = xQueueCreate(
    10,
    sizeof(TelemetryPacket)
  );

  if (telemetryQueue == nullptr) {

    Serial.println("Telemetry queue creation failed");

    while (true) {

      delay(1000);
    }
  }

  // Initialize Bluetooth

  NimBLEDevice::init(GATEWAY_ID);

  Serial.println("Bluetooth initialized");
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {

  static unsigned long lastRetry = 0;
  static unsigned long lastScan = 0;

  // -------- WIFI AND AWS CONNECTION --------

  if (millis() - lastRetry >= 5000) {

    lastRetry = millis();

    if (WiFi.status() != WL_CONNECTED) {

      Serial.println("Reconnecting WiFi...");

      WiFi.reconnect();

    } else if (!mqttClient.connected() &&
               time(nullptr) > 1700000000) {

      connectAWS();
    }
  }

  // -------- PROCESS MQTT COMMANDS --------

  if (mqttClient.connected()) {

    mqttClient.loop();
  }

  // -------- BLUETOOTH CONNECTION --------

  if (millis() - lastScan >= 10000) {

    lastScan = millis();

    scanForNodes();
  }

  // -------- FORWARD BLE DATA TO AWS --------

  TelemetryPacket packet;

  while (
    xQueueReceive(
      telemetryQueue,
      &packet,
      0
    ) == pdTRUE
  ) {

    Serial.print("BLE received: ");

    Serial.println(packet.message);

    publishTelemetry(String(packet.message), packet.node);
  }

  delay(10);
}
