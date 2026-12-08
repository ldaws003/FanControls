
#include <Arduino.h>
#include <DHT.h>
#include <Stepper.h>

// ================= PIN CONFIGURATION =================
#define DHT_PIN 14
#define DHT_TYPE DHT22

#define GAS_PIN 27

#define MOTOR_1_PIN_1 23
#define MOTOR_1_PIN_2 22
#define MOTOR_1_PIN_3 21
#define MOTOR_1_PIN_4 19

#define MOTOR_2_PIN_1 16
#define MOTOR_2_PIN_2 17
#define MOTOR_2_PIN_3 18
#define MOTOR_2_PIN_4 25

// ================= OBJECTS =================

DHT dht(DHT_PIN, DHT_TYPE);

#define STEPS_PER_REVOLUTION  200

Stepper fan1(STEPS_PER_REVOLUTION, MOTOR_1_PIN_4, MOTOR_1_PIN_3, MOTOR_1_PIN_2, MOTOR_1_PIN_1);
Stepper fan2(STEPS_PER_REVOLUTION, MOTOR_2_PIN_4, MOTOR_2_PIN_3, MOTOR_2_PIN_2, MOTOR_2_PIN_1);

// ================= SENSOR DATA =================

struct SensorData {
  float temperature;
  float humidity;
  int gasDetected;
  int fanLevel;
};

SensorData sensorData = {0, 0, HIGH, 0};

// Mutex for shared data
SemaphoreHandle_t sensorMutex;

// ================= FAN SETTINGS =================

const float TEMP_LOW = 25.0;
const float TEMP_MEDIUM = 30.0;
const float TEMP_HIGH = 35.0;

const int FAN_OFF = 90;

// ================= TASK 1 =================
// SENSOR MONITORING TASK

void sensorTask(void *parameter) {

  while (true) {

    float temp = dht.readTemperature();
    float hum = dht.readHumidity();

    int gas = digitalRead(GAS_PIN);

    if (!isnan(temp) && !isnan(hum)) {

      int level = 0;

      // Determine temperature level
      if (temp >= TEMP_HIGH) {
        level = 3;
      }

      else if (temp >= TEMP_MEDIUM) {
        level = 2;
      }

      else if (temp >= TEMP_LOW) {
        level = 1;
      }

      // Gas detection overrides temperature level
      if (gas == LOW) {
        level = 3;
      }

      // Update shared sensor data
      if (xSemaphoreTake(sensorMutex, portMAX_DELAY)) {

        sensorData.temperature = temp;
        sensorData.humidity = hum;
        sensorData.gasDetected = gas;
        sensorData.fanLevel = level;

        xSemaphoreGive(sensorMutex);
      }
    }

    // Read sensors every 2 seconds
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ================= TASK 2 =================
// FAN CONTROL TASK

void fanTask(void *parameter) {

  while (true) {

    int level;

    // Safely retrieve fan level
    if (xSemaphoreTake(sensorMutex, portMAX_DELAY)) {

      level = sensorData.fanLevel;

      xSemaphoreGive(sensorMutex);
    }

    switch (level) {

      case 0:

        // Both fans OFF
        fan1.setSpeed(60);
        break;

      case 1:

        // Fan 1 runs
        fan1.setSpeed(60);
        fan1.step(1);
        break;

      case 2:

        // Fan 1 runs faster
        fan1.setSpeed(80);
        fan1.step(1);
        break;

      case 3:

        // Both fans active
        fan1.setSpeed(80);
        fan1.step(1);
        fan2.step(1);

        break;
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

// ================= TASK 3 =================
// SERIAL MONITORING TASK

void serialTask(void *parameter) {

  while (true) {

    SensorData currentData;

    if (xSemaphoreTake(sensorMutex, portMAX_DELAY)) {

      currentData = sensorData;

      xSemaphoreGive(sensorMutex);
    }

    Serial.println("\n===== SYSTEM STATUS =====");

    Serial.print("Temperature: ");
    Serial.print(currentData.temperature);
    Serial.println(" C");

    Serial.print("Humidity: ");
    Serial.print(currentData.humidity);
    Serial.println(" %");

    Serial.print("Gas DOUT: ");
    Serial.println(currentData.gasDetected);

    Serial.print("Fan Level: ");
    Serial.println(currentData.fanLevel);

    Serial.println("=========================");

    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// ================= SETUP =================

void setup() {

  Serial.begin(115200);

  dht.begin();

  pinMode(GAS_PIN, INPUT);

  fan1.setSpeed(60);
  fan2.setSpeed(60);

  // Create mutex
  sensorMutex = xSemaphoreCreateMutex();

  if (sensorMutex == NULL) {
    Serial.println("Failed to create mutex!");
    while (true) {
      delay(1000);
    }
  }

  // Create FreeRTOS tasks

  xTaskCreate(
    sensorTask,
    "Sensor Task",
    4096,
    NULL,
    2,
    NULL
  );

  xTaskCreate(
    fanTask,
    "Fan Control Task",
    4096,
    NULL,
    2,
    NULL
  );

  xTaskCreate(
    serialTask,
    "Serial Monitor Task",
    4096,
    NULL,
    1,
    NULL
  );

  Serial.println("Fan Control System Started!");
}

// ================= LOOP =================

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
