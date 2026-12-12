
#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <bluefruit.h>
#include <ArduinoJson.h>

// ==================================================
// DEVICE CONFIGURATION
// ==================================================

const char* DEVICE_ID = "NODE_001";

const unsigned long SENSOR_INTERVAL = 2000;

unsigned long lastReading = 0;

bool sensorFound = false;

// ==================================================
// SENSOR AND BLUETOOTH OBJECTS
// ==================================================

Adafruit_SHT31 sht31 = Adafruit_SHT31();

BLEUart bleuart;

String commandBuffer = "";

bool discardCommand = false;

// ==================================================
// BLUETOOTH CONNECTION CALLBACK
// ==================================================

void connect_callback(uint16_t conn_handle) {

  Serial.println();
  Serial.println("BLE CENTRAL CONNECTED");

  BLEConnection* connection =
    Bluefruit.Connection(conn_handle);

  if (connection != nullptr) {

    char centralName[32] = {0};

    connection->getPeerName(
      centralName,
      sizeof(centralName)
    );

    Serial.print("Connected to: ");
    Serial.println(centralName);
  }
}

// ==================================================
// BLUETOOTH DISCONNECTION CALLBACK
// ==================================================

void disconnect_callback(
  uint16_t conn_handle,
  uint8_t reason
) {

  Serial.println();
  Serial.println("BLE CENTRAL DISCONNECTED");

  Serial.print("Disconnect reason: 0x");
  Serial.println(reason, HEX);

  Serial.println("Restarting advertising...");
}

// ==================================================
// BLUETOOTH NOTIFICATION CALLBACK
// ==================================================

void notify_callback(
  uint16_t conn_handle,
  bool enabled
) {

  if (enabled) {

    Serial.println("BLE notifications enabled");

  } else {

    Serial.println("BLE notifications disabled");
  }
}

// ==================================================
// START BLUETOOTH ADVERTISING
// ==================================================

void startAdvertising() {

  Bluefruit.Advertising.addFlags(
    BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE
  );

  Bluefruit.Advertising.addTxPower();

  Bluefruit.Advertising.addService(bleuart);

  Bluefruit.ScanResponse.addName();

  // Automatically advertise again after disconnect

  Bluefruit.Advertising.restartOnDisconnect(true);

  Bluefruit.Advertising.setInterval(32, 244);

  Bluefruit.Advertising.setFastTimeout(30);

  // Advertise indefinitely

  Bluefruit.Advertising.start(0);

  Serial.println("Bluetooth advertising started");
}

// ==================================================
// PROCESS INCOMING BLUETOOTH COMMANDS
// ==================================================

void processCommand(String message) {

  Serial.println();
  Serial.println("Received BLE command:");
  Serial.println(message);

  JsonDocument doc;

  DeserializationError error =
    deserializeJson(doc, message);

  if (error) {

    Serial.print("Invalid command JSON: ");
    Serial.println(error.c_str());

    return;
  }

  String targetDevice = doc["deviceId"] | "";

  if (targetDevice != DEVICE_ID) {

    Serial.println("Command is for another node");

    return;
  }

  Serial.println("Command matches this node");

  String mode = doc["mode"] | "";

  String manualOutput = doc["manualOutput"] | "";

  Serial.print("Requested mode: ");
  Serial.println(mode);

  Serial.print("Requested output: ");
  Serial.println(manualOutput);

  // LED control is intentionally removed.
  // Commands are received and displayed for testing.
}

// ==================================================
// RECEIVE BLUETOOTH DATA
// ==================================================

void readBluetooth() {

  if (!Bluefruit.connected()) {

    commandBuffer = "";
    discardCommand = false;

    return;
  }

  while (bleuart.available()) {

    int value = bleuart.read();

    if (value < 0) {
      break;
    }

    char incoming = (char)value;

    if (incoming == '\n') {

      if (!discardCommand &&
          commandBuffer.length() > 0) {

        processCommand(commandBuffer);
      }

      commandBuffer = "";
      discardCommand = false;

    } else if (incoming != '\r' &&
               !discardCommand) {

      if (commandBuffer.length() < 511) {

        commandBuffer += incoming;

      } else {

        Serial.println("Command buffer overflow");

        commandBuffer = "";
        discardCommand = true;
      }
    }
  }
}

