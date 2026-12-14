#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <LedControl.h>
#include "secrets.h"

#define SOUND_PIN 21
LedControl lc = LedControl(23, 18, 5, 1); // DIN, CLK, CS, jumlah modul

// Topic unik berbasis NIM 3312501065
const char* TOPIC_SUARA = "polibatam/if316/3312501065/suara";
const char* TOPIC_LED   = "polibatam/if316/3312501065/led";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

byte bintang[8] = {
  0b10011001, 0b01011010, 0b00111100, 0b11111111,
  0b11111111, 0b00111100, 0b01011010, 0b10011001
};

volatile int nPulsa = 0;
volatile bool nyala = false;
bool manual = false;
int jumlah = 0;
unsigned long tNyala = 0;
const unsigned long LAMA_NYALA = 1000;

void IRAM_ATTR isrSuara() {
  if (!nyala) {
    nPulsa++;
    nyala = true;
  }
}

void tampilBintang() {
  lc.shutdown(0, false);
  for (int b = 0; b < 8; b++) {
    lc.setRow(0, b, bintang[b]);
  }
}

void padam() {
  lc.clearDisplay(0);
  lc.shutdown(0, true);
}

// Dipanggil otomatis saat ada pesan masuk pada topic yang di-subscribe
void onPesan(char* topic, byte* payload, unsigned int len) {
  String pesan = "";
  for (unsigned int i = 0; i < len; i++) {
    pesan += (char)payload[i];
  }
  pesan.trim();

  Serial.printf("Perintah masuk [%s]: %s\n", topic, pesan.c_str());

  if (pesan == "STAR") {
    manual = true;
    tampilBintang();
  } else if (pesan == "OFF") {
    manual = false;
    padam();
  }
}

void konekMQTT() {
  while (!mqtt.connected()) {
    String id = "esp32-" + String(random(0xffff), HEX);
    Serial.print("Menghubungkan ke broker MQTT privat...");
    if (mqtt.connect(id.c_str(), MQTT_USER, MQTT_PASS)) {
      mqtt.subscribe(TOPIC_LED);
      Serial.println(" tersambung!");
    } else {
      Serial.print(" gagal (rc=");
      Serial.print(mqtt.state());
      Serial.println("), coba lagi...");
      delay(1000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(SOUND_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(SOUND_PIN), isrSuara, RISING);

  lc.setIntensity(0, 8);
  padam();

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Konek WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.print("\nIP ESP32: ");
  Serial.println(WiFi.localIP());

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(onPesan);
}

void loop() {
  if (!mqtt.connected()) {
    konekMQTT();
  }
  mqtt.loop();

  if (nPulsa != jumlah) {
    jumlah = nPulsa;
    tNyala = millis();
    tampilBintang();

    String body = "{\"suara\":true,\"jumlah\":" + String(jumlah) + "}";
    mqtt.publish(TOPIC_SUARA, body.c_str());
    Serial.printf("Publish -> %s\n", body.c_str());
  }

  if (nyala && nPulsa == jumlah && millis() - tNyala >= LAMA_NYALA) {
    if (!manual) {
      padam();
    }
    delay(200);
    nyala = false;
  }
}