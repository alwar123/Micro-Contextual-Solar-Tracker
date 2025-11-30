#define BLYNK_TEMPLATE_ID "YOUR_TEMPLATE_ID"
#define BLYNK_DEVICE_NAME "SolarTracker"
#define BLYNK_AUTH_TOKEN   "YOUR_TOKEN"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <Servo.h>
#include <EEPROM.h>

// -------- PIN CONFIG --------
#define SERVO_PIN D4
#define S0 D5
#define S1 D6
#define S2 D7
#define ANALOG_PIN A0

Servo panel;

// ---------- VARIABLES ----------
int currentAngle = 90;
int hourAngle[24];       
unsigned long lastScan = 0;

// ---------- BLYNK ----------
char ssid[] = "YourWiFi";
char pass[] = "YourPassword";

// ---------- CD4051 SELECT ----------
void selectChannel(int ch) {
  digitalWrite(S0, ch & 1);
  digitalWrite(S1, (ch >> 1) & 1);
  digitalWrite(S2, (ch >> 2) & 1);
  delay(3);
}

// ---------- SENSOR READ ----------
int readLDR(int channel) {
  selectChannel(channel);
  delay(5);
  return analogRead(ANALOG_PIN);
}

float readACS() {
  selectChannel(2);
  delay(5);

  int raw = analogRead(ANALOG_PIN);
  float voltage = (raw / 1023.0) * 3.3;
  float current = (voltage - 2.5) / 0.185;

  if (current < 0) current = 0.0;
  return current;
}

// ---------- EEPROM ----------
void saveMemory() {
  for (int i = 0; i < 24; i++) {
    EEPROM.write(i, hourAngle[i]);
  }
  EEPROM.commit();
}

void loadMemory() {
  for (int i = 0; i < 24; i++) {
    hourAngle[i] = EEPROM.read(i);
    if (hourAngle[i] < 0 || hourAngle[i] > 180) hourAngle[i] = 90;
  }
}

// ---------- SERVO SLOW MOVE ----------
void slowMove(int target) {
  int step = (target > currentAngle) ? 1 : -1;

  while (currentAngle != target) {
    currentAngle += step;
    panel.write(currentAngle);
    delay(20);
  }
}

// ---------- MICRO SCAN ----------
void microScan() {
  int hourNow = (millis() / 1000 / 60) % 24;

  int bestAngle = currentAngle;
  float bestPower = 0;

  for (int ang = currentAngle - 15; ang <= currentAngle + 15; ang += 5) {
    if (ang < 0 || ang > 180) continue;

    slowMove(ang);
    delay(500);

    float p = readACS();
    if (p > bestPower) {
      bestPower = p;
      bestAngle = ang;
    }
  }

  hourAngle[hourNow] = bestAngle;
  saveMemory();

  slowMove(bestAngle);

  Blynk.virtualWrite(V3, bestAngle);
  Blynk.virtualWrite(V1, bestPower);
  Blynk.virtualWrite(V4, hourNow);
}

// ---------- SETUP ----------
void setup() {
  Serial.begin(115200);

  pinMode(S0, OUTPUT);
  pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT);

  EEPROM.begin(512);
  loadMemory();

  panel.attach(SERVO_PIN);
  slowMove(currentAngle);

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
}

// ---------- LOOP ----------
void loop() {
  Blynk.run();

  int hourNow = (millis() / 1000 / 60) % 24;

  slowMove(hourAngle[hourNow]);

  int l1 = readLDR(0);
  int l2 = readLDR(1);
  float p = readACS();

  Blynk.virtualWrite(V0, (l1 + l2) / 2);
  Blynk.virtualWrite(V1, p);
  Blynk.virtualWrite(V3, currentAngle);

  if (millis() - lastScan > 30UL * 60UL * 1000UL) {
    lastScan = millis();
    microScan();
  }
}
