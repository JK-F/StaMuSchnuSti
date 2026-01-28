#include <esp_now.h>
#include <WiFi.h>
#include "message.h"

// REPLACE WITH YOUR RECEIVER'S MAC ADDRESS
uint8_t receiverAddress[] = {0x14, 0x33, 0x5c, 0x48, 0x1b, 0xac};

struct_message myData;
esp_now_peer_info_t peerInfo;

void setup() {
  Serial.begin(9600);
  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  // Register peer
  memcpy(peerInfo.peer_addr, receiverAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  }

  // Set the values you want to send
  myData.threshold = 50;
  myData.interval = 100;
  myData.cooldown = 5000;
  myData.wegMitDieFiecher = false;
}

void loop() {
  // Example: Send values every 10 seconds or on vibration trigger
  esp_err_t result = esp_now_send(receiverAddress, (uint8_t *) &myData, sizeof(myData));
  
  if (result == ESP_OK) {
    Serial.println("Sent with success");
  } else {
    Serial.println("Error sending the data");
  }
  delay(10000);
}