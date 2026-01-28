#include <Arduino.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "Audio.h"
#include "FS.h"
#include "LittleFS.h"
#include "message.h"

// --- Configuration ---
#define I2S_LRC       25
#define I2S_BCLK      26
#define I2S_DOUT      22
#define I2S_SD        27 
const int sensorPin = 32;

int alarmThreshold = 50;
unsigned long measInterval = 100;
unsigned long cooldownDuration = 5000;
bool stopRecieving;

struct_message incomingReadings;
Audio audio;

int impulseCount = 0;
int lastSensorStatus = LOW;
unsigned long measStartTime = 0;
unsigned long cooldownStartTime = 0;
bool isCooldown = false;

void readMacAddress(){
  uint8_t baseMac[6];
  esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  if (ret == ESP_OK) {
    Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x\n",
                  baseMac[0], baseMac[1], baseMac[2],
                  baseMac[3], baseMac[4], baseMac[5]);
  } else {
    Serial.println("Failed to read MAC address");
  }
}

// Callback function when data is received
void onDataRecv(const uint8_t * mac, const uint8_t *incomingData, int len) {
  memcpy(&incomingReadings, incomingData, sizeof(incomingReadings));
  
  // Update global variables
  alarmThreshold = incomingReadings.threshold;
  measInterval = incomingReadings.interval;
  cooldownDuration = incomingReadings.cooldown;
  stopRecieving = incomingReadings.wegMitDieFiecher;

  Serial.printf("New Config -> Threshold: %d, Interval: %ld, Cooldown: %ld, Stop: %d \n", 
                alarmThreshold, measInterval, cooldownDuration, stopRecieving);
}

void setup() {
  // Use 115200 to prevent serial buffer bottlenecks causing audio stutter
  Serial.begin(9600);
  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  esp_now_register_recv_cb(esp_now_recv_cb_t(onDataRecv));
  
  pinMode(sensorPin, INPUT);

  Serial.print("[DEFAULT] ESP32 Board MAC Address: ");
  readMacAddress();
  // Set SD_MODE pin
  pinMode(I2S_SD, OUTPUT);
  digitalWrite(I2S_SD, LOW); // Start in shutdown

  if (!LittleFS.begin()) {
    Serial.println("LittleFS Init Failed");
    // If you just changed partitions, you might need to format once:
    // LittleFS.format(); 
    return;
  }

  audio.setPinout(I2S_BCLK, I2S_LRC, I2S_DOUT);
  audio.setVolume(4); 

  measStartTime = millis();
  Serial.println("System Ready...");
}


// Fixed Callback naming - The library expects exactly this signature
void audio_eof_mp3(const char *info) {
  Serial.print("End of file: ");
  Serial.println(info);
  
  digitalWrite(I2S_SD, LOW); // Save power/silence amp
  
  isCooldown = true;
  cooldownStartTime = millis();
}

void handleCooldown() {
  if (millis() - cooldownStartTime >= cooldownDuration) {
        isCooldown = false;
        measStartTime = millis();
        impulseCount = 0;
        Serial.println("Cooldown finished. Ready.");
    }
}

void handleAudioStart() {
    int currentStatus = digitalRead(sensorPin);
    if (currentStatus == HIGH && lastSensorStatus == LOW) {
      impulseCount++;
    }
    lastSensorStatus = currentStatus;

    if (millis() - measStartTime >= measInterval) {
      if (impulseCount >= alarmThreshold) {
        Serial.printf("Starting song! Impulses: %d\n", impulseCount);
        
        // 1. Wake up the amp
        digitalWrite(I2S_SD, HIGH);
        delay(10); // Short delay for amp to stabilize
        
        // 2. Start audio
        bool successful = audio.connecttoFS(LittleFS, "/narrenmarsch.mp3");
        if(!successful) {
          Serial.println("Error: File not found or couldn't open!");
          digitalWrite(I2S_SD, LOW);
        }
      }
      impulseCount = 0;
      measStartTime = millis();
    }
}

void stopRecievingForReal() {
  esp_now_unregister_recv_cb();
  WiFi.mode(WIFI_OFF);
  WiFi.disconnect(true);
}

void loop() {
  audio.loop();
  if (stopRecieving) {
    stopRecievingForReal();
  }
  if (!audio.isRunning() && !isCooldown) {
    handleAudioStart();  
  }
  if (isCooldown) {
    handleCooldown();
  }
}