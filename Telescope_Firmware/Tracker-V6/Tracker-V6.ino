// --- TRACKER V6 MASTER CODE ---
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <Wire.h>
#include <AccelStepper.h>
#include <TMCStepper.h>
#include <MPU6050_tockn.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <DHT.h>
#include <math.h>

// ==========================================
// TRACKER V6 PIN DEFINITIONS
// ==========================================
// --- COMMS & SENSORS ---
#define I2C_SDA      21  
#define I2C_SCL      22
#define DHTPIN       4   
#define BAT_PIN      34  

// --- PRIMARY MOTION (STEPPERS) ---
#define EN_PIN       5
#define X_STEP_PIN   32  // Primary axis, black driver (step/dir)
#define X_DIR_PIN    33
#define Y_STEP_PIN   12  // Secondary axis, white TMC2208 (UART)
#define Y_DIR_PIN    13
#define RX2_PIN      16  
#define TX2_PIN      17  

// --- SECONDARY MOTION (DC L298N #1) ---
#define DC1_IN1      25
#define DC1_IN2      26
#define DC1_IN3      27
#define DC1_IN4      14

// L298N #1 PWM enable pins (handoff V6 pinout)
#define DC1_ENA      19
#define DC1_ENB      15

// --- CLOSED-LOOP ENCODER ---
#define ENC_A_PIN    36  // Focuser Hall A (Needs 10k pull-up)
#define ENC_B_PIN    39  // Focuser Hall B (Needs 10k pull-up)

// --- SAFETY & AUXILIARY ---
#define LIMIT_SW_PIN 35  // Limit Switch (Needs 10k pull-up)
#define BUZZER_PIN   23  // Acoustic UI
#define LASER_PIN    18  // Laser Module (via FR120N)
#define FAN_PIN      15  // Cooling Fan (via FR120N)

#define DHTTYPE      DHT11

// ==========================================
// HARDWARE OBJECTS
// ==========================================
TMC2208Stepper driverWhite(&Serial2, 0.10f); // N23 UART Driver (Y-Axis ONLY)
AccelStepper primaryStepper(1, X_STEP_PIN, X_DIR_PIN); 
AccelStepper secondaryStepper(1, Y_STEP_PIN, Y_DIR_PIN); 

MPU6050 mpu6050(Wire);
Adafruit_BMP280 bmp; 
DHT dht(DHTPIN, DHTTYPE);

// GY-271 (HMC5883L/QMC5883L) Address & Offsets
#define MAG_ADDR 0x1E 
const int MAG_OFFSET_X = 58;
const int MAG_OFFSET_Y = -64;
const int MAG_OFFSET_Z = -50; 

// ==========================================
// ESP-NOW STRUCTS & VARIABLES
// ==========================================
// *** UPDATE THIS MAC ADDRESS TO MATCH YOUR REMOTE ***
uint8_t peerAddress[] = {0xEC, 0x64, 0xC9, 0x86, 0xAD, 0xCC}; 

typedef struct telemetry_message { 
  float alt; float azi; float roll; float pitch; float yaw; 
  float temp; float pressure; float baroAlt; float humidity; 
  long focuserPos; bool limitSwitchTripped; bool eStopActive; int8_t trackerBatPct; 
} __attribute__((packed)) telemetry_message;

typedef struct cmd_message {
  int8_t joy1_X; int8_t joy1_Y; int8_t joy2_X; int8_t joy2_Y;
  int8_t focuserStep; uint8_t driveMode;
  bool trackingOn; bool trackingDirForward;
  bool laserEnabled; bool fanEnabled; bool silentMode; bool eStopActive;
} __attribute__((packed)) cmd_message;

volatile cmd_message currentCmd;
telemetry_message telemetryOut;
portMUX_TYPE cmdMux = portMUX_INITIALIZER_UNLOCKED;

// --- CRITICAL FOCUSER ACCUMULATOR ---
volatile long absoluteFocuserPos = 0;
volatile unsigned long lastPacketTime = 0;

TaskHandle_t TaskMotor;
TaskHandle_t TaskSensorNetwork;

// ==========================================
// ESP-NOW CALLBACK
// ==========================================
void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  if (len == sizeof(cmd_message)) {
    cmd_message incoming;
    memcpy(&incoming, incomingData, sizeof(cmd_message));
    
    portENTER_CRITICAL_ISR(&cmdMux);
    // Accumulate the rotary encoder steps immediately so no clicks are dropped
    absoluteFocuserPos += incoming.focuserStep;
    incoming.focuserStep = 0; // Clear the delta
    memcpy((void*)&currentCmd, &incoming, sizeof(cmd_message));
    lastPacketTime = millis();
    portEXIT_CRITICAL_ISR(&cmdMux);
  }
}

// ==========================================
// DC MOTOR HELPER
// ==========================================
void hardBrakeDCMotors() {
  digitalWrite(DC1_IN1, LOW); digitalWrite(DC1_IN2, LOW);
  digitalWrite(DC1_IN3, LOW); digitalWrite(DC1_IN4, LOW);
  analogWrite(DC1_ENA, 0); analogWrite(DC1_ENB, 0);
}

// ==========================================
// CORE 1: MOTOR CONTROL TASK (NEVER BLOCKS)
// ==========================================
void motorCodeTask(void * pvParameters) {
  // Init UART for Secondary Axis (White Driver)
  Serial2.begin(115200, SERIAL_8N1, RX2_PIN, TX2_PIN);
  driverWhite.begin(); 
  driverWhite.toff(4); 
  driverWhite.blank_time(24);
  driverWhite.rms_current(1000, 0.70f); // 1A Max Run, 0.7A Hold
  driverWhite.intpol(true);
  
  uint8_t lastDriveMode = 255; 
  cmd_message localCmd;
  
  primaryStepper.setMaxSpeed(35000);
  secondaryStepper.setMaxSpeed(35000);
  
  digitalWrite(EN_PIN, LOW); // Energize Steppers

  for(;;) {
    portENTER_CRITICAL(&cmdMux);
    memcpy(&localCmd, (void*)&currentCmd, sizeof(cmd_message));
    portEXIT_CRITICAL(&cmdMux);

    // Link watchdog: stop commanded movement on packet loss; keep steppers enabled to hold.
    bool linkLost = (millis() - lastPacketTime) > 500;
    if (linkLost || localCmd.eStopActive) {
      hardBrakeDCMotors();
      digitalWrite(LASER_PIN, LOW);
      digitalWrite(FAN_PIN, LOW);
      if (localCmd.eStopActive) digitalWrite(EN_PIN, HIGH);
      else digitalWrite(EN_PIN, LOW); // energized: hold position
      primaryStepper.setSpeed(0);
      secondaryStepper.setSpeed(0);
      primaryStepper.runSpeed();
      secondaryStepper.runSpeed();
      vTaskDelay(1);
      continue;
    }

    // 1. Auxiliary Outputs
    digitalWrite(LASER_PIN, localCmd.laserEnabled ? HIGH : LOW);
    digitalWrite(FAN_PIN, localCmd.fanEnabled ? HIGH : LOW);

    // 2. Safety Overrides (E-Stop)
    if (localCmd.eStopActive) {
      digitalWrite(EN_PIN, HIGH); // Disable steppers
      hardBrakeDCMotors(); 
      continue;
    } else {
      digitalWrite(EN_PIN, LOW);
    }

    // 3. Dynamic Substepping (ONLY affects White Driver / Y-Axis)
    if (localCmd.driveMode != lastDriveMode) {
      lastDriveMode = localCmd.driveMode;
      if (lastDriveMode == 0) {
        driverWhite.microsteps(256); // FINE MODE
      } else {
        driverWhite.microsteps(128); // RAPID MODE
      }
    }

    float targetSpeedX = 0;
    float targetSpeedY = 0;

    // 4. Base Star Tracking (Primary X-Axis)
    if (localCmd.trackingOn) {
      targetSpeedX = localCmd.trackingDirForward ? 1.0 : -1.0;
    }

    // 5. Motor Math Calculation
    if (localCmd.driveMode == 0) {
      // FINE TUNE MODE (Joy 2)
      // Primary Axis (Black/Fixed 1/16)
      if      (localCmd.joy2_X ==  2) targetSpeedX += 24.0;
      else if (localCmd.joy2_X ==  1) targetSpeedX += 12.0;
      else if (localCmd.joy2_X == -1) targetSpeedX -= 12.0;
      else if (localCmd.joy2_X == -2) targetSpeedX -= 24.0;

      // Secondary Axis (White/UART @ 256)
      if      (localCmd.joy2_Y ==  2) targetSpeedY = 100.0;
      else if (localCmd.joy2_Y ==  1) targetSpeedY = 50.0;
      else if (localCmd.joy2_Y == -1) targetSpeedY = -50.0;
      else if (localCmd.joy2_Y == -2) targetSpeedY = -100.0;
    } 
    else if (localCmd.driveMode == 2) {
      // RAPID MODE (Joy 1)
      if (!localCmd.trackingOn) {
        // Primary Axis (Black/Fixed 1/16) -> Safely capped speeds
        if      (localCmd.joy1_X ==  2) targetSpeedX = 3200.0;
        else if (localCmd.joy1_X ==  1) targetSpeedX = 1600.0; 
        else if (localCmd.joy1_X == -1) targetSpeedX = -1600.0;
        else if (localCmd.joy1_X == -2) targetSpeedX = -3200.0;

        // Secondary Axis (White/UART @ 128) -> High speed allowed
        if      (localCmd.joy1_Y ==  2) targetSpeedY = 5120.0;
        else if (localCmd.joy1_Y ==  1) targetSpeedY = 2560.0; 
        else if (localCmd.joy1_Y == -1) targetSpeedY = -2560.0;
        else if (localCmd.joy1_Y == -2) targetSpeedY = -5120.0;
      }
    }

    // 6. DC Motor Logic (L298N #1)
    if (localCmd.driveMode == 2 && !localCmd.trackingOn) {
      analogWrite(DC1_ENA, (localCmd.joy2_X == 2 || localCmd.joy2_X == -2) ? 255 : 0);
      analogWrite(DC1_ENB, (localCmd.joy2_Y == 2 || localCmd.joy2_Y == -2) ? 255 : 0);
      if (localCmd.joy2_X == 2) {
        digitalWrite(DC1_IN1, HIGH); digitalWrite(DC1_IN2, LOW);
      } else if (localCmd.joy2_X == -2) {
        digitalWrite(DC1_IN1, LOW);  digitalWrite(DC1_IN2, HIGH);
      } else {
        digitalWrite(DC1_IN1, LOW);  digitalWrite(DC1_IN2, LOW);
      }

      if (localCmd.joy2_Y == 2) {
        digitalWrite(DC1_IN3, HIGH); digitalWrite(DC1_IN4, LOW);
      } else if (localCmd.joy2_Y == -2) {
        digitalWrite(DC1_IN3, LOW);  digitalWrite(DC1_IN4, HIGH);
      } else {
        digitalWrite(DC1_IN3, LOW);  digitalWrite(DC1_IN4, LOW);
      }
    } else {
      hardBrakeDCMotors();
    }

    // 7. Execute Stepper Pulses
    primaryStepper.setSpeed(targetSpeedX);
    secondaryStepper.setSpeed(targetSpeedY);

    primaryStepper.runSpeed();
    secondaryStepper.runSpeed();
  }
}

