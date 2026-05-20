#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <ArduinoOTA.h>
#include "credentials.h"


WiFiClient client;

//const char* SERVER = "http://192.168.1.8:5000";  // pruebas locales
const char* SERVER = "http://4.222.233.225:5000";

const int PIN_LDR    = A0;
const int PIN_BUZZER = D5;
const int PIN_LED    = 2;

int delayMs = 500;

// ---- REDES ----
struct Red { const char* ssid; const char* pass; };
Red redes[] = {
 {WIFI_SSID,  WIFI_PASSWORD},
{WIFI_SSID2, WIFI_PASSWORD2}
};

void conectarWiFi() {
  while (true) {
    for (int i = 0; i < sizeof(redes) / sizeof(redes[0]); i++) {
      Serial.print("Intentando: ");
      Serial.println(redes[i].ssid);
      WiFi.begin(redes[i].ssid, redes[i].pass);
      int intentos = 0;
      while (WiFi.status() != WL_CONNECTED && intentos < 20) {
        delay(500);
        Serial.print(".");
        intentos++;
      }
      if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\nConectado a: " + String(redes[i].ssid));
        Serial.println("IP: " + WiFi.localIP().toString());
        return;
      }
      WiFi.disconnect();
      delay(500);
    }
    Serial.println("Sin red — reintentando en 5s...");
    delay(5000);
  }
}

// ---- MELODÍA ----
struct Nota { int freq; int dur; };
Nota melodia[] = {
  {659, 150}, {659, 150}, {0, 75},
  {659, 150}, {0, 75},    {523, 150},
  {659, 150}, {0, 75},    {784, 300},
  {0, 300},   {392, 300},
};

void tocarMelodia() {
  for (int i = 0; i < sizeof(melodia) / sizeof(melodia[0]); i++) {
    if (melodia[i].freq == 0) noTone(PIN_BUZZER);
    else tone(PIN_BUZZER, melodia[i].freq);
    delay(melodia[i].dur);
  }
  noTone(PIN_BUZZER);
}

// ---- SETUP ----
void setup() {
  Serial.begin(9600);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED, HIGH);
  noTone(PIN_BUZZER);

  conectarWiFi();

  ArduinoOTA.setHostname("esp8266-fede");
  ArduinoOTA.begin();
  Serial.println("OTA listo");

  tocarMelodia();
}

// ---- ENVIAR DATOS ----
void enviarDatos(int valorLDR) {
  HTTPClient http;
  http.begin(client, String(SERVER) + "/datos");
  http.addHeader("Content-Type", "application/json");
  String payload = "{\"ldr\":" + String(valorLDR) + "}";
  int code = http.POST(payload);
  Serial.println("POST /datos → HTTP " + String(code));
  http.end();
}

// ---- INSTRUCCIONES ----
void ejecutarInstruccion() {
  HTTPClient http;
  http.begin(client, String(SERVER) + "/instrucciones");
  int code = http.GET();
  if (code == 200) {
    String response = http.getString();
    Serial.println("GET /instrucciones → " + response);
    StaticJsonDocument<128> doc;
    deserializeJson(doc, response);
    const char* buzzer = doc["buzzer"];
    int freq       = doc["freq"]     | 0;
    int nuevoDelay = doc["delay_ms"] | delayMs;
    delayMs = nuevoDelay;
    if (strcmp(buzzer, "on") == 0 && freq > 0) {
      tone(PIN_BUZZER, freq);
      delay(delayMs / 3);
      tone(PIN_BUZZER, 0);
      delay(delayMs / 3);
      digitalWrite(PIN_LED, LOW);
      Serial.println("BUZZER ON @ " + String(freq) + "Hz  próximo ciclo en " + String(delayMs) + "ms");
    } else {
      noTone(PIN_BUZZER);
      digitalWrite(PIN_LED, HIGH);
      Serial.println("BUZZER OFF  próximo ciclo en " + String(delayMs) + "ms");
    }
  } else {
    noTone(PIN_BUZZER);
    digitalWrite(PIN_LED, HIGH);
    Serial.println("Error HTTP: " + String(code) + " → silencio");
  }
  http.end();
}

// ---- LOOP ----
void loop() {
  ArduinoOTA.handle();
  int valorLDR = analogRead(PIN_LDR);
  Serial.println("LDR: " + String(valorLDR));
  enviarDatos(valorLDR);
  ejecutarInstruccion();
  delay(delayMs);
}