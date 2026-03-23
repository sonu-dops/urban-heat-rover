// ============================================================
//  URBAN HEAT ROVER — ESP32 #2 (BASE STATION + FIREBASE)
//  LoRa receives from Rover → writes to Firebase → index.html
// ============================================================
//
//  WIRING (unchanged from before):
//    LoRa RA-02: VCC→3.3V GND SCK→18 MISO→19 MOSI→23 NSS→5 RST→14 DIO0→2
//    Add 100uF cap between 3.3V and GND near LoRa module
//
//  LIBRARIES — install ALL in Arduino Library Manager:
//    1. LoRa                  by Sandeep Mistry
//    2. ArduinoJson           by Benoit Blanchon   v6.x
//    3. Firebase ESP Client   by Mobizt           ← NEW ONE
//       Search: "Firebase ESP Client" by Mobizt
//    4. WiFi / WebServer / ESPmDNS  (built-in ESP32)
//
//  FIREBASE SETUP (one-time):
//    1. console.firebase.google.com → open urban-rover-57402
//    2. Build → Realtime Database → Create database → Start in test mode
//    3. Rules tab → paste: {"rules":{".read":true,".write":true}} → Publish
//    4. Copy the database URL shown (use it as FIREBASE_HOST below)
//
// ============================================================

#include <SPI.h>
#include <LoRa.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include <Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// ── EDIT THESE ────────────────────────────────────────────
const char* WIFI_SSID      = "";
const char* WIFI_PASSWORD  = "";
#define FIREBASE_HOST      ""
#define FIREBASE_API_KEY   ""

// ── LoRa pins ─────────────────────────────────────────────
#define LORA_SCK  18
#define LORA_MISO 19
#define LORA_MOSI 23
#define LORA_SS   5
#define LORA_RST  14
#define LORA_DIO0 2
#define LORA_FREQ 868E6

// ── Firebase ──────────────────────────────────────────────
FirebaseData   fbdo;
FirebaseAuth   auth;
FirebaseConfig fbConfig;
bool fbReady       = false;
int  fbWriteCount  = 0;
unsigned long lastFbWrite = 0;
const long FB_INTERVAL    = 3000;  // write every 3s max

// ── Web server (hotspot fallback) ─────────────────────────
WebServer server(80);

// ── Data store ────────────────────────────────────────────
struct RoverData {
  int   id=0; float lat=0,lon=0,temp=0,hum=0,co=0,hri=0,tiltX=0,tiltY=0,snr=0;
  int   aqi=0,mq2=0,rssi=0,totalPkts=0;
  bool  safe=true,gpsValid=false;
  unsigned long lastMs=0;
} latest;

#define MAX_LOG 200
struct LogEntry { String ts; float lat,lon,temp,hum,co,hri; int aqi; };
LogEntry logBuf[MAX_LOG];
int logHead=0, logCount=0;

// ─────────────────────────────────────────────────────────
void initFirebase() {
  fbConfig.api_key      = FIREBASE_API_KEY;
  fbConfig.database_url = FIREBASE_HOST;
  fbConfig.token_status_callback = tokenStatusCallback;
  Firebase.begin(&fbConfig, &auth);
  Firebase.reconnectWiFi(true);
  unsigned long t0 = millis();
  while (!Firebase.ready() && millis()-t0 < 6000) delay(300);
  if (Firebase.ready()) {
    fbReady = true;
    Firebase.RTDB.setString(&fbdo, "/rover/status", "online");
    Serial.println(F("[FB] Firebase connected and ready"));
  } else {
    Serial.println(F("[FB] Firebase not ready — will retry"));
  }
}

void writeToFirebase() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastFbWrite < FB_INTERVAL) return;
  lastFbWrite = millis();
  if (!Firebase.ready()) {
    if (!fbReady) { initFirebase(); return; }
  }
  FirebaseJson j;
  j.set("i",    latest.id);
  j.set("la",   String(latest.lat,  6));
  j.set("lo",   String(latest.lon,  6));
  j.set("t",    String(latest.temp, 1));
  j.set("h",    String(latest.hum,  1));
  j.set("a",    latest.aqi);
  j.set("c",    String(latest.co,   1));
  j.set("m",    latest.mq2);
  j.set("tx",   String(latest.tiltX,1));
  j.set("ty",   String(latest.tiltY,1));
  j.set("s",    latest.safe     ? 1 : 0);
  j.set("g",    latest.gpsValid ? 1 : 0);
  j.set("r",    String(latest.hri,  1));
  j.set("rssi", latest.rssi);
  j.set("snr",  String(latest.snr,  1));
  j.set("pkts", latest.totalPkts);
  j.set("ts",   String(millis()/1000));

  // /rover/latest — dashboard listens here (live update)
  if (Firebase.RTDB.setJSON(&fbdo, "/rover/latest", &j)) {
    fbWriteCount++;
    Serial.printf("[FB] /rover/latest written (#%d)\n", fbWriteCount);
  } else {
    Serial.printf("[FB] Write failed: %s\n", fbdo.errorReason().c_str());
  }
  // /rover/readings — history log
  Firebase.RTDB.pushJSON(&fbdo, "/rover/readings", &j);
}