// ==========================================
// CORE 0: SENSOR, NETWORK & AUDIO TASK
// ==========================================
void sensorNetworkTask(void * pvParameters) {
  WiFi.mode(WIFI_STA);
  esp_now_init();
  esp_now_register_recv_cb(OnDataRecv);
  
  esp_now_peer_info_t peerInfo;
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, peerAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);

  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setClock(400000);
  mpu6050.begin();
  mpu6050.calcGyroOffsets(true);
  
  if (bmp.begin(0x76)) {
    bmp.setSampling(Adafruit_BMP280::MODE_NORMAL, Adafruit_BMP280::SAMPLING_X2, Adafruit_BMP280::SAMPLING_X16, Adafruit_BMP280::FILTER_X16, Adafruit_BMP280::STANDBY_MS_1);
  }
  
  dht.begin();
  unsigned long lastTelemetrySend = 0;
  unsigned long lastDHTRead = 0;
  
  // Acoustic UI Timers
  unsigned long lastTrackTick = 0;
  unsigned long lastSlewBeep = 0;
  bool wasConnected = false;

  for(;;) {
    unsigned long now = millis();
    
    // ----------------------------------------------------
    // MPU FIX: UNCHAINED MATH
    // Runs wildly at 500Hz for perfect, zero-lag pitch tracking
    // ----------------------------------------------------
    mpu6050.update(); 
    
    // ----------------------------------------------------
    // ACOUSTIC UI ENGINE
    // ----------------------------------------------------
    bool isSlewing = (currentCmd.driveMode == 2 && !currentCmd.trackingOn && 
                     (currentCmd.joy1_X != 0 || currentCmd.joy1_Y != 0 || currentCmd.joy2_X != 0 || currentCmd.joy2_Y != 0));

    if (!currentCmd.silentMode) {
      if (!wasConnected && (now - lastPacketTime < 500)) {
        // Connection Sync Chime (Double Beep)
        tone(BUZZER_PIN, 2000, 100); delay(120); 
        tone(BUZZER_PIN, 3000, 150); delay(160);
        noTone(BUZZER_PIN);
        wasConnected = true;
      } else if (wasConnected && (now - lastPacketTime > 1000)) {
        wasConnected = false;
      }

      if (currentCmd.trackingOn && now - lastTrackTick > 2000) {
        tone(BUZZER_PIN, 4000, 5); // Faint Tracking Heartbeat Tick
        lastTrackTick = now;
      }

      if (isSlewing && now - lastSlewBeep > 80) {
        tone(BUZZER_PIN, 1500 + (now % 800), 20); // Slewing Trill
        lastSlewBeep = now;
      }
    }

    // ----------------------------------------------------
    // TELEMETRY FUSION (Runs every 100ms)
    // ----------------------------------------------------
    if (now - lastTelemetrySend >= 100) {
      lastTelemetrySend = now;
      
      telemetryOut.roll = mpu6050.getAngleX();
      telemetryOut.pitch = mpu6050.getAngleY();
      telemetryOut.yaw = mpu6050.getAngleZ();

      Wire.beginTransmission(MAG_ADDR);
      Wire.write(0x03); 
      Wire.endTransmission();
      Wire.requestFrom(MAG_ADDR, 6);
      
      if(Wire.available() <= 6){
        int16_t x = Wire.read()<<8 | Wire.read();
        int16_t z = Wire.read()<<8 | Wire.read();
        int16_t y = Wire.read()<<8 | Wire.read();
        
        x += MAG_OFFSET_X; y += MAG_OFFSET_Y; z += MAG_OFFSET_Z;
        
        float rollRad  = telemetryOut.roll  * PI / 180.0;
        float pitchRad = telemetryOut.pitch * PI / 180.0;

        float Xh = x * cos(pitchRad) + z * sin(pitchRad);
        float Yh = x * sin(rollRad) * sin(pitchRad) + y * cos(rollRad) - z * sin(rollRad) * cos(pitchRad);
        
        float heading = atan2(Yh, Xh) * 180.0 / PI;
        if (heading < 0) heading += 360.0;
        telemetryOut.azi = heading;
      }

      telemetryOut.temp = bmp.readTemperature();
      telemetryOut.pressure = bmp.readPressure() / 100.0F;
      telemetryOut.baroAlt = bmp.readAltitude(1013.25);
      
      telemetryOut.trackerBatPct = map(analogRead(BAT_PIN), 2400, 4095, 0, 100);
      if(telemetryOut.trackerBatPct > 100) telemetryOut.trackerBatPct = 100;
      if(telemetryOut.trackerBatPct < 0) telemetryOut.trackerBatPct = 0;

      // Pack the exact Focuser accumulator
      telemetryOut.focuserPos = absoluteFocuserPos;
      
      // Limit Switch Logic (Ready for future implementation)
      telemetryOut.limitSwitchTripped = (digitalRead(LIMIT_SW_PIN) == LOW);

      esp_now_send(peerAddress, (uint8_t *) &telemetryOut, sizeof(telemetryOut));
    }

    if (now - lastDHTRead > 2000) {
      lastDHTRead = now;
      float h = dht.readHumidity();
      if (!isnan(h)) telemetryOut.humidity = h;
    }

    vTaskDelay(2 / portTICK_PERIOD_MS); // 500Hz loop cap for massive MPU precision
  }
}

