# urban-heat-rover
# 🌡️ Urban Heat Rover

<div align="center">

**Autonomous rover-based urban heat island mapping system**
**with real-time Firebase dashboard + LoRa wireless telemetry**

[![Hackathon](https://img.shields.io/badge/Hackathon-Climate%20%26%20Urban%20Future%202026-00D4FF?style=for-the-badge)](https://github.com)
[![Track](https://img.shields.io/badge/Track-Smart%20City-00FF88?style=for-the-badge)](https://github.com)
[![Firebase](https://img.shields.io/badge/Backend-Firebase%20Realtime%20DB-FFAA00?style=for-the-badge)](https://firebase.google.com)
[![Dashboard](https://img.shields.io/badge/Dashboard-LIVE-FF4466?style=for-the-badge)](https://urban-rover-57402.web.app)

### 🌐 [Live Dashboard → urban-rover-57402.web.app](https://urban-rover-57402.web.app)

</div>

---

## 📌 Table of Contents

- [Problem Statement](#-problem-statement)
- [Our Solution](#-our-solution)
- [System Architecture](#-system-architecture)
- [Repository Structure](#-repository-structure)
- [Hardware Components](#-hardware-components)
- [Wiring Guide](#-wiring-guide)
- [How It Works](#-how-it-works)
- [Heat Risk Index](#-heat-risk-index-formula)
- [Dashboard Features](#-dashboard-features)
- [Firebase Data Structure](#-firebase-data-structure)
- [Setup & Installation](#-setup--installation)
- [GPS Diagnostic Sketch](#-gps-diagnostic-sketch)
- [Mitigation Recommendations](#-mitigation-recommendations)
- [Future Roadmap](#-future-roadmap)

---

## 🔥 Problem Statement

Cities are overheating. The **Urban Heat Island (UHI) effect** causes dense urban areas to be significantly hotter than surrounding regions — trapping heat through concrete, lack of vegetation, and high human activity.

| Statistic | Impact |
|-----------|--------|
| **3–5°C** | Hotter than surrounding rural areas |
| **47%** | More heat-related deaths in dense urban zones |
| **2050** | Year by which 2 in 3 people will live in cities |

**The gap:** Cities have no affordable, granular, street-level heat mapping tool. Existing systems use sparse fixed sensors that miss critical hotspots entirely.

---

## 💡 Our Solution

An **autonomous rover** equipped with 5 environmental sensors that drives through city streets, collects real-time heat and air quality data every 5 seconds, and transmits it wirelessly up to **5 km** to a base station — which uploads everything instantly to a **live public web dashboard** accessible from anywhere in the world.

```
ROVER drives streets      BASE receives wirelessly      ANYONE sees it live
  Reads 5 sensors   →→→     LoRa 868MHz          →→→   urban-rover-57402.web.app
  Tags with GPS           (up to 5km, no SIM)           Real map + heat zones
  Sends every 5s          Uploads to Firebase            Click zones for data
```

---

## 🏗️ System Architecture

```
┌─────────────────────────────────────────────────────────────────────────┐
│                         ROVER UNIT  (mobile)                            │
│                                                                         │
│   DHT22  ─────────────┐                                                 │
│   MQ-135 (AQI) ───────┤                                                 │
│   MQ-7   (CO)  ───────┼──► ESP32 #1 ──► LoRa RA-02 TX ))))            │
│   MQ-2   (Gas) ───────┤    Computes HRI      868 MHz                   │
│   NEO-6M GPS ─────────┤    Safety stop     5 km range                  │
│   MPU6050 IMU ────────┘         │                                       │
│                                 │ UART                                  │
│                        Arduino Uno R3 ──► TB6612 ──► DC Motors         │
└─────────────────────────────────────────────────────────────────────────┘
                                 ))))
                           LoRa radio link
                                 ))))
┌─────────────────────────────────────────────────────────────────────────┐
│                    BASE STATION  (fixed, indoors)                       │
│                                                                         │
│   LoRa RA-02 RX ──► ESP32 #2 ──► Firebase Realtime DB                 │
│                      Parses CSV      /rover/latest  (live)              │
│                      Hosts AP        /rover/readings (history)          │
│                      http://192.168.4.1                                 │
└─────────────────────────────────────────────────────────────────────────┘
                                 │
                          Firebase Cloud
                                 │
┌─────────────────────────────────────────────────────────────────────────┐
│                 WEB DASHBOARD  (public URL)                             │
│           urban-rover-57402.web.app                                     │
│                                                                         │
│  Real OpenStreetMap + coloured heat zones + click popups               │
│  5 sensor cards + zone risk table + history chart + CSV/JSON export     │
└─────────────────────────────────────────────────────────────────────────┘
```

---

## 📁 Repository Structure

```
urban-heat-rover/
│
├── README.md                                  ← You are here
│
├── arduino/
│   ├── ESP32_ROVER_FINAL/
│   │   └── ESP32_ROVER_FINAL.ino             ← ESP32 #1: sensors + LoRa TX
│   │
│   ├── ESP32_BASE_FIREBASE/
│   │   └── ESP32_BASE_FIREBASE.ino           ← ESP32 #2: LoRa RX + Firebase
│   │
│   └── rover_gps_diagnostic/
│       └── rover_uno_hardserial.ino          ← NEO-6M GPS test & validation
│
├── dashboard/
│   └── index.html                            ← Web dashboard (Firebase Hosting)
│
└── docs/
    ├── WIRING_GUIDE.txt                      ← Complete pin-by-pin reference
    └── DEPLOY_GUIDE.txt                      ← Firebase deploy steps
```

---

## 🛠️ Hardware Components

### Rover Unit — ESP32 #1

| Component | Function | Interface | Notes |
|-----------|----------|-----------|-------|
| **ESP32 DevKit** | Main controller | — | Brain of rover |
| **DHT22** | Temperature + Humidity | GPIO15 | 10kΩ pullup required |
| **MQ-135** | Air Quality Index (AQI) | GPIO39 ADC | 5V power + voltage divider |
| **MQ-7** | Carbon Monoxide (CO) | GPIO36 ADC | 5V power + voltage divider |
| **MQ-2** | LPG / Smoke / Gas | GPIO4 ADC | 5V power + voltage divider |
| **NEO-6M GPS** | GPS coordinates | UART2 GPIO16/17 | Needs open sky |
| **MPU6050** | Tilt safety IMU | I2C GPIO21/22 | Stops motors on flip |
| **LoRa RA-02 SX1278** | 868MHz radio TX | SPI GPIO18/19/23/5 | 8.2cm antenna wire |
| **Arduino Uno R3** | Motor control bridge | UART GPIO12/13 | Handles real-time PWM |
| **TB6612FNG** | Dual motor driver | PWM from Arduino | Drives DC motors |

### Base Station — ESP32 #2

| Component | Function | Notes |
|-----------|----------|-------|
| **ESP32 DevKit** | Receiver + web server | Creates Wi-Fi hotspot |
| **LoRa RA-02 SX1278** | 868MHz radio RX | Same SPI pins as rover |
| **100µF capacitor** | Power rail stability | Between 3.3V and GND |

**Estimated total build cost: ₹2,500**

---

## 🔌 Wiring Guide

### ESP32 #1 — Rover

```
DHT22 Temperature + Humidity
  VCC  → 3.3V
  DATA → GPIO15  [+ 10kΩ resistor between DATA and 3.3V]
  GND  → GND

NEO-6M GPS Module
  VCC  → 3.3V
  GND  → GND
  TX   → GPIO16  (ESP32 UART2 RX)
  RX   → GPIO17  (ESP32 UART2 TX)

MPU6050 IMU
  VCC  → 3.3V    GND → GND
  SDA  → GPIO21  SCL → GPIO22  AD0 → GND

MQ-2 / MQ-7 / MQ-135  (all three sensors — same wiring pattern)
  VCC  → 5V rail  (heater coil needs 5V — do NOT use 3.3V)
  GND  → GND
  AOUT → [10kΩ] → ADC pin → [10kΩ] → GND
                  *** VOLTAGE DIVIDER REQUIRED (5V → 2.5V) ***
  MQ-2   → GPIO4
  MQ-7   → GPIO36  (input only pin)
  MQ-135 → GPIO39  (input only pin)

LoRa RA-02 SX1278    *** 3.3V ONLY — 5V destroys the module ***
  VCC  → 3.3V    GND  → GND
  SCK  → GPIO18  MISO → GPIO19  MOSI → GPIO23
  NSS  → GPIO5   RST  → GPIO14  DIO0 → GPIO2
  ANT  → 8.2cm copper wire soldered to ANT pad

Arduino Uno R3 (motor bridge)
  ESP32 GPIO12 TX → Arduino D0 RX
  ESP32 GPIO13 RX ← [Level Shifter 5V→3.3V] ← Arduino D1 TX
```

### ESP32 #2 — Base Station

```
LoRa RA-02 SX1278  (identical pin map to rover TX)
  VCC  → 3.3V    GND  → GND
  SCK  → GPIO18  MISO → GPIO19  MOSI → GPIO23
  NSS  → GPIO5   RST  → GPIO14  DIO0 → GPIO2
  100µF capacitor between 3.3V and GND next to LoRa module
  Antenna: 8.2cm wire on ANT pad
```

> ⚠️ **Critical warnings:**
> - MQ sensors draw ~150mA each — use a 5V 2A minimum supply
> - LoRa modules are 3.3V only — 5V instantly destroys the RF chip
> - Keep both ESP32 modules at least 1 metre apart — too close causes RX overload at -60 dBm range
> - Always attach antenna before powering LoRa modules — running without antenna damages the chip

---

## ⚙️ How It Works

### 1 — Rover reads sensors every 5 seconds
```
DHT22    →  temperature (°C), humidity (%)
MQ-135   →  air quality index (AQI 0–500)
MQ-7     →  carbon monoxide ppm
MQ-2     →  LPG / smoke / gas (raw ADC value)
NEO-6M   →  latitude, longitude (6 decimal places)
MPU6050  →  tilt X, tilt Y in degrees
```

### 2 — Safety check via MPU6050
```
If abs(tiltX) > 30° OR abs(tiltY) > 30°
    → Send STOP command to Arduino over UART
    → Arduino immediately cuts motor power
    → Prevents rover damage if it flips
When rover is upright again → motors resume
```

### 3 — Compute Heat Risk Index
```
Normalise each reading to 0–10 scale:
  TempScore = (temperature - 25) / 25 × 10
  HumScore  = (humidity - 30) / 60 × 10
  AQIScore  = AQI / 50
  COScore   = CO ppm (capped at 10)

HRI = (TempScore × 0.4) + (HumScore × 0.2) + (AQIScore × 0.3) + (COScore × 0.1)
Result: 0.0 – 10.0
```

### 4 — Transmit compact CSV via LoRa
```
Packet format:
  "25,22.6875,88.3736,28.3,61.0,19,0.2,-0.1,-4.3,1,1,1.8"
   id  lat     lon    temp hum  aqi co  tiltX tiltY safe gps hri

Packet size: ~50 bytes
Frequency:   868 MHz (India/Europe)
Range:       up to 5 km
Interval:    every 5 seconds
```

### 5 — Base station receives + pushes to Firebase
```
ESP32 #2 receives LoRa packet
→ Strips any corrupted leading bytes
→ Parses CSV with sscanf()
→ Writes to /rover/latest in Firebase  (every 3 seconds max)
→ Pushes to /rover/readings history log
→ Also serves local hotspot dashboard at 192.168.4.1
```

### 6 — Dashboard updates live anywhere
```
Browser opens urban-rover-57402.web.app
→ Firebase onValue() listener fires on every /rover/latest write
→ All sensor cards, map, chart update instantly
→ No polling — pure push update
→ Works from any device, any location in the world
```

---

## 🧮 Heat Risk Index Formula

```
HRI = (T × 0.4) + (H × 0.2) + (AQI × 0.3) + (CO × 0.1)
```

| HRI Score | Risk Level | Colour | Action |
|-----------|-----------|--------|--------|
| 0 – 3 | 🟢 **Safe** | Green | Normal activity |
| 4 – 5 | 🟡 **Medium** | Yellow | Monitor, stay hydrated |
| 6 – 7 | 🟠 **High** | Orange | Limit outdoor exposure |
| 8 – 10 | 🔴 **Critical** | Red | Emergency intervention |

---

## 📊 Dashboard Features

| Feature | Description |
|---------|-------------|
| **Real street map** | OpenStreetMap with dark theme — actual roads and buildings |
| **Heat zones** | Coloured circles at exact GPS coordinates |
| **Zone popups** | Click any circle — shows temp, AQI, HRI, CO, coordinates |
| **Rover tracker** | Pulsing cyan dot showing live rover position |
| **Path trail** | Dashed line tracing the complete survey route |
| **Fullscreen map** | Click to expand — zoom, pan, interact with all zones |
| **5 sensor cards** | Live temp, humidity, AQI, CO, HRI with animated progress bars |
| **Zone risk table** | Last 5 readings with CRITICAL / HIGH / MEDIUM / SAFE labels |
| **Mitigation panel** | Heat reduction strategy suggestions per zone |
| **History chart** | Temperature + humidity + AQI line chart — last 20 readings |
| **LoRa status** | RSSI, SNR, packet count, last received timestamp |
| **Rover status** | Tilt X/Y, orientation, GPS fix quality, coordinates |
| **Export CSV** | Download all session readings as .csv |
| **Export JSON** | Download full dataset with session metadata |

---

## 🔥 Firebase Data Structure

Written automatically by ESP32 #2 every 3 seconds:

```json
{
  "rover": {
    "status": "online",
    "latest": {
      "i":    25,           // packet ID
      "t":    "28.3",       // temperature °C
      "h":    "61.0",       // humidity %
      "a":    19,           // AQI
      "c":    "0.2",        // CO ppm
      "la":   "22.687513",  // latitude
      "lo":   "88.373558",  // longitude
      "tx":   "-0.1",       // tilt X degrees
      "ty":   "-4.3",       // tilt Y degrees
      "s":    1,            // safe: 1=yes 0=tipped
      "g":    1,            // GPS valid: 1=yes 0=no
      "r":    "1.8",        // heat risk index
      "rssi": -89,          // LoRa signal strength dBm
      "snr":  "-8.2",       // signal-to-noise ratio dB
      "pkts": 42,           // total packets received
      "ts":   "12345"       // timestamp (millis/1000)
    },
    "readings": {
      "-NxABCdef1": { "...same fields as latest..." },
      "-NxABCdef2": { "...same fields as latest..." }
    }
  }
}
```

---

## 🚀 Setup & Installation

### Step 1 — Install Arduino Libraries

Arduino IDE → **Sketch → Include Library → Manage Libraries** → install:

```
LoRa                    by Sandeep Mistry
ArduinoJson             by Benoit Blanchon   (v6.x)
Firebase ESP Client     by Mobizt
DHT sensor library      by Adafruit
Adafruit Unified Sensor by Adafruit
MPU6050                 by Electronic Cats
TinyGPS++               by Mikal Hart
```

### Step 2 — Upload Rover Code

```
Open   : arduino/ESP32_ROVER_FINAL/ESP32_ROVER_FINAL.ino
Board  : ESP32 Dev Module
Port   : COM port of Rover ESP32
Click  : Upload
```

### Step 3 — Upload Base Station Code

Edit lines 28–29 in `ESP32_BASE_FIREBASE.ino`:
```cpp
const char* WIFI_SSID     = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASS";
```
```
Open   : arduino/ESP32_BASE_FIREBASE/ESP32_BASE_FIREBASE.ino
Board  : ESP32 Dev Module
Port   : COM port of Base ESP32
Click  : Upload
```

Open Serial Monitor at **115200 baud** — confirm you see:
```
[OK] LoRa RX 868MHz
[AP] HeatRover / heatrover123
[FB] Firebase connected and ready
[LORA RX] 50 bytes  RSSI:-89
[OK] T:28.3C H:61.0% GPS:YES Pkts:1
[FB] /rover/latest written (#1)
```

### Step 4 — Firebase Setup (one-time)

```
1. Go to console.firebase.google.com
2. Open project: urban-rover-57402
3. Build → Realtime Database → Create database → Test mode
4. Click Rules tab → paste below → Publish:

{ "rules": { ".read": true, ".write": true } }
```

### Step 5 — Deploy Dashboard

```bash
npm install -g firebase-tools
firebase login
cd dashboard/
firebase init hosting   # choose urban-rover-57402, public dir = .
firebase deploy
```
**Dashboard live at:** https://urban-rover-57402.web.app

### Step 6 — Local Access (no internet needed)

```
Connect to Wi-Fi:  HeatRover
Password:          heatrover123
Open browser:      http://192.168.4.1
```

---

## 🛰️ GPS Diagnostic Sketch

`arduino/rover_gps_diagnostic/rover_uno_hardserial.ino`

A standalone test sketch to verify the **NEO-6M GPS module** before deploying full rover firmware. Run this first when setting up the hardware.

**What it prints every 2 seconds:**
```
-----------------------------
Lat      : 22.687513
Lng      : 88.373558
Age      : 850 ms
Altitude : 14.20 m
Speed    : 0.12 km/h
UTC Date : 22/03/2026
UTC Time : 14:32:07
Sats     : 8
HDOP     : 0.92
Chars RX : 4821
Sentences: 12
Checksum : 0 failed
```

**Wiring for this sketch:**
```
NEO-6M TX → GPIO16  (ESP32 UART2 RX)
NEO-6M RX → GPIO17  (ESP32 UART2 TX)
NEO-6M VCC → 3.3V
NEO-6M GND → GND
```

**Troubleshooting:**

| Issue | Cause | Fix |
|-------|-------|-----|
| `Chars RX: 0` after 5s | TX/RX wires swapped | Swap GPIO16 ↔ GPIO17 |
| Characters received but no fix | Indoors / blocked sky | Move outside or near window |
| Garbage in Serial Monitor | Wrong baud rate | Confirm GPS module is 9600 baud |
| High `Checksum failed` count | Noisy power supply | Add 100µF cap on GPS VCC pin |

---

## 🌿 Mitigation Recommendations

Dashboard auto-suggests strategies based on zone HRI score:

| Strategy | Cooling Effect | Best For |
|----------|---------------|----------|
| 🌳 **Tree canopy planting** | Reduces temp 3–5°C with 30% cover | Critical / High zones |
| 🏠 **Cool rooftop coating** | Reflective paint cuts surface temp 8°C | High / rooftop zones |
| 🌂 **Shaded pedestrian paths** | Reduces direct exposure risk | High traffic corridors |
| 💧 **Water misting stations** | Evaporative cooling 11am–3pm | Market / commercial areas |
| 🌊 **Urban water features** | Passive cooling via evaporation | Public squares |

---

## 🔮 Future Roadmap

- [ ] Multi-rover fleet — 5–10 rovers for city-wide simultaneous coverage
- [ ] AI / LSTM model — predict heat conditions 24–48 hours ahead
- [ ] Citizen mobile app — residents report high-heat locations manually
- [ ] Solar-powered rover — autonomous operation without charging
- [ ] Municipal GIS integration — decision tools for city planners
- [ ] Infrared surface sensor — measure road and rooftop surface temperatures
- [ ] Weather API fusion — combine with forecast data for predictive alerts

---

## 👥 Team

Built for the **Climate & Urban Future Track — Smart City Hackathon 2026**

---

## 📄 License

MIT License — free to use, modify and distribute with attribution.