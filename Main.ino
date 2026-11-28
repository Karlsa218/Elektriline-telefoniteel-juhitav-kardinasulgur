/*
  PROJEKT: Automaatne kardinasulgemine
  Autor: Karl Sander Ruutmann
  Kuupaev: 28.11.2026
  JUHTPLAAT: ESP32

  KOMPONENDID:
  - BH1750 valgusandur
  - BME280 temperatuuriandur
  - 2 x NEMA 17 samm-mootor
  - 2 x A4988 / DRV8825 mootoridraiver
  - Käsitsi juhtimise nupp

  MOOTORID:
  M1 = pimenduskardin
  M2 = privaatsuskardin
*/

// ==================================================
// TEEGID
// ==================================================

#include <Wire.h>
#include <BH1750.h>
#include <Adafruit_BME280.h>
#include <Adafruit_Sensor.h>
#include <AccelStepper.h>

// ==================================================
// ESP32 PINNIDE SEADISTUS
// ==================================================

// I2C andurid
#define SDA_PIN 21
#define SCL_PIN 22

// Käsitsi juhtimise nupp
#define BUTTON_PIN 27

// Mootor 1 - pimenduskardin
#define M1_STEP_PIN 18
#define M1_DIR_PIN 5

// Mootor 2 - privaatsuskardin
#define M2_STEP_PIN 19
#define M2_DIR_PIN 16

// Mootoridraiverite ENABLE
#define ENABLE_PIN 23

// ==================================================
// ANDURID
// ==================================================

BH1750 lightSensor;

Adafruit_BME280 tempSensor;

// ==================================================
// SAMM-MOOTORID
// ==================================================

AccelStepper motor1(
  AccelStepper::DRIVER,
  M1_STEP_PIN,
  M1_DIR_PIN
);

AccelStepper motor2(
  AccelStepper::DRIVER,
  M2_STEP_PIN,
  M2_DIR_PIN
);

// ==================================================
// SEADISTUSED
// ==================================================

// Temperatuuripiir kraadides C
const float TEMP_LIMIT = 25.0;

// Valguspiir luksides
const float LIGHT_LIMIT = 280.0;

// Mootorite liikumisulatuse sammud
// Muuda vastavalt kardinate tegelikule liikumisele
const long M1_STEPS = 4000;
const long M2_STEPS = 4000;

// Mootorite kiirus
const float MOTOR_SPEED = 800.0;

// Mootorite kiirendus
const float MOTOR_ACCEL = 400.0;

// Nupu põrke eemaldamise aeg
const unsigned long DEBOUNCE_TIME = 50;

// Käsitsi režiimi kestus
const unsigned long MANUAL_TIME = 30000;

// Andmete kuvamise intervall
const unsigned long PRINT_INTERVAL = 1000;

// ==================================================
// MUUTUJAD
// ==================================================

bool curtainsClosed = false;

// Käsitsi juhtimise režiim
bool manualMode = false;

unsigned long manualStartTime = 0;

// Nupu olek
bool lastButtonReading = HIGH;
bool stableButtonState = HIGH;

unsigned long lastDebounceTime = 0;

// Andmete kuvamise aeg
unsigned long lastPrintTime = 0;

// Andurite väärtused
float temperature = 0.0;
float lightValue = 0.0;

// Andurite korrasolek
bool bmeOK = false;
bool bhOK = false;

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  Serial.println();
  Serial.println("Kardinaautomaatika käivitub...");

  // I2C käivitamine
  Wire.begin(SDA_PIN, SCL_PIN);

  // Nupu seadistus
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Mootoridraiverite seadistus
  pinMode(ENABLE_PIN, OUTPUT);

  // A4988 / DRV8825:
  // LOW = draiver aktiivne
  digitalWrite(ENABLE_PIN, LOW);

  // BH1750 käivitamine
  bhOK = lightSensor.begin();

  if (bhOK) {
    Serial.println("BH1750 valgusandur leitud.");
  } else {
    Serial.println("BH1750 andurit ei leitud!");
  }

  // BME280 käivitamine
  // Proovitakse aadresse 0x76 ja 0x77
  bmeOK = tempSensor.begin(0x76);

  if (!bmeOK) {
    bmeOK = tempSensor.begin(0x77);
  }

  if (bmeOK) {
    Serial.println("BME280 temperatuuriandur leitud.");
  } else {
    Serial.println("BME280 andurit ei leitud!");
  }

  // Mootor 1 seadistus
  motor1.setMaxSpeed(MOTOR_SPEED);
  motor1.setAcceleration(MOTOR_ACCEL);

  // Mootor 2 seadistus
  motor2.setMaxSpeed(MOTOR_SPEED);
  motor2.setAcceleration(MOTOR_ACCEL);

  // Algpositsioon
  motor1.setCurrentPosition(0);
  motor2.setCurrentPosition(0);

  curtainsClosed = false;

  Serial.println("Süsteem valmis.");
  Serial.println("Automaatreziim aktiivne.");
}

// ==================================================
// LOOP
// ==================================================

void loop() {

  // Mootorite liigutamine
  // run() peab töötama pidevalt
  motor1.run();
  motor2.run();

  // Nupu kontroll
  checkButton();

  // Andurite lugemine
  readSensors();

  // Automaatne juhtimine
  if (!manualMode) {
    automaticControl();
  }

  // Käsitsi režiimi lõpetamine
  if (manualMode &&
      millis() - manualStartTime >= MANUAL_TIME) {

    manualMode = false;

    Serial.println("Käsitsi reziim lõppes.");
    Serial.println("Automaatreziim taastatud.");
  }

  // Andmete kuvamine
  printSensorData();
}

// ==================================================
// ANDURITE LUGEMINE
// ==================================================

void readSensors() {

  if (bmeOK) {
    temperature = tempSensor.readTemperature();
  }

  if (bhOK) {
    lightValue = lightSensor.readLightLevel();
  }
}

// ==================================================
// AUTOMAATNE JUHTIMINE
// ==================================================

void automaticControl() {

  // Kui andurid ei tööta,
  // ei liigutata kardinaid automaatselt
  if (!bmeOK || !bhOK) {
    return;
  }

  // Kui temperatuur ja valgus ületavad piiri,
  // sulguvad kardinad
  if (temperature >= TEMP_LIMIT &&
      lightValue >= LIGHT_LIMIT) {

    closeCurtains();

  } else {

    openCurtains();
  }
}

// ==================================================
// KARDINATE SULGEMINE
// ==================================================

void closeCurtains() {

  if (!curtainsClosed) {

    motor1.moveTo(M1_STEPS);
    motor2.moveTo(M2_STEPS);

    curtainsClosed = true;

    Serial.println("Kardinad sulguvad.");
  }
}

// ==================================================
// KARDINATE AVAMINE
// ==================================================

void openCurtains() {

  if (curtainsClosed) {

    motor1.moveTo(0);
    motor2.moveTo(0);

    curtainsClosed = false;

    Serial.println("Kardinad avanevad.");
  }
}

// ==================================================
// KÄSITSI JUHTIMISE NUPP
// ==================================================

void checkButton() {

  bool reading = digitalRead(BUTTON_PIN);

  // Nupu oleku muutuse tuvastamine
  if (reading != lastButtonReading) {

    lastDebounceTime = millis();
  }

  // Põrke eemaldamine
  if (millis() - lastDebounceTime >
      DEBOUNCE_TIME) {

    // Uus stabiilne olek
    if (reading != stableButtonState) {

      stableButtonState = reading;

      // Nupp vajutati alla
      if (stableButtonState == LOW) {

        // Lülita käsitsi režiim sisse
        manualMode = true;
        manualStartTime = millis();

        // Vaheta kardinate olekut
        if (curtainsClosed) {

          openCurtains();

        } else {

          closeCurtains();
        }

        Serial.println("Käsitsi juhtimine aktiveeritud.");
      }
    }
  }

  lastButtonReading = reading;
}

// ==================================================
// ANDURITE VÄÄRTUSTE KUVAMINE
// ==================================================

void printSensorData() {

  if (millis() - lastPrintTime >= PRINT_INTERVAL) {

    lastPrintTime = millis();

    Serial.println("----------------------");

    if (bmeOK) {
      Serial.print("Temperatuur: ");
      Serial.print(temperature);
      Serial.println(" C");
    } else {
      Serial.println("Temperatuuriandur puudub.");
    }

    if (bhOK) {
      Serial.print("Valgus: ");
      Serial.print(lightValue);
      Serial.println(" lux");
    } else {
      Serial.println("Valgusandur puudub.");
    }

    Serial.print("Kardinad: ");

    if (curtainsClosed) {
      Serial.println("SULETUD");
    } else {
      Serial.println("AVATUD");
    }

    Serial.print("Reziim: ");

    if (manualMode) {
      Serial.println("KASITSI");
    } else {
      Serial.println("AUTOMAATNE");
    }
  }
}