// ==========================================
// SETUP (SPAWNS THE CORES)
// ==========================================
void setup() {
  Serial.begin(115200);
  
  // Setup L298N #1 Pins
  pinMode(DC1_IN1, OUTPUT); pinMode(DC1_IN2, OUTPUT);
  pinMode(DC1_IN3, OUTPUT); pinMode(DC1_IN4, OUTPUT);

  pinMode(DC1_ENA, OUTPUT); pinMode(DC1_ENB, OUTPUT);
  analogWrite(DC1_ENA, 0); analogWrite(DC1_ENB, 0);

  // Setup Hall Effect Encoder (Needs external 10k to 3.3V)
  pinMode(ENC_A_PIN, INPUT); pinMode(ENC_B_PIN, INPUT);

  // Setup Limit Switch (Needs external 10k to 3.3V)
  pinMode(LIMIT_SW_PIN, INPUT);

  // Setup Auxiliaries
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LASER_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  digitalWrite(LASER_PIN, LOW);
  digitalWrite(FAN_PIN, LOW);

  hardBrakeDCMotors(); 

  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, HIGH);

  // Acoustic UI: 3-Note Boot Chime
  tone(BUZZER_PIN, 1000, 150); delay(160);
  tone(BUZZER_PIN, 1500, 150); delay(160);
  tone(BUZZER_PIN, 2000, 200); delay(210);
  noTone(BUZZER_PIN);

  // Pin Cores
  xTaskCreatePinnedToCore(motorCodeTask, "MotorTask", 10000, NULL, 1, &TaskMotor, 1);
  xTaskCreatePinnedToCore(sensorNetworkTask, "SensorTask", 10000, NULL, 1, &TaskSensorNetwork, 0);
}

void loop() {
  vTaskDelete(NULL);
}