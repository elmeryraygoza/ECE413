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


