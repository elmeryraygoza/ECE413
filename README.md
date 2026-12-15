# ECE413
## Project Introduction 
For this project, we are using two temperature and humidity sensors to monitor and compare the conditions of two different areas. Each sensor is connected to an nRF52840 board, and both boards communicate with an ESP32-S3 gateway that connects to AWS. We developed a website that allows users to view and compare the readings from both sensors. The system uses LEDs to indicate whether the conditions are Good, Bad, or Terrible. The website also provides options to adjust the thresholds and control each sensor node individually. 

## Project Structure

```
ECE413/
├── README.md
├── package.json
├── package-lock.json
├── .gitignore
├── firmware/
│   ├── esp32_wifi/
│   │   ├── ESP32_WIFI.ino
│   │   └── aws.h
│   └── nodes/
│       ├── NSCode_NODE1.ino
│       ├── NSCode_NODE2.ino
│       └── archive/
│           └── NSCode.ino
├── backend/
│   └── lambda/
│       ├── ClimateAutoConfirmUser/
│       ├── ClimateGetNodes/
│       ├── ClimateRegisterDevice/
│       └── ClimateSendCommand/
├── frontend/
│   ├── app.js
│   ├── index.html
│   └── style.css
└── docs/
    ├── ECE413 Project Documentation.docx
    └── ECE413 Project.docx
```
## Front-end implementation 
The dashboard has a separate section for each sensor. It displays temperature, humidity, operating mode, LED status, and the last time the data was updated. Each section has three temperature threshold inputs and its own update button. At the bottom of the dashboard, the user can compare the temperature and humidity of the two zones. The website also includes account registration, login, project and team information, and references. 
## User manual: How to use the system 
1. Open the website and log in with an existing account, or create a new account.
 
 Website Link: http://ec2-3-133-118-232.us-east-2.compute.amazonaws.com:3000/

2. Enter the device IDs NODE_001 and NODE_002 in the sensor registration section to add the two nodes. 
3. View the temperature, humidity, mode, and reported LED state for each sensor on the dashboard.
4. To change the settings, enter the Good, Bad, and Terrible temperature thresholds for the selected sensor. Select automatic or manual mode and use its update button. 

5. Check the reported LED state after sending a command. The dashboard takes a few seconds to update. 

6. Scroll to the Zone Balance Comparison to view the differences between the two sensors. Select Log Out when finished. 
Hardware and circuit design 
Each sensor node uses an nRF52840, an SHT31 temperature and humidity sensor, and indicator LEDs. The SHT31 communicates with the board through I2C using SDA and SCL. The sensor and board share a ground and use 3.3 V logic. The firmware in our repository initializes the sensor at address 0x44 and collects measurements every two seconds. 

## Project implementation (continued) 
### Sensor nodes and automatic control 
The hardware consists of green, yellow, and red LEDs connected to the breadboard to represent Good, Bad, and Terrible conditions. In automatic mode, the temperature thresholds determine which LED should turn on. In manual mode, the user can select the desired LED state through the website regardless of the current temperature reading. 
### BLE and ESP32-S3 gateway 
The two nRF52840 boards use Bluetooth Low Energy (BLE) to send sensor data to the ESP32-S3. The gateway identifies each node using its device ID and sends the readings to AWS in JSON format. The gateway is also responsible for receiving commands from AWS and forwarding them to the correct sensor node. The archived gateway code includes reconnect attempts for BLE, Wi-Fi, and MQTT. 
### AWS services and data flow 
The ESP32-S3 connects to Wi-Fi and communicates with AWS IoT Core using MQTT over TLS. AWS IoT Core receives the sensor messages. The cloud design uses an IoT Rule to send readings to DynamoDB, where data can be stored by device ID. Lambda functions and API Gateway allow the website to retrieve data and send commands back to the gateway. The demonstration showed the dashboard connected to the API and displaying both registered devices. 
Sensor data: SHT31 → nRF52840 → BLE → ESP32-S3 → AWS IoT Core → DynamoDB → Lambda/API Gateway → website. 
Control commands: Website → API Gateway/Lambda → AWS IoT Core → ESP32-S3 → BLE → selected sensor node. The node should report its resulting state back to the dashboard. 
### Authentication and web application 
The website uses HTML, CSS, and JavaScript for its layout, styling, and functionality. The updated demonstration shows a Cognito user pool, login and account creation screens, and sensor registration. The original JavaScript requests updated sensor data every three seconds. The team reported a small delay when data is updated on the website. 
### Zone comparison 
The temperature difference is the absolute value of T1 − T2. The humidity difference is the absolute value of RH1 − RH2. Because the humidity readings are already percentages, the difference is measured in percentage points. 

## API Documentation 
| Method and Endpoint             | Request Expected Response                                                     |
|---------------------------------|-------------------------------------------------------------------------------|
| POST /auth/register             |  Name, email, password Success or error                                       |
| POST /auth/login                |   Email, password token and optional user data, or error                      |
| GET /nodes                      |   Bearer token JSON array of sensor devices                                   |
| POST /nodes/{deviceId}/command  |   Bearer token; device ID, mode, manual output, thresholds success or error   |
| Device registration: [route]    |   [Method and required fields] [Actual response]                              |

## MQTT Topics
| Device ID  | Telemetry Topic             | Command Topic             | 
|------------|-----------------------------|---------------------------|
| NODE_001   |  climate/NODE_001/telemetry |  climate/NODE_001/command |
| NODE_002   |  climate/NODE_002/telemetry |  climate/NODE_002/command |