// ==================================================
// SEND BLUETOOTH TELEMETRY
// ==================================================


void sendBluetooth(String message) {

  if (!Bluefruit.connected()) {
    Serial.println("Waiting for BLE connection");
    return;
  }

  if (!bleuart.notifyEnabled()) {
    Serial.println("Notifications not enabled");
    return;
  }

  message += "\n";

  Serial.println("Sending BLE telemetry...");

  size_t offset = 0;

  while (offset < message.length()) {

    if (!Bluefruit.connected()) {
      Serial.println("Bluetooth disconnected");
      return;
    }

    size_t remaining = message.length() - offset;

    size_t chunkSize = remaining > 20 ? 20 : remaining;

    size_t sent = 0;

    // Retry unsuccessful transmissions
    for (int attempt = 0; attempt < 10; attempt++) {

      sent = bleuart.write(
        (const uint8_t*)message.c_str() + offset,
        chunkSize
      );

      if (sent > 0) {
        break;
      }

      Serial.println("BLE busy, retrying...");
      delay(100);
    }

    if (sent == 0) {
      Serial.println("BLE transmission failed");
      return;
    }

    offset += sent;

    Serial.print("BLE bytes sent: ");
    Serial.println(sent);

    Serial.print("Total bytes sent: ");
    Serial.print(offset);
    Serial.print("/");
    Serial.println(message.length());

    delay(100);
  }

  Serial.println("BLE telemetry transmission finished");
}


// ==================================================
// READ SHT31 SENSOR
// ==================================================

void readSensor() {

  if (!sensorFound) {

    Serial.println("SHT31 sensor unavailable");

    sensorFound = sht31.begin(0x44);

    return;
  }

  float temperature = sht31.readTemperature();

  float humidity = sht31.readHumidity();

  // Validate sensor readings

  if (isnan(temperature) || isnan(humidity)) {

    Serial.println("Failed to read SHT31 sensor");

    return;
  }

  // Create JSON telemetry

  JsonDocument doc;

  doc["deviceId"] = DEVICE_ID;

  doc["temperature"] =
    roundf(temperature * 100.0f) / 100.0f;

  doc["humidity"] =
    roundf(humidity * 100.0f) / 100.0f;

  String message;

  serializeJson(doc, message);

  // Display readings locally

  Serial.println();
  Serial.print("Sensor data: ");
  Serial.println(message);

  // Send readings to ESP32

  sendBluetooth(message);
}

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  // Wait up to 5 seconds for USB Serial

  unsigned long startTime = millis();

  while (!Serial &&
         millis() - startTime < 5000) {

    delay(10);
  }

  Serial.println();
  Serial.println("==========================");
  Serial.println("Starting sensor node");
  Serial.println(DEVICE_ID);
  Serial.println("==========================");

  // ---------------- SHT31 SENSOR ----------------

  Wire.begin();

  sensorFound = sht31.begin(0x44);

  if (sensorFound) {

    Serial.println("SHT31 detected!");

  } else {

    Serial.println("ERROR: SHT31 not detected");
  }

  // ---------------- BLUETOOTH ----------------

  Bluefruit.begin(1, 0);

  Bluefruit.setName(DEVICE_ID);

  Bluefruit.setTxPower(4);

  Bluefruit.Periph.setConnectCallback(
    connect_callback
  );

  Bluefruit.Periph.setDisconnectCallback(
    disconnect_callback
  );

  bleuart.begin();

  bleuart.setNotifyCallback(notify_callback);

  startAdvertising();

  Serial.println("Node setup complete");
}

// ==================================================
// MAIN LOOP
// ==================================================

void loop() {

  // Check for incoming commands from ESP32

  readBluetooth();

  // Read and transmit sensor data every 2 seconds

  if (millis() - lastReading >= SENSOR_INTERVAL) {

    lastReading = millis();

    readSensor();
  }

  delay(10);
}
