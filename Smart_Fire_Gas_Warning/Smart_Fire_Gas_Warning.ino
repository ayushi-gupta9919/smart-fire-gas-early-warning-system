#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>

//--- Display setup 
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// pin definitions 
#define DHTPIN 2
#define DHTTYPE DHT11
#define MQ135_PIN A0
#define LED_RED_1 6
#define LED_RED_2 7
#define BUZZER_PIN 8

DHT dht(DHTPIN, DHTTYPE);

// finite dtate machine (FSM)
enum SystemState { STATE_SAFE, STATE_WARNING, STATE_EMERGENCY};
SystemState currentState = STATE_SAFE;

//moving average filter 
const int FILTER_SIZE = 5;
int gasBuffer[FILTER_SIZE];
int filterIndex = 0;

// calibration & RAte -of - rise variables
int gasBaseline = 0;
float prevTemp = 25.0;
int preGas = 0;
unsigned long lastSampleTime = 0;
unsigned long lastBuzzerToggle = 0;
bool buzzerState = false;

//detection threshold (tuen if needed during testing )
const int GAS_WARN_OFFSET  = 45; // MEANS +45 ABOVE ROOM BASELINE -> WARNING
const int GAS_EMERG_OFFSET = 110; // MEANS +110 ABOVE ROOM BASELINE -> EMERGENCY
const int GAS_RATE_SPIKE = 25; // SUDDEN JUMP OF + 25 IN 1 SEC -> EARLY WARNING 
const float TEMP_WARN_LIMIT = 40.0; // DEGREE CELCIUS  
const float TEMP_EMERG_LIMIT = 50.0;
const float TEMP_RATE_SPIKE = 2.0; // SUDDEN JUMP OF +2.0 -> EARLY WARNING

void setup() {
  Serial.begin(9600);
  dht.begin();

  pinMode(LED_RED_1, OUTPUT);
  pinMode(LED_RED_2, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  //initialize OLED (try 0*3C stays blank)
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C )) {
    Serial.println(F("OLED init failed"));
    for(;;);
  }

  // 10 sec auto basseline calibration 
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(10,10);
  display.println(F("SMART FIRE & GAS"));
  display.setCursor(10, 26);
  display.println(F("Calibrating Room..."));
  display.display();

  long gasSum = 0;
  for(int i = 0; i < 50; i++){
    gasSum += analogRead(MQ135_PIN);
    //drawing simple progress bar
    display.fillRect(14, 44, (i* 2), 8, SSD1306_WHITE);
    display.display();
    delay(200); //50*200 ms = 10 sec
  }

  gasBaseline = gasSum / 50;
  preGas =gasBaseline;

  //pre-fill moving average bufffer with baseline
  for (int i = 0; i < FILTER_SIZE; i++) {
    gasBuffer[i] = gasBaseline;
  }

  float t = dht.readTemperature();
  if (!isnan(t)) prevTemp = t;
}

int getFilteredGas() {
  gasBuffer[filterIndex] = analogRead(MQ135_PIN);
  filterIndex = (filterIndex + 1) % FILTER_SIZE;

  long sum = 0;
  for (int i = 0; i < FILTER_SIZE; i++){
    sum += gasBuffer[i];
  }
  return sum / FILTER_SIZE;
}

void updateAlerts() {
  unsigned long now = millis();

  if (currentState == STATE_SAFE) {
    digitalWrite(LED_RED_1, LOW);
    digitalWrite(LED_RED_2, LOW);
    noTone(BUZZER_PIN);
  } 
  else if (currentState == STATE_WARNING) {
    digitalWrite(LED_RED_2, LOW);
    // Slow blink on LED 1 + slow beep (every 500ms)
    if (now - lastBuzzerToggle >= 500) {
      lastBuzzerToggle = now;
      buzzerState = !buzzerState;
      digitalWrite(LED_RED_1, buzzerState);
      if (buzzerState) tone(BUZZER_PIN, 1200);
      else noTone(BUZZER_PIN);
    }
  } 
  else if (currentState == STATE_EMERGENCY) {
    // Fast alternating strobe on both Red LEDs + urgent siren (every 150ms)
    if (now - lastBuzzerToggle >= 150) {
      lastBuzzerToggle = now;
      buzzerState = !buzzerState;
      digitalWrite(LED_RED_1, buzzerState);
      digitalWrite(LED_RED_2, !buzzerState);
      if (buzzerState) tone(BUZZER_PIN, 2500);
      else tone(BUZZER_PIN, 1800);
    }
  }
}
void updateOLED(int gas, int deltaGas, float temp, float hum) {
  display.clearDisplay();
  
  // Top Status Banner
  display.setTextSize(1);
  display.setCursor(0, 0);
  if (currentState == STATE_SAFE) {
    display.println(F("STATUS: [ SAFE ]"));
  } else if (currentState == STATE_WARNING) {
    display.println(F("STATUS: ! WARNING !"));
  } else {
    display.fillRect(0, 0, 128, 12, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(16, 2);
    display.println(F("!! EMERGENCY !!"));
    display.setTextColor(SSD1306_WHITE);
  }

  display.drawLine(0, 13, 128, 13, SSD1306_WHITE);

  // Sensor Readings
  display.setCursor(0, 18);
  display.print(F("Gas: ")); display.print(gas);
  display.print(F(" (Base:")); display.print(gasBaseline); display.println(F(")"));

  display.setCursor(0, 31);
  display.print(F("Rate dG/dt: "));
  if (deltaGas >= 0) display.print(F("+"));
  display.print(deltaGas); display.println(F("/s"));

  display.setCursor(0, 44);
  display.print(F("Temp: ")); display.print(temp, 1); display.print(F(" C  "));
  display.print(F("H:")); display.print(hum, 0); display.println(F("%"));

  display.setCursor(0, 56);
  display.print(F("Mode: Rate-of-Rise"));

  display.display();
}

void loop() {
  updateAlerts(); // Keep LEDs & buzzer responsive without blocking

  // Sample sensors every 1 second
  if (millis() - lastSampleTime >= 1000) {
    lastSampleTime = millis();

    int currentGas = getFilteredGas();
    float temp = dht.readTemperature();
    float hum = dht.readHumidity();

    if (isnan(temp)) temp = prevTemp;
    if (isnan(hum)) hum = 0.0;

    // Calculate Rate-of-Rise (Delta per second)
    int deltaGas = currentGas - preGas;
    float deltaTemp = temp - prevTemp;

    // --- 3-Stage FSM Evaluation ---
    int gasAboveBase = currentGas - gasBaseline;

    if (gasAboveBase >= GAS_EMERG_OFFSET || temp >= TEMP_EMERG_LIMIT ||
        (gasAboveBase >= GAS_WARN_OFFSET && deltaGas >= GAS_RATE_SPIKE)) {
      currentState = STATE_EMERGENCY;
    } 
    else if (gasAboveBase >= GAS_WARN_OFFSET || deltaGas >= GAS_RATE_SPIKE ||
             temp >= TEMP_WARN_LIMIT || deltaTemp >= TEMP_RATE_SPIKE) {
      currentState = STATE_WARNING;
    } 
    else {
      currentState = STATE_SAFE;
    }

    // Update OLED Display
    updateOLED(currentGas, deltaGas, temp, hum);

    // Output formatted for Arduino IDE Serial Plotter (Tools -> Serial Plotter)
    Serial.print("Gas:");      Serial.print(currentGas);
    Serial.print(",Baseline:"); Serial.print(gasBaseline);
    Serial.print(",DeltaGas:"); Serial.print(deltaGas);
    Serial.print(",TempC:");    Serial.println(temp);

    preGas = currentGas;
    prevTemp = temp;
  }
}
 
