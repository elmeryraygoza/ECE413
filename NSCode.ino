#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <bluefruit.h>

Adafruit_SHT31 sht31 = Adafruit_SHT31();

const int GREEN_LED = 2;
const int RED_LED = 3;

const float MIN_HUMIDITY = 30.0;
const float MAX_HUMIDITY = 60.0;

const char* DEVICE_ID = "NODE_001";

bool sensorFound = false;

BLEUart bleuart;

void setup() {
  Serial.begin(115200);

  // Give USB serial time to initialize
  unsigned long startTime = millis();
  while (!Serial && millis() - startTime < 5000) {
    delay(10);
  }

  Serial.println();
  Serial.println("Starting Node 1...");

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);

  Wire.begin();

  Serial.println("Checking SHT31 sensor...");

  sensorFound = sht31.begin(0x44);

  if (sensorFound) {
    Serial.println("SHT31 detected!");
    Serial.println(DEVICE_ID);
  } else {
    Serial.println("ERROR: SHT31 sensor not found!");
  }
}

// Initialize Bluetooth Low Energy
Bluefruit.begin();

Bluefruit.setName(DEVICE_ID);

bleuart.begin();

// Configure BLE advertising
Bluefruit.Advertising.addFlags(
    BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE
);

Bluefruit.Advertising.addTxPower();

Bluefruit.Advertising.addService(bleuart);

Bluefruit.ScanResponse.addName();

Bluefruit.Advertising.restartOnDisconnect(true);

Bluefruit.Advertising.setInterval(32, 244);

Bluefruit.Advertising.start(0);

Serial.println("Bluetooth advertising started!");

void loop() {

  if (!sensorFound) {
    Serial.println("Waiting for SHT31 sensor...");

    digitalWrite(RED_LED, !digitalRead(RED_LED));
    delay(1000);
    return;
  }

  float temperature = sht31.readTemperature();
  float humidity = sht31.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Sensor reading error!");
    delay(2000);
    return;
  }

  Serial.println("------------------------");
  Serial.print("Device: ");
  Serial.println(DEVICE_ID);

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  if (humidity >= MIN_HUMIDITY &&
      humidity <= MAX_HUMIDITY) {

    digitalWrite(GREEN_LED, HIGH);
    digitalWrite(RED_LED, LOW);

    Serial.println("Humidity status: GOOD");

  } else {

    digitalWrite(GREEN_LED, LOW);
    digitalWrite(RED_LED, HIGH);

    Serial.println("Humidity status: BAD");
  }

  // Send sensor data through BLE
if (Bluefruit.connected()) {

    bleuart.print(DEVICE_ID);
    bleuart.print(",");

    bleuart.print(temperature, 2);
    bleuart.print(",");

    bleuart.println(humidity, 2);
}

  delay(2000);
}


/*
#include <Wire.h>

void setup() {
  Serial.begin(115200);

  unsigned long start = millis();
  while (!Serial && millis() - start < 5000) {
    delay(10);
  }

  Serial.println("Starting I2C Scanner...");

  Wire.setPins(2, 3);
  Wire.begin();
  delay(1000);
}

void loop() {
  byte error;
  int devicesFound = 0;

  Serial.println("Scanning I2C bus...");

  for (byte address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();

    if (error == 0) {
      Serial.print("I2C device found at address 0x");
      if (address < 16) Serial.print("0");
      Serial.println(address, HEX);
      devicesFound++;
    }
  }

  if (devicesFound == 0) {
    Serial.println("No I2C devices found!");
  }

  Serial.println("--------------------");
  delay(3000);
}
*/