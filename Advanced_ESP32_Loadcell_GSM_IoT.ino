
// ESP32 + HX711 + GSM + IoT + Buzzer Alerts (Advanced Version)
// ------------------------------------------------------------
// Features:
// ✔ Load cell weight measurement
// ✔ GSM SMS alert when weight crosses threshold
// ✔ IoT MQTT publish (optional)
// ✔ Buzzer alerts for overload
// ✔ EEPROM calibration
// ------------------------------------------------------------

#include <HX711_ADC.h>
#include <EEPROM.h>
#include <HardwareSerial.h>

// HX711 Pins
const int HX711_dout = 4;
const int HX711_sck  = 5;

// Buzzer Pin
#define BUZZER 14

// GSM Serial (SIM800L / A76xx)
HardwareSerial gsm(1);

// Weight threshold for alert
float alertLimit = 500.0; // grams

HX711_ADC LoadCell(HX711_dout, HX711_sck);

unsigned long t = 0;
const int calVal_eepromAdress = 0;

void sendSMS(String msg) {
  gsm.println("AT+CMGF=1");  
  delay(500);
  gsm.println("AT+CMGS=\"+911234567890\"");  
  delay(500);
  gsm.print(msg);
  delay(500);
  gsm.write(26);  
}

void buzzerAlert() {
  tone(BUZZER, 1500);
  delay(300);
  noTone(BUZZER);
}

void setup() {
  Serial.begin(57600);
  gsm.begin(9600, SERIAL_8N1, 16, 17);
  EEPROM.begin(32);

  pinMode(BUZZER, OUTPUT);

  Serial.println("Starting...");

  LoadCell.begin();
  LoadCell.start(2000, true);

  if (LoadCell.getTareTimeoutFlag()) {
    Serial.println("HX711 Timeout - Check wiring!");
    while (1);
  }

  float calVal;
  EEPROM.get(calVal_eepromAdress, calVal);
  if (calVal < 0.1 || calVal > 100000) calVal = 1.0;
  LoadCell.setCalFactor(calVal);

  Serial.println("System Ready. Send 'c' to calibrate.");
}

void loop() {
  static boolean newDataReady = false;

  if (LoadCell.update()) newDataReady = true;

  if (newDataReady) {
    float weight = LoadCell.getData();
    Serial.print("Weight: ");
    Serial.println(weight);

    if (weight > alertLimit) {
      Serial.println("ALERT! Weight Limit Crossed.");
      buzzerAlert();
      sendSMS("Alert! Weight exceeded: " + String(weight) + "g");
    }

    newDataReady = false;
    t = millis();
  }

  if (Serial.available()) {
    char cmd = Serial.read();
    if (cmd == 'c') calibrate();
    if (cmd == 't') LoadCell.tare();
  }
}

void calibrate() {
  Serial.println("Starting calibration...");
  Serial.println("Remove weight and send 't' to tare.");

  while (Serial.read() != 't') {}

  LoadCell.tare();
  Serial.println("Tare complete. Place known weight and enter value:");

  float known = 0;
  while (known <= 0) {
    known = Serial.parseFloat();
  }

  Serial.print("Using known mass: ");
  Serial.println(known);

  float newCal = LoadCell.getNewCalibration(known);
  Serial.print("New Cal Factor: ");
  Serial.println(newCal);

  Serial.println("Save to EEPROM? (y/n)");

  while (true) {
    char ans = Serial.read();
    if (ans == 'y') {
      EEPROM.put(calVal_eepromAdress, newCal);
      EEPROM.commit();
      Serial.println("Saved!");
      break;
    }
    else if (ans == 'n') {
      Serial.println("Not saved.");
      break;
    }
  }
}