void receiveLoRa() {
  int pktSize = LoRa.parsePacket();
  if (pktSize == 0) return;

  unsigned long t0 = millis();
  while (LoRa.available() < pktSize && millis()-t0 < 200) delayMicroseconds(100);

  String raw = "";
  raw.reserve(pktSize+4);
  while (LoRa.available()) raw += (char)LoRa.read();

  // Strip leading garbage
  int start = 0;
  while (start < (int)raw.length() && !isDigit(raw[start])) start++;
  if (start > 0) { Serial.printf("[WARN] Stripped %d bytes\n",start); raw=raw.substring(start); }

  // Find valid CSV start
  for (int i=0; i<(int)raw.length()-10; i++) {
    if (isDigit(raw[i])) {
      int j=i; while(j<(int)raw.length()&&isDigit(raw[j]))j++;
      if (j<(int)raw.length()&&raw[j]==',') { if(i>0)raw=raw.substring(i); break; }
    }
  }
  for (int i=0; i<(int)raw.length(); i++) if(raw[i]<32||raw[i]>126) raw[i]=' ';
  raw.trim();

  int rssi = LoRa.packetRssi();
  float snr = LoRa.packetSnr();
  Serial.printf("[LORA RX] %d bytes  RSSI:%d  SNR:%.1f\n", pktSize, rssi, (double)snr);
  Serial.printf("[PAYLOAD] %s\n", raw.c_str());

  int id,aqi,safeF,gpsF; float lat,lon,temp,hum,co,tx,ty,hri;
  int parsed = sscanf(raw.c_str(), "%d,%f,%f,%f,%f,%d,%f,%f,%f,%d,%d,%f",
    &id,&lat,&lon,&temp,&hum,&aqi,&co,&tx,&ty,&safeF,&gpsF,&hri);

  if (parsed < 12) {
    Serial.printf("[ERR] Only %d fields — raw: %s\n", parsed, raw.c_str());
    return;
  }

  latest.id=id; latest.lat=lat; latest.lon=lon;
  latest.temp=temp; latest.hum=hum; latest.aqi=aqi;
  latest.co=co; latest.tiltX=tx; latest.tiltY=ty;
  latest.safe=(safeF==1); latest.gpsValid=(gpsF==1);
  latest.hri=hri; latest.rssi=rssi; latest.snr=snr;
  latest.totalPkts++; latest.lastMs=millis();

  logBuf[logHead]={String(millis()/1000)+"s",lat,lon,temp,hum,co,hri,aqi};
  logHead=(logHead+1)%MAX_LOG; if(logCount<MAX_LOG)logCount++;

  Serial.printf("[OK] T:%.1fC H:%.1f%% AQI:%d CO:%.1f HRI:%.1f GPS:%s Pkts:%d\n",
    temp,hum,aqi,co,hri,gpsF?"YES":"NO",latest.totalPkts);

  writeToFirebase();
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println(F("\n== URBAN HEAT BASE + FIREBASE =="));

  SPI.begin(LORA_SCK,LORA_MISO,LORA_MOSI,LORA_SS);
  LoRa.setPins(LORA_SS,LORA_RST,LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) { Serial.println(F("[ERR] LoRa FAILED")); while(true)delay(1000); }
  LoRa.setSpreadingFactor(9);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  Serial.println(F("[OK] LoRa RX 868MHz"));

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP("HeatRover","heatrover123");
  Serial.println(F("[AP] HeatRover / heatrover123 → http://192.168.4.1"));

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print(F("[WIFI] Connecting for Firebase"));
  int tries=0;
  while (WiFi.status()!=WL_CONNECTED && tries<40) { delay(500); Serial.print("."); tries++; }
  if (WiFi.status()==WL_CONNECTED) {
    Serial.printf("\n[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
    initFirebase();
  } else {
    Serial.println(F("\n[WIFI] No internet — Firebase off, local AP works"));
  }

  if (MDNS.begin("heatrover")) Serial.println(F("[mDNS] http://heatrover.local"));

  server.on("/", [](){
    server.send(200,"text/plain",
      "Urban Heat Rover Base\nPackets:"+String(latest.totalPkts)+
      "\nTemp:"+String(latest.temp,1)+"C\nHRI:"+String(latest.hri,1)+
      "\nGPS:"+(latest.gpsValid?"YES":"NO")+
      "\nFirebase writes:"+String(fbWriteCount)+
      "\nDashboard: https://urban-rover-57402.web.app");
  });

  server.on("/data", [](){
    StaticJsonDocument<400> doc;
    doc["i"]=latest.id; doc["la"]=String(latest.lat,6); doc["lo"]=String(latest.lon,6);
    doc["t"]=String(latest.temp,1); doc["h"]=String(latest.hum,1); doc["a"]=latest.aqi;
    doc["c"]=String(latest.co,1); doc["m"]=latest.mq2;
    doc["tx"]=String(latest.tiltX,1); doc["ty"]=String(latest.tiltY,1);
    doc["s"]=latest.safe?1:0; doc["g"]=latest.gpsValid?1:0;
    doc["r"]=String(latest.hri,1); doc["rssi"]=latest.rssi;
    doc["snr"]=String(latest.snr,1); doc["pkts"]=latest.totalPkts; doc["fbw"]=fbWriteCount;
    String out; serializeJson(doc,out);
    server.sendHeader("Access-Control-Allow-Origin","*");
    server.send(200,"application/json",out);
  });

  server.on("/export/csv", [](){
    String csv="timestamp,lat,lon,temp,humidity,aqi,co,hri\n";
    for(int i=0;i<logCount;i++){
      int idx=(logHead-logCount+i+MAX_LOG)%MAX_LOG;
      csv+=logBuf[idx].ts+","+String(logBuf[idx].lat,6)+","+String(logBuf[idx].lon,6)+","+
           String(logBuf[idx].temp,1)+","+String(logBuf[idx].hum,1)+","+
           String(logBuf[idx].aqi)+","+String(logBuf[idx].co,2)+","+String(logBuf[idx].hri,1)+"\n";
    }
    server.send(200,"text/csv",csv);
  });

  server.begin();
  Serial.println(F("[OK] Ready — waiting for LoRa packets\n"));
}

void loop() {
  receiveLoRa();
  server.handleClient();
  yield();
}
