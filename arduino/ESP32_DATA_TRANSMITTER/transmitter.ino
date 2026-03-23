// ============================================================
//  URBAN HEAT ROVER — ESP32 #1 (ROVER / TRANSMITTER)
//  FINAL VERSION — TX power reduced to stop base crashing
// ============================================================
//
//  WIRING — ESP32 #1 (ROVER)
//  DHT22:
//    VCC  → 3.3V | GND → GND | DATA → GPIO15 + 10k pullup
//  NEO-6M GPS:
//    VCC  → 3.3V | GND → GND | TX → GPIO16 | RX → GPIO17
//  MPU6050:
//    VCC  → 3.3V | GND → GND | SDA → GPIO21 | SCL → GPIO22 | AD0 → GND
//  MQ-2:   VCC → 5V | GND → GND | AOUT → [10k divider] → GPIO4
//  MQ-7:   VCC → 5V | GND → GND | AOUT → [10k divider] → GPIO36
//  MQ-135: VCC → 5V | GND → GND | AOUT → [10k divider] → GPIO39
//  LoRa RA-02:
//    VCC → 3.3V | GND → GND | SCK → GPIO18 | MISO → GPIO19
//    MOSI → GPIO23 | NSS → GPIO5 | RST → GPIO14 | DIO0 → GPIO2
//  Arduino bridge:
//    GPIO12 TX → Arduino D0 RX
//    GPIO13 RX ← [Level Shifter] ← Arduino D1 TX
// ============================================================

#include <DHT.h>
#include <Wire.h>
#include <MPU6050.h>
#include <TinyGPS++.h>
#include <HardwareSerial.h>
#include <LoRa.h>
#include <SPI.h>
#include <ArduinoJson.h>

// ── Pins ──────────────────────────────────────────────────
#define DHT_PIN           15
#define DHT_TYPE          DHT22
#define GPS_RX_PIN        16
#define GPS_TX_PIN        17
#define GPS_BAUD          9600
#define MQ2_PIN           4
#define MQ7_PIN           36
#define MQ135_PIN         39
#define LORA_SCK          18
#define LORA_MISO         19
#define LORA_MOSI         23
#define LORA_SS           5
#define LORA_RST          14
#define LORA_DIO0         2
#define LORA_FREQ         868E6
#define SAFETY_TILT_LIMIT 30.0
#define MOTOR_STOP_PIN    12

// ── Objects ───────────────────────────────────────────────
DHT dht(DHT_PIN, DHT_TYPE);
MPU6050 mpu;
TinyGPSPlus gps;
HardwareSerial gpsSerial(2);

// ── Globals ───────────────────────────────────────────────
float temperature = 0, humidity = 0;
int   mq2Raw = 0, mq7Raw = 0, mq135Raw = 0;
float co_ppm = 0, aqi = 0;
float tiltX = 0, tiltY = 0;
float latitude = 0, longitude = 0;
bool  gpsValid = false, roverSafe = true;
int   packetCount = 0;
unsigned long lastSend = 0;
const long SEND_INTERVAL = 5000; // increased to 5s for stability

// ── Setup ─────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println(F("\n== URBAN HEAT ROVER — ESP32 #1 FINAL =="));

  dht.begin();
  Serial.println(F("[OK] DHT22"));

  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Serial.println(F("[OK] GPS UART2"));

  Wire.begin(21, 22);
  mpu.initialize();
  Serial.println(mpu.testConnection() ? F("[OK] MPU6050") : F("[WARN] MPU6050 not found"));

  pinMode(MQ2_PIN,        INPUT);
  pinMode(MQ7_PIN,        INPUT);
  pinMode(MQ135_PIN,      INPUT);
  pinMode(MOTOR_STOP_PIN, OUTPUT);
  digitalWrite(MOTOR_STOP_PIN, LOW);
  Serial.println(F("[OK] MQ pins + motor stop pin"));

  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println(F("[ERR] LoRa FAILED — halting"));
    while (true) delay(1000);
  }
  LoRa.setSpreadingFactor(9);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.setTxPower(2);  // MINIMUM power — modules too close, prevents RX overload
  Serial.println(F("[OK] LoRa TX at 868MHz power=10"));

  Serial.println(F("[INFO] 5s MQ warm-up..."));
  delay(5000);
  Serial.println(F("[OK] All ready — transmitting every 5s\n"));
}

// ── Main Loop ─────────────────────────────────────────────
void loop() {
  readGPS();
  readMPU6050();
  checkSafety();

  if (millis() - lastSend >= SEND_INTERVAL) {
    lastSend = millis();
    readDHT22();
    readGasSensors();
    float hri = computeHRI();
    sendLoRaPacket(hri);
  }
  delay(10);
}

// ── Read DHT22 ────────────────────────────────────────────
void readDHT22() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t) && !isnan(h)) {
    temperature = t;
    humidity    = h;
    Serial.printf("[DHT22] %.1fC  %.1f%%\n", temperature, humidity);
  } else {
    Serial.println(F("[DHT22] Read failed — using last value"));
  }
}

// ── Read MQ Sensors ───────────────────────────────────────
void readGasSensors() {
  mq2Raw   = analogRead(MQ2_PIN);
  mq7Raw   = analogRead(MQ7_PIN);
  mq135Raw = analogRead(MQ135_PIN);
  co_ppm   = (mq7Raw   / 4095.0) * 10.0;
  aqi      = (mq135Raw / 4095.0) * 500.0;
  Serial.printf("[GAS] MQ2:%d MQ7:%d CO:%.1fppm MQ135:%d AQI:%.0f\n",
                mq2Raw, mq7Raw, co_ppm, mq135Raw, aqi);
}

// ── Read GPS ──────────────────────────────────────────────
void readGPS() {
  while (gpsSerial.available() > 0) {
    gps.encode(gpsSerial.read());
  }
  if (gps.location.isValid() && gps.location.isUpdated()) {
    latitude  = gps.location.lat();
    longitude = gps.location.lng();
    gpsValid  = true;
  }
}

// ── Read MPU6050 ──────────────────────────────────────────
void readMPU6050() {
  int16_t ax, ay, az, gx, gy, gz;
  mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);
  tiltX = atan2((float)ay, (float)az) * 180.0 / PI;
  tiltY = atan2((float)ax, (float)az) * 180.0 / PI;
}

// ── Safety Check ──────────────────────────────────────────
void checkSafety() {
  bool wasSafe = roverSafe;
  roverSafe = (abs(tiltX) < SAFETY_TILT_LIMIT && abs(tiltY) < SAFETY_TILT_LIMIT);
  if (!roverSafe && wasSafe) {
    Serial.println(F("[SAFETY] TILT! Stopping motors"));
    digitalWrite(MOTOR_STOP_PIN, HIGH);
    delay(100);
    digitalWrite(MOTOR_STOP_PIN, LOW);
  }
  if (roverSafe && !wasSafe) {
    Serial.println(F("[SAFETY] Upright — motors clear"));
  }
}

// ── Heat Risk Index ───────────────────────────────────────
float computeHRI() {
  float tS = constrain((temperature - 25.0) / 25.0 * 10.0, 0, 10);
  float hS = constrain((humidity    - 30.0) / 60.0 * 10.0, 0, 10);
  float aS = constrain(aqi / 50.0,                          0, 10);
  float cS = constrain(co_ppm,                               0, 10);
  float hri = (tS * 0.4f) + (hS * 0.2f) + (aS * 0.3f) + (cS * 0.1f);
  Serial.printf("[HRI] %.1f/10\n", hri);
  return hri;
}

// ── Send LoRa Packet ──────────────────────────────────────
// Use CSV format instead of JSON — much shorter, no parse errors
// Format: id,lat,lon,temp,hum,aqi,co,tx,ty,safe,gps,hri
void sendLoRaPacket(float hri) {
  char payload[90];
  snprintf(payload, sizeof(payload),
    "%d,%.4f,%.4f,%.1f,%.1f,%d,%.1f,%.1f,%.1f,%d,%d,%.1f",
    packetCount++,
    latitude, longitude,
    temperature, humidity,
    (int)aqi, co_ppm,
    tiltX, tiltY,
    roverSafe ? 1 : 0,
    gpsValid  ? 1 : 0,
    hri
  );

  delay(20);              // let SPI bus settle before packet
  LoRa.beginPacket();
  delay(5);               // small gap after beginPacket
  LoRa.print(payload);
  int ok = LoRa.endPacket(false);  // false = blocking mode, waits for TX done

  Serial.printf("[LORA TX] #%d (%d bytes) %s: %s\n",
                packetCount, strlen(payload),
                ok ? "OK" : "FAIL", payload);
}
