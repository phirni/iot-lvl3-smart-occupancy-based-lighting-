#include <WiFi.h>
#include <PubSubClient.h>

// ── Pins ─────────────────────────────
#define PIR_PIN    13
#define LED_R      25
#define LED_G      26
#define LED_B      27

// ── Settings ─────────────────────────
#define KEEP_ON_MS 3000

// ── WiFi & MQTT ─────────────────────
const char* WIFI_SSID   = "Wokwi-GUEST";
const char* WIFI_PASS   = "";

const char* MQTT_BROKER = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;
const char* MQTT_CLIENT = "esp32-adya-001";

// Topics (UPDATED)
const char* TOPIC_MOTION  = "home/adya/motion";
const char* TOPIC_LIGHT   = "home/adya/light/state";
const char* TOPIC_CMD     = "home/adya/light/cmd";   // NEW name

// ── State ───────────────────────────
bool motionActive   = false;
bool lightOn        = false;
bool remoteOverride = false;

unsigned long lastMotion = 0;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// ── LED Control ─────────────────────
void setColor(int r, int g, int b) {
  ledcWrite(LED_R, r);
  ledcWrite(LED_G, g);
  ledcWrite(LED_B, b);
}

void ledOff() {
  setColor(0, 0, 0);
}

void applyRandomColor() {
  int mode = random(0, 4);
  switch (mode) {
    case 0: setColor(0, 0, 255); break;     // Night
    case 1: setColor(180, 210, 255); break; // Morning
    case 2: setColor(255, 220, 50); break;  // Afternoon
    case 3: setColor(255, 100, 10); break;  // Evening
  }
}

// ── MQTT Callback ───────────────────
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }

  Serial.println("[MQTT] Received: " + msg);

  if (String(topic) == TOPIC_CMD) {
    if (msg == "ON") {
      remoteOverride = true;
      lightOn = true;
      applyRandomColor();
      mqtt.publish(TOPIC_LIGHT, "ON");
      Serial.println("[REMOTE] Light Forced ON");
    }
    else if (msg == "OFF") {
      remoteOverride = false;
      lightOn = false;
      ledOff();
      mqtt.publish(TOPIC_LIGHT, "OFF");
      Serial.println("[REMOTE] Light Forced OFF");
    }
  }
}

// ── WiFi Connect ────────────────────
void connectWiFi() {
  Serial.print("[WiFi] Connecting...");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n[WiFi] Connected!");
}

// ── MQTT Connect ────────────────────
void connectMQTT() {
  while (!mqtt.connected()) {
    Serial.print("[MQTT] Connecting...");
    if (mqtt.connect(MQTT_CLIENT)) {
      Serial.println(" connected!");
      mqtt.subscribe(TOPIC_CMD);
    } else {
      Serial.println(" failed, retrying...");
      delay(3000);
    }
  }
}

// ── Setup ───────────────────────────
void setup() {
  Serial.begin(115200);
  pinMode(PIR_PIN, INPUT);

  ledcAttach(LED_R, 5000, 8);
  ledcAttach(LED_G, 5000, 8);
  ledcAttach(LED_B, 5000, 8);

  randomSeed(analogRead(34));
  ledOff();

  connectWiFi();

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);
  connectMQTT();
}

// ── Loop ────────────────────────────
void loop() {

  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  unsigned long now = millis();
  int pir = digitalRead(PIR_PIN);

  // ── Motion Logic ─────────────────
  if (pir == HIGH) {
    if (!motionActive) {
      motionActive = true;
      Serial.println("[EVENT] Motion detected");
      mqtt.publish(TOPIC_MOTION, "1");
    }
    lastMotion = now;
  } else {
    if (motionActive) {
      motionActive = false;
      Serial.println("[EVENT] Motion stopped");
      mqtt.publish(TOPIC_MOTION, "0");
    }
  }

  bool keepOn = (now - lastMotion < KEEP_ON_MS);

  // ── Final Decision ───────────────
  bool turnOn = (motionActive || keepOn) || remoteOverride;

  // ── LED Control ─────────────────
  if (turnOn) {
    if (!lightOn) {
      lightOn = true;
      Serial.println("[ACTION] Light ON");
      mqtt.publish(TOPIC_LIGHT, "ON");
      applyRandomColor();
    }
  } else {
    if (lightOn) {
      lightOn = false;
      Serial.println("[ACTION] Light OFF");
      mqtt.publish(TOPIC_LIGHT, "OFF");
    }
    ledOff();
  }

  delay(100);
}