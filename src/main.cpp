#include <Arduino.h>
#include <DHT.h>

// --- IRremoteESP8266 ---
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <ir_LG.h>
#include <IRutils.h>  // for toString() helpers

// ===== Pins =====
#define DHTPIN 4
#define DHTTYPE DHT22
#define IR_PIN 7   // LED+resistor here (represents IR output in Wokwi)

DHT dht(DHTPIN, DHTTYPE);
IRLgAc ac(IR_PIN);   // LG AC protocol sender

// ===== Control settings =====
const float SETPOINT_C = 26.0;   // target room temp
const float HYST_C     = 0.8;    // hysteresis band

const unsigned long READ_PERIOD_MS = 2000;   // DHT22 safe polling
const unsigned long MIN_SEND_MS    = 15000;  // don't send too often

bool acOn = false;
unsigned long lastReadMs = 0;
unsigned long lastSendMs = 0;

void printAcState() {
  Serial.println("----- LG AC IR STATE (encoded frame) -----");
  Serial.println(ac.toString());   // human-readable state frame
  Serial.println("-----------------------------------------");
}

// helper: send current AC state (rate-limited)
void sendAcState(const char* reason) {
  unsigned long now = millis();
  if (now - lastSendMs < MIN_SEND_MS) {
    Serial.println("IR_SEND skipped (rate limit)");
    return;
  }
  lastSendMs = now;

  Serial.print("IR_SEND (LG): ");
  Serial.println(reason);

  // Print what will be encoded/sent
  printAcState();

  // Send the IR waveform (38kHz modulated) out on IR_PIN
  ac.send();
}

void setup() {
  Serial.begin(115200);
  delay(200);

  dht.begin();

  // IR init + default AC config
  ac.begin();
  ac.setMode(kLgAcCool);
  ac.setFan(kLgAcFanAuto);
  ac.setTemp((uint8_t)SETPOINT_C);

  Serial.println("=== DHT22 -> LG AC (IRremoteESP8266) start ===");
  Serial.print("SETPOINT=");
  Serial.print(SETPOINT_C);
  Serial.print("C, HYST=");
  Serial.print(HYST_C);
  Serial.println("C");
  Serial.println("Note: AC remotes send a full state frame (not a single fixed hex).");
}

void loop() {
  unsigned long now = millis();
  if (now - lastReadMs < READ_PERIOD_MS) return;
  lastReadMs = now;

  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (isnan(t) || isnan(h)) {
    Serial.println("DHT22 read failed!");
    return;
  }

  Serial.print("Temp: ");
  Serial.print(t, 1);
  Serial.print(" C | Humidity: ");
  Serial.print(h, 1);
  Serial.print(" % | AC=");
  Serial.println(acOn ? "ON" : "OFF");

  float upper = SETPOINT_C + HYST_C; // turn ON above this
  float lower = SETPOINT_C - HYST_C; // turn OFF below this

  if (!acOn && t >= upper) {
    acOn = true;
    ac.on();
    ac.setMode(kLgAcCool);
    ac.setFan(kLgAcFanAuto);
    ac.setTemp((uint8_t)SETPOINT_C);
    sendAcState("TEMP_HIGH -> TURN_ON");
  } else if (acOn && t <= lower) {
    acOn = false;
    ac.off();
    sendAcState("TEMP_LOW -> TURN_OFF");
  }
}