#include <Arduino.h>
#include <TinyGPSPlus.h>
#include <HardwareSerial.h>

// ── Pin config ──────────────────────────────────────────────
#define GPS_RX_PIN  16   // ESP32 RX2 ← NEO-6M TX
#define GPS_TX_PIN  17   // ESP32 TX2 → NEO-6M RX
#define GPS_BAUD    9600

TinyGPSPlus gps;
HardwareSerial gpsSerial(2);   // UART2

// ── Setup ────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n=== NEO-6M GPS Test ===");
  Serial.println("Waiting for satellite fix...\n");

  gpsSerial.begin(GPS_BAUD, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
}

// ── Main loop ────────────────────────────────────────────────
void loop() {
  // Feed all available GPS bytes into TinyGPS++
  while (gpsSerial.available() > 0) {
    char c = gpsSerial.read();
    gps.encode(c);
  }

  // Print a status block every 2 seconds
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint >= 2000) {
    lastPrint = millis();
    printGPSStatus();
  }
}

// ── Status printer ───────────────────────────────────────────
void printGPSStatus() {
  Serial.println("-----------------------------");

  // ── Location
  if (gps.location.isValid()) {
    Serial.printf("Lat      : %.6f\n", gps.location.lat());
    Serial.printf("Lng      : %.6f\n", gps.location.lng());
    Serial.printf("Age      : %lu ms\n", gps.location.age());
  } else {
    Serial.println("Location : INVALID (no fix yet)");
  }

  // ── Altitude
  if (gps.altitude.isValid()) {
    Serial.printf("Altitude : %.2f m\n", gps.altitude.meters());
  } else {
    Serial.println("Altitude : INVALID");
  }

  // ── Speed
  if (gps.speed.isValid()) {
    Serial.printf("Speed    : %.2f km/h\n", gps.speed.kmph());
  } else {
    Serial.println("Speed    : INVALID");
  }

  // ── Date & Time (UTC)
  if (gps.date.isValid() && gps.time.isValid()) {
    Serial.printf("UTC Date : %02d/%02d/%04d\n",
                  gps.date.day(), gps.date.month(), gps.date.year());
    Serial.printf("UTC Time : %02d:%02d:%02d\n",
                  gps.time.hour(), gps.time.minute(), gps.time.second());
  } else {
    Serial.println("DateTime : INVALID");
  }

  // ── Satellites & HDOP
  Serial.printf("Sats     : %u\n", gps.satellites.value());
  if (gps.hdop.isValid()) {
    Serial.printf("HDOP     : %.2f\n", gps.hdop.hdop());
  }

  // ── Sanity check — are we even receiving NMEA sentences?
  Serial.printf("Chars RX : %lu\n", gps.charsProcessed());
  Serial.printf("Sentences: %lu\n", gps.sentencesWithFix());
  Serial.printf("Checksum : %lu failed\n", gps.failedChecksum());

  if (gps.charsProcessed() < 10 && millis() > 5000) {
    Serial.println("\n⚠ WARNING: No data from GPS — check TX/RX wiring!");
  }

  Serial.println();
}