
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <bluefruit.h>
#include <ArduinoJson.h>
#include <nrf_gpio.h>

// ================= DEVICE CONFIGURATION =================

const char* DEVICE_ID = "NODE_002";

// Change to NODE_002 for the second board.

// ================= GPIO CONFIGURATION =================

const uint32_t GREEN_LED  = NRF_GPIO_PIN_MAP(0, 6);
const uint32_t YELLOW_LED = NRF_GPIO_PIN_MAP(0, 8);
const uint32_t RED_LED    = NRF_GPIO_PIN_MAP(0, 22);

// ================= SENSOR CONFIGURATION =================

Adafruit_SHT31 sht31 = Adafruit_SHT31();

bool sensorFound = false;

float temperature = NAN;
float humidity = NAN;

const unsigned long SENSOR_INTERVAL = 2000;
unsigned long lastReading = 0;

// ================= OPERATING SETTINGS =================

String operatingMode = "auto";
String manualOutput = "good";
String outputState = "off";

float goodThreshold = 24.0;
float badThreshold = 26.0;
float terribleThreshold = 28.0;

// ================= BLUETOOTH =================

BLEUart bleuart;

String commandBuffer = "";
bool discardCommand = false;

// ================= LED CONTROL =================

void allOff() {
  nrf_gpio_pin_clear(GREEN_LED);
  nrf_gpio_pin_clear(YELLOW_LED);
  nrf_gpio_pin_clear(RED_LED);
}

void setLED(String state) {

  allOff();

  if (state == "good") {
    nrf_gpio_pin_set(GREEN_LED);
  }
  else if (state == "bad") {
    nrf_gpio_pin_set(YELLOW_LED);
  }
  else if (state == "terrible") {
    nrf_gpio_pin_set(RED_LED);
  }

  // Report the GPIO output latch state
  if (nrf_gpio_pin_out_read(GREEN_LED)) {
    outputState = "good";
  }
  else if (nrf_gpio_pin_out_read(YELLOW_LED)) {
    outputState = "bad";
  }
  else if (nrf_gpio_pin_out_read(RED_LED)) {
    outputState = "terrible";
  }
  else {
    outputState = "off";
  }
}

void updateLED() {

  if (operatingMode == "manual") {
    setLED(manualOutput);
    return;
  }

  if (isnan(temperature)) {
    setLED("off");
    return;
  }

  if (temperature <= goodThreshold) {
    setLED("good");
  }
  else if (temperature <= badThreshold) {
    setLED("bad");
  }
  else {
    setLED("terrible");
  }
}

// ================= BLE CALLBACKS =================

void connect_callback(uint16_t conn_handle) {
  Serial.println("BLE CENTRAL CONNECTED");
}

void disconnect_callback(
    uint16_t conn_handle,
    uint8_t reason) {

  Serial.println("BLE CENTRAL DISCONNECTED");
}

void notify_callback(
    uint16_t conn_handle,
    bool enabled) {

  if (enabled) {
    Serial.println("BLE notifications enabled");
  }
  else {
    Serial.println("BLE notifications disabled");
  }
}

// ================= BLE ADVERTISING =================

void startAdvertising() {

  Bluefruit.Advertising.addFlags(
    BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE
  );

  Bluefruit.Advertising.addTxPower();
  Bluefruit.Advertising.addService(bleuart);

  Bluefruit.ScanResponse.addName();

  Bluefruit.Advertising.restartOnDisconnect(true);
  Bluefruit.Advertising.setInterval(32, 244);
  Bluefruit.Advertising.setFastTimeout(30);
  Bluefruit.Advertising.start(0);

  Serial.println("Bluetooth advertising started");
}

// ================= PROCESS AWS COMMAND =================