## File Description
| File                  | Description                                                                                   |
|-----------------------|-----------------------------------------------------------------------------------------------|
|index.html             | Contains the website layout, account forms, sensor panels, controls, and project information. |
|style.css              | Controls the layout, colors, forms, and responsive design.                                    |
|app.js                 | Handles website data, account forms, polling, commands, and zone comparisons.                 |
|NSCode_NODE1.ino       | Reads the SHT31 and sends data over BLE for NODE_001.                                         |
|NSCode_NODE2.ino       | Performs the same functions for NODE_002.                                                     |
|ESP32_WIFI.ino         | Connects both nodes to AWS and routes messages between BLE and MQTT.                          |
|NSCode.ino             | Earlier I2C scanner and sensor/LED testing code.                                              |
|aws.h                  | Local Wi-Fi and AWS connection settings. Real credentials must not be submitted.              |
|package.json           | Contains startup instructions and dependency information.                                     |
|package-lock.json      | Contains project setup and submission information; needs final links and instructions.        |
|Lambda functions:      |                                                                                               |
|ClimateAutoConfrimUser | Automatically authorizes users for cognito.                                                   |
|ClimateGetNodes        | Uses GET /nodes to retried registered devices and sensor readings                             |
|ClimateRegisterDevice  | Uses POST /nodes to link device to an account                                                 |
|ClimateSendCommand     | Uses POST /nodes/command to send commands to the hardware                                     |

## Results
The system was able to collect temperature and humidity readings from two different areas and display them on the website. Both sensor nodes were identified using their unique device IDs, allowing their readings and settings to be displayed separately. 
The communication between the sensor nodes, ESP32-S3 gateway, and AWS allowed sensor information to be displayed remotely without physically accessing the hardware. The website also calculated the temperature and humidity differences between the two areas, making it easier to compare their environmental conditions. 
During testing, the automatic LED control responded to changes in temperature based on the selected thresholds. The website also provided options to adjust these thresholds and switch between automatic and manual operating modes for each sensor. 
The account registration and login features were demonstrated, along with the ability to register and monitor individual sensor nodes. 
One issue we noticed during testing was a small delay between the sensor readings changing and the updated values appearing on the website. Overall, the system demonstrated its main purpose of monitoring and comparing the environmental conditions of two separate areas through a single web application. 

| Observerd Result          | Reading or Observation                                                                                 |
|---------------------------|--------------------------------------------------------------------------------------------------------|
|ESP32 to Bluetooth         | ESP32 receives the data from the nRF boards through bluetooth                                          |
|ESP32 to WiFi              | ESP32 successfully transmits the data to the AWS servers through wifi.                                 |
|NODE_001                   | Registered node successfully and readings come from SHT31 sensor                                       |
|NODE_002                   | Registered node successfully and readings come from SHT31 sensor                                       |
|Zone comparison            | live absolute temperature difference and relative humidity difference between Sensor 1 and Sensor 2    |
|Manual override            | Manual override button works and successfully switches the light on the physical hardware and website interface (Green/Yellow/Red)       |
|LED demonstration on board | Physical LEDs are accurate to the website display (green matches green, yellow matches yellow, red matches red) |

## Lessons Learned
● We learned that the device IDs have to match in the hardware, AWS, and website for the correct sensor data to appear. 

● We learned how to use I2C to read temperature and humidity from the SHT31 sensor. 

● We learned how BLE connects the sensor nodes to the ESP32 and how MQTT allows the gateway to communicate with AWS. 

● Using the serial monitor helped us check if the sensors were producing valid data before looking for problems in the website. 

● We learned that sending a command and seeing the updated device status are separate steps, and there can be a delay between them. 

## Challenges
● The hardware and website originally used different device names. The team corrected the mismatch by making the identifiers consistent. 

● At one point the website displayed NaN even though the serial monitor showed valid readings. The team investigated the data field names and integration.Later on, we were able to get numeric readings. 

● Getting the ESP32 connected to AWS took troubleshooting. The team eventually showed a successful AWS IoT connection. 

## Team Contributions
Miguel Sena worked on front-end development and the website. Elmer Raygoza worked on the hardware, system integration, and cloud connection. Moamin Sami worked on the documentation and assistance with the overall system.


| Component       | Miguel       Elmer       Moamin | Total | 
|-----------------|---------------------------------|-------|
| Hardware        |  33%          33%          33%  |  100% |
| Firmware        |  33%          33%          33%  |  100% |
| Cloud Backend   |  33%          33%          33%  |  100% |
| Wep Application |  33%          33%          33%  |  100% |
| Documentation   |  33%          33%          33%  |  100% |
| Demonstration   |  33%          33%          33%  |  100% |

## References 
### AI disclosure 
AWS IoT documentation

Amazon Cognito documentation

Adafruit SHT31 guide

AWS Tutorial Video

AWS Lambda Video

AWS Cognito Video

AI assistance: ChatGPT was used for integration and debugging. 

AI assistance: ChatGPT automatically authorizing users for Cognito “Lambda file “ClimateAutoConfirmUser”

Server Link: http://ec2-3-133-118-232.us-east-2.compute.amazonaws.com:3000/

Video Link: https://youtu.be/EDjhZPR0fCA
 









 