void processCommand(String message) {

  Serial.println();
  Serial.println("Received BLE command:");
  Serial.println(message);

  JsonDocument doc;

  DeserializationError error =
    deserializeJson(doc, message);

  if (error) {
    Serial.print("Invalid JSON: ");
    Serial.println(error.c_str());
    return;
  }

  String targetDevice = doc["deviceId"] | "";

  if (targetDevice != DEVICE_ID) {
    Serial.println("Incorrect device ID");
    return;
  }

  String requestedMode = doc["mode"] | "";
  String requestedOutput = doc["manualOutput"] | "";

  // Validate operating mode
  if (requestedMode != "auto" &&
      requestedMode != "manual") {

    Serial.println("Invalid operating mode");
    return;
  }

  // Validate manual output
  if (requestedMode == "manual") {

    if (requestedOutput != "good" &&
        requestedOutput != "bad" &&
        requestedOutput != "terrible") {

      Serial.println("Invalid manual output");
      return;
    }
  }

  // Validate new thresholds
  float newGood = goodThreshold;
  float newBad = badThreshold;
  float newTerrible = terribleThreshold;

  if (!doc["thresholds"].isNull()) {

    newGood =
      doc["thresholds"]["good"] | goodThreshold;

    newBad =
      doc["thresholds"]["bad"] | badThreshold;

    newTerrible =
      doc["thresholds"]["terrible"] |
      terribleThreshold;

    if (!isfinite(newGood) ||
        !isfinite(newBad) ||
        !isfinite(newTerrible) ||
        newGood < -40 ||
        newTerrible > 125 ||
        !(newGood < newBad &&
          newBad < newTerrible)) {

      Serial.println("Invalid thresholds");
      return;
    }
  }

  // Apply validated settings
  operatingMode = requestedMode;

  if (operatingMode == "manual") {
    manualOutput = requestedOutput;
  }

  goodThreshold = newGood;
  badThreshold = newBad;
  terribleThreshold = newTerrible;

  updateLED();

  Serial.println("Command applied successfully");

  Serial.print("Operating mode: ");
  Serial.println(operatingMode);

  Serial.print("LED output: ");
  Serial.println(outputState);
}

// ================= RECEIVE BLE DATA =================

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
    }

    else if (incoming != '\r' &&
             !discardCommand) {

      if (commandBuffer.length() < 511) {
        commandBuffer += incoming;
      }
      else {
        Serial.println("Command buffer overflow");
        commandBuffer = "";
        discardCommand = true;
      }
    }
  }
}

// ================= SEND BLE TELEMETRY =================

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

  size_t offset = 0;

  while (offset < message.length()) {

    if (!Bluefruit.connected()) {
      Serial.println("Bluetooth disconnected");
      return;
    }

    size_t remaining = message.length() - offset;

    size_t chunkSize =
      remaining > 20 ? 20 : remaining;

    size_t sent = 0;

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

    delay(100);
  }

  Serial.println("BLE telemetry transmission finished");
}

// ================= SENSOR TELEMETRY =================

void readSensor() {

  if (!sensorFound) {

    Serial.println("SHT31 unavailable");

    sensorFound = sht31.begin(0x44);

    temperature = NAN;
    humidity = NAN;

    updateLED();
    return;
  }

  temperature = sht31.readTemperature();
  humidity = sht31.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {

    Serial.println("Failed to read SHT31");

    temperature = NAN;
    updateLED();

    sensorFound = false;
    return;
  }

  // Update physical LEDs
  updateLED();

  // Construct flat JSON telemetry
  JsonDocument doc;

  doc["deviceId"] = DEVICE_ID;

  doc["temperature"] =
    roundf(temperature * 100.0f) / 100.0f;

  doc["humidity"] =
    roundf(humidity * 100.0f) / 100.0f;

  doc["mode"] = operatingMode;
  doc["outputState"] = outputState;

  if (operatingMode == "manual") {
    doc["manualOutput"] = manualOutput;
  }
  else {
    doc["manualOutput"] = nullptr;
  }

  doc["goodThreshold"] = goodThreshold;
  doc["badThreshold"] = badThreshold;
  doc["terribleThreshold"] = terribleThreshold;

  String message;

  serializeJson(doc, message);

  Serial.println();
  Serial.print("Sensor data: ");
  Serial.println(message);

  sendBluetooth(message);
}

// ================= SETUP =================

void setup() {

  // Initialize LEDs
  nrf_gpio_cfg_output(GREEN_LED);
  nrf_gpio_cfg_output(YELLOW_LED);
  nrf_gpio_cfg_output(RED_LED);

  allOff();

  // Initialize USB Serial
  Serial.begin(115200);

  unsigned long startTime = millis();

  while (!Serial &&
         millis() - startTime < 5000) {
    delay(10);
  }

  Serial.println();
  Serial.println("==========================");
  Serial.println("CLIMATE SENSOR NODE V3");
  Serial.println(DEVICE_ID);
  Serial.println("==========================");

  // Initialize SHT31
  Wire.begin();

  sensorFound = sht31.begin(0x44);

  if (sensorFound) {
    Serial.println("SHT31 detected!");
  }
  else {
    Serial.println("ERROR: SHT31 not detected");
  }

  // Initialize Bluetooth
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

  bleuart.setNotifyCallback(
    notify_callback
  );

  startAdvertising();

  Serial.println("Node setup complete");
}

// ================= MAIN LOOP =================

void loop() {

  readBluetooth();

  if (millis() - lastReading >= SENSOR_INTERVAL) {

    lastReading = millis();

    readSensor();
  }

  delay(10);
}
