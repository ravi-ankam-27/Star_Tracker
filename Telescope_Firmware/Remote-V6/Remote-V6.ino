#include <WiFi.h>
#include <esp_now.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <ThreeWire.h>
#include <RtcDS1302.h>
#include <sys/time.h> 
#include <TM1637Display.h>

// --- HARDWARE PINS ---
#define I2C_SDA 21
#define I2C_SCL 22

#define PIN_NEOPIXEL 5
#define PIN_BUZZER   4
#define PIN_ESTOP    15

#define PIN_JOY1_X  32
#define PIN_JOY1_Y  33
#define PIN_JOY1_SW 13
#define PIN_JOY2_X  34
#define PIN_JOY2_Y  35
#define PIN_JOY2_SW 14

#define PIN_POT     36
#define PIN_BATTERY 39

#define PIN_ENC_CLK 25
#define PIN_ENC_DT  26
#define PIN_ENC_SW  27

#define PIN_RTC_DAT 19
#define PIN_RTC_CLK 18
#define PIN_RTC_RST 16  

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define TM_CLK  17   // TM1637 Clock Pin
#define TM_DIO  23   // TM1637 Data Pin

TM1637Display tmClock(TM_CLK, TM_DIO);
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_SSD1306 display2(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_NeoPixel pixels(8, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);
ThreeWire myWire(PIN_RTC_DAT, PIN_RTC_CLK, PIN_RTC_RST);
RtcDS1302<ThreeWire> Rtc(myWire);

// --- UI BITMAP ARRAYS ---
const unsigned char image_weather_wind_bits[] PROGMEM = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x30, 0x03, 0x88, 0x04, 0x44, 0x04, 0x44, 0x00, 0x44, 0x00, 0x88, 0xff, 0x32, 0x00, 0x00, 0xad, 0x82, 0x00, 0x60, 0x00, 0x10, 0x00, 0x10, 0x01, 0x20, 0x00, 0xc0 };
const unsigned char image_wifi_bits[] PROGMEM = { 0x01, 0xf0, 0x00, 0x06, 0x0c, 0x00, 0x18, 0x03, 0x00, 0x21, 0xf0, 0x80, 0x46, 0x0c, 0x40, 0x88, 0x02, 0x20, 0x10, 0xe1, 0x00, 0x23, 0x18, 0x80, 0x04, 0x04, 0x00, 0x08, 0x42, 0x00, 0x01, 0xb0, 0x00, 0x02, 0x08, 0x00, 0x00, 0x40, 0x00, 0x00, 0xa0, 0x00, 0x00, 0x40, 0x00 };
const unsigned char image_wifi_not_connected_bits[] PROGMEM = { 0x21, 0xf0, 0x00, 0x16, 0x0c, 0x00, 0x08, 0x03, 0x00, 0x25, 0xf0, 0x80, 0x42, 0x0c, 0x40, 0x89, 0x02, 0x20, 0x10, 0xa1, 0x00, 0x23, 0x58, 0x80, 0x04, 0x24, 0x00, 0x08, 0x52, 0x00, 0x01, 0xa8, 0x00, 0x02, 0x04, 0x00, 0x00, 0x42, 0x00, 0x00, 0xa1, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x00 };
const unsigned char image_volume_loud_bits[] PROGMEM = { 0x01, 0xc1, 0x00, 0x02, 0x40, 0x80, 0x04, 0x44, 0x40, 0x08, 0x42, 0x20, 0xf0, 0x51, 0x20, 0x80, 0x49, 0x10, 0x80, 0x44, 0x90, 0x80, 0x44, 0x90, 0x80, 0x44, 0x90, 0x80, 0x49, 0x10, 0xf0, 0x51, 0x20, 0x08, 0x42, 0x20, 0x04, 0x44, 0x40, 0x02, 0x40, 0x80, 0x01, 0xc1, 0x00, 0x00, 0x00, 0x00 };
const unsigned char image_volume_muted_bits[] PROGMEM = { 0x01, 0xc0, 0x00, 0x02, 0x40, 0x00, 0x04, 0x40, 0x00, 0x08, 0x40, 0x00, 0xf0, 0x50, 0x40, 0x80, 0x48, 0x80, 0x80, 0x45, 0x00, 0x80, 0x42, 0x00, 0x80, 0x45, 0x00, 0x80, 0x48, 0x80, 0xf0, 0x50, 0x40, 0x08, 0x40, 0x00, 0x04, 0x40, 0x00, 0x02, 0x40, 0x00, 0x01, 0xc0, 0x00, 0x00, 0x00, 0x00 };
const unsigned char image_choice_right_bits[] PROGMEM = { 0x03, 0xc0, 0x0c, 0x30, 0x11, 0x88, 0x26, 0x64, 0x48, 0x12, 0x50, 0x0a, 0x90, 0x29, 0xa4, 0x45, 0xa2, 0x85, 0x91, 0x09, 0x50, 0x0a, 0x48, 0x12, 0x26, 0x64, 0x11, 0x88, 0x0c, 0x30, 0x03, 0xc0 };
const unsigned char image_choice_wrong_bits[] PROGMEM = { 0x0f, 0xe0, 0x10, 0x10, 0x27, 0xc8, 0x48, 0x24, 0x90, 0x12, 0xa4, 0x4a, 0xa2, 0x8a, 0xa1, 0x0a, 0xa2, 0x8a, 0xa4, 0x4a, 0x90, 0x12, 0x48, 0x24, 0x27, 0xc8, 0x10, 0x10, 0x0f, 0xe0, 0x00, 0x00 };
const unsigned char image_weather_humidity_white_bits[] PROGMEM = { 0x04, 0x00, 0x04, 0x00, 0x0c, 0x00, 0x0a, 0x00, 0x12, 0x00, 0x11, 0x00, 0x20, 0x80, 0x20, 0x80, 0x41, 0x40, 0x40, 0xc0, 0x80, 0xa0, 0x80, 0x20, 0x40, 0x40, 0x40, 0x40, 0x30, 0x80, 0x0f, 0x00 };
const unsigned char image_weather_temperature_bits[] PROGMEM = { 0x1c, 0x00, 0x22, 0x02, 0x2b, 0x05, 0x2a, 0x02, 0x2b, 0x38, 0x2a, 0x60, 0x2b, 0x40, 0x2a, 0x40, 0x2a, 0x60, 0x49, 0x38, 0x9c, 0x80, 0xae, 0x80, 0xbe, 0x80, 0x9c, 0x80, 0x41, 0x00, 0x3e, 0x00 };
const unsigned char image_Pin_star_bits[] PROGMEM = { 0x92, 0x54, 0x38, 0xfe, 0x38, 0x54, 0x92 };


// =========================================================================
// --- ESP-NOW TRACKER MAC ADDRESS ---
uint8_t trackerAddress[] = {0xB4, 0xBF, 0xE9, 0x0F, 0x0C, 0x40}; 

// --- THE CRITICAL PACKED STRUCTS ---
typedef struct cmd_message {
  int8_t joy1_X; int8_t joy1_Y; int8_t joy2_X; int8_t joy2_Y;
  int8_t focuserStep; uint8_t driveMode;
  bool trackingOn; bool trackingDirForward;
  bool laserEnabled; bool fanEnabled; bool silentMode; bool eStopActive;
} __attribute__((packed)) cmd_message;

typedef struct telemetry_message {
  float alt; float azi; float roll; float pitch; float yaw;
  float temp; float pressure; float baroAlt; float humidity;
  long focuserPos; bool limitSwitchTripped; bool eStopActive;
  int8_t trackerBatPct; 
} __attribute__((packed)) telemetry_message;

cmd_message cmd;
telemetry_message telemetry;

// --- STATE VARIABLES ---
volatile bool trackerReceivedData = false;
volatile bool networkFailed = false;
int currentScreen = 0; 
int lastPotValue = -999;
int currentBrightnessLevel = 8;
int batteryPct = 100;
int batHistory[10]; int batIndex = 0;

unsigned long lastFastUpdate = 0; 
unsigned long lastSlowUpdate = 0; 
int animFrame = 0; 
bool toggleState = false; 
bool isTransitioning = false;
unsigned long transitionStart = 0;

// --- BOOT ANIMATION STATE ---
bool isBooting = true;
unsigned long bootStartTime = 0;

// NeoPixel Boot Variables
unsigned long lastLedStepTime = 0;
int cometHeadIndex = 0;
long cometHue = 0;

// TM1637 Boot Variables
unsigned long lastClockStepTime = 0;
int clockSpinIndex = 0;
const uint8_t spinSegments[] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20 }; 
// Gamma Correction Lookup Table for 8 brightness levels
const uint8_t oledGammaCurve[8] = {1, 8, 22, 45, 78, 124, 183, 255};

// Audio Boot Variables
int bootMelody[] = {523, 150, 659, 150, 784, 150, 1047, 300};
int melodyIndex = 0;
unsigned long nextNoteEvent = 0;
bool isNoteGap = false;

// --- TRUE HOLD BUTTON ENGINE ---
struct BtnState {
    uint8_t pin; bool lastState; unsigned long pressTime; bool longPressTriggered;
    void (*shortPress)(); void (*longPress)();
};

// --- HARDWARE INTERRUPTS ---
volatile int8_t isrFocuserSteps = 0; 
volatile long localEncCount = 0;      

void IRAM_ATTR encoderISR() {
  static unsigned long lastInterruptTime = 0;
  unsigned long interruptTime = millis();
  if (interruptTime - lastInterruptTime > 5) { 
    if (digitalRead(PIN_ENC_DT) != digitalRead(PIN_ENC_CLK)) {
      isrFocuserSteps++; localEncCount++;
    } else {
      isrFocuserSteps--; localEncCount--;
    }
  }
  lastInterruptTime = interruptTime;
}

// --- ACOUSTIC UI ENGINE ---
void beep(int freq, int durationMS) { 
    if (!cmd.silentMode) tone(PIN_BUZZER, freq, durationMS); 
}

void onJoy1Short() { cmd.trackingOn = !cmd.trackingOn; beep(2500, 40); }
void onJoy1Long()  { cmd.fanEnabled = !cmd.fanEnabled; beep(800, 150); }
void onJoy2Short() { cmd.driveMode = (cmd.driveMode == 0) ? 2 : 0; beep(2500, 40); }
void onJoy2Long()  { cmd.laserEnabled = !cmd.laserEnabled; beep(800, 150); }
void onEncShort()  { currentScreen = (currentScreen == 0) ? 1 : 0; isTransitioning = true; transitionStart = millis(); beep(3000, 40); }
void onEncLong()   { cmd.silentMode = !cmd.silentMode; if(!cmd.silentMode) beep(800, 150); }

BtnState j1_btn  = {PIN_JOY1_SW, HIGH, 0, false, onJoy1Short, onJoy1Long};
BtnState j2_btn  = {PIN_JOY2_SW, HIGH, 0, false, onJoy2Short, onJoy2Long};
BtnState enc_btn = {PIN_ENC_SW, HIGH, 0, false, onEncShort, onEncLong};

// --- DATA FORMATTING HELPERS ---
int mapJoyZone(int rawADC) {
  if (rawADC < 100) return -2; if (rawADC < 1500) return -1;
  if (rawADC > 3500 && rawADC < 4000) return 1; if (rawADC >= 4000) return 2;
  return 0; 
}

void formatFloat6(float val, char* out) {
    char tmp[10];
    if (abs(val - (int)val) < 0.01) sprintf(tmp, "%s%d", val >= 0 ? " " : "", (int)val);
    else sprintf(tmp, "%s%.1f", val >= 0 ? " " : "", val);
    sprintf(out, "%-6s", tmp);
}

void formatYaw5(float val, char* out) {
    char tmp[10];
    if (abs(val - (int)val) < 0.01) sprintf(tmp, "%d", (int)val);
    else sprintf(tmp, "%.1f", val);
    sprintf(out, "%-5s", tmp);
}

const char* getDirection(float a) {
    if (a >= 337.5 || a < 22.5) return "N ";
    if (a >= 22.5 && a < 67.5) return "NE";
    if (a >= 67.5 && a < 112.5) return "E ";
    if (a >= 112.5 && a < 157.5) return "SE";
    if (a >= 157.5 && a < 202.5) return "S ";
    if (a >= 202.5 && a < 247.5) return "SW";
    if (a >= 247.5 && a < 292.5) return "W ";
    if (a >= 292.5 && a < 337.5) return "NW";
    return "  ";
}

// --- ESP-NOW CALLBACKS ---
void OnDataSent(const esp_now_send_info_t *info, esp_now_send_status_t status) {
  trackerReceivedData = (status == ESP_NOW_SEND_SUCCESS);
  networkFailed = (status != ESP_NOW_SEND_SUCCESS);
}

void OnDataRecv(const esp_now_recv_info_t *info, const uint8_t *incomingData, int len) {
  if (len == sizeof(telemetry)) {
    memcpy(&telemetry, incomingData, sizeof(telemetry));
  }
}

void NetworkTask(void * pvParameters) {
  for (;;) {
    cmd.focuserStep = isrFocuserSteps;
    isrFocuserSteps = 0; 
    esp_now_send(trackerAddress, (uint8_t *) &cmd, sizeof(cmd));
    vTaskDelay(50 / portTICK_PERIOD_MS); 
  }
}

// =========================================================================
// UI DRAWING LOGIC 
// =========================================================================
void drawSidebarStatic() {
  display.drawLine(103, 11, 103, 21, 1); display.drawLine(102, 10, 86, 10, 1);  
  display.drawLine(86, 22, 102, 22, 1);  display.drawLine(85, 11, 85, 13, 1);   
  display.drawLine(85, 19, 85, 21, 1);   display.drawLine(84, 13, 82, 13, 1);   
  display.drawLine(85, 19, 82, 19, 1);   display.drawLine(81, 18, 81, 14, 1);   
  display.drawRect(84, 42, 43, 10, 1); 
  for (int i = 0; i < 8; i++) { display.drawRect(86 + (i * 5), 44, 4, 6, 1); }
}

void drawSidebarDynamic() {
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 0)) {
      char dateBuf[9]; 
      sprintf(dateBuf, "%02d-%02d-%02d", timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year % 100);
      display.setCursor(79, 0); 
      display.print(dateBuf);
  } else {
      display.setCursor(79, 0); 
      display.print("--/--/--");
  }

  if (trackerReceivedData) display.drawBitmap(108, 24, image_wifi_bits, 19, 15, 1);
  else display.drawBitmap(108, 24, image_wifi_not_connected_bits, 19, 16, 1);

  if (!cmd.silentMode) display.drawBitmap(87, 25, image_volume_loud_bits, 20, 16, 1);
  else display.drawBitmap(87, 25, image_volume_muted_bits, 18, 16, 1);

  int activeBattery = (currentScreen == 1) ? telemetry.trackerBatPct : batteryPct;
  char batBuf[6]; sprintf(batBuf, "%3d%%", activeBattery); 
  display.setCursor(104, 12); display.print(batBuf);

  int activeBatLines = (activeBattery + 9) / 10;
  if (activeBattery == 0) activeBatLines = 0;
  
  for (int i = 0; i < activeBatLines; i++) {
    if (i < 8) display.drawLine(101 - (i * 2), 12, 101 - (i * 2), 20, 1);
    else if (i == 8) display.drawLine(85, 15, 85, 17, 1);
    else if (i == 9) display.drawLine(83, 15, 83, 17, 1);
  }
  for (int i = 0; i < currentBrightnessLevel; i++) { display.fillRect(87 + (i * 5), 45, 2, 4, 1); }
}

void drawScreen1() {
  display.setTextColor(1); display.setTextSize(1);
  display.setCursor(0, 0);   display.print("Dashboard");
  display.setCursor(0, 35);  display.print("TRACK:");
  display.setCursor(0, 46);  display.print("MODE :");
  display.setCursor(0, 57);  display.print("LASER:");
  display.setCursor(75, 56); display.print("F:"); 

  display.drawLine(0, 12, 12, 12, 1); display.drawLine(0, 13, 12, 13, 1); display.drawLine(0, 14, 12, 14, 1); display.drawLine(0, 15, 3, 15, 1); display.drawLine(12, 15, 12, 25, 1); display.drawLine(11, 15, 11, 27, 1); display.drawLine(10, 28, 10, 15, 1); display.drawLine(9, 29, 2, 29, 1); display.drawLine(1, 28, 1, 25, 1); display.drawLine(0, 27, 0, 25, 1); display.drawLine(3, 28, 8, 28, 1); display.drawLine(2, 27, 2, 28, 1); display.drawLine(9, 27, 9, 28, 1);

  drawSidebarStatic(); drawSidebarDynamic();

  char buf[16];
  sprintf(buf, "% 2d,% 2d,%c", cmd.joy1_X, cmd.joy1_Y, digitalRead(PIN_JOY1_SW) == LOW ? 'L' : 'H'); 
  display.setCursor(16, 12); display.print(buf);
  sprintf(buf, "% 2d,% 2d,%c", cmd.joy2_X, cmd.joy2_Y, digitalRead(PIN_JOY2_SW) == LOW ? 'L' : 'H'); 
  display.setCursor(16, 22); display.print(buf);

  if (!cmd.trackingOn) strcpy(buf, "OFF    "); else if (cmd.trackingDirForward) strcpy(buf, "ON(CW) "); else strcpy(buf, "ON(CCW)");
  display.setCursor(37, 35); display.print(buf);

  if (cmd.driveMode == 0) strcpy(buf, "FINE  "); else strcpy(buf, "DC MOT");
  display.setCursor(37, 46); display.print(buf);

  display.setCursor(37, 57); display.print(cmd.laserEnabled ? "ON " : "OFF");

  sprintf(buf, "%-6ld", telemetry.focuserPos); display.setCursor(88, 56); display.print(buf);
  if (cmd.fanEnabled) display.drawBitmap(63, 16, image_weather_wind_bits, 16, 16, 1); 
  
  bool safe = !(cmd.eStopActive || telemetry.eStopActive);
  if (safe) display.drawBitmap(62, 1, image_choice_right_bits, 16, 16, 1); 
  else display.drawBitmap(62, 1, image_choice_wrong_bits, 16, 16, 1); 
}

void drawScreen2() {
  display.setTextColor(1); display.setTextSize(1);
  display.setCursor(0, 0);  display.print("Telemetry");
  display.setCursor(3, 35); display.print("Roll :");
  display.setCursor(3, 46); display.print("PITCH:");
  display.setCursor(3, 57); display.print("YAW  :");

  drawSidebarStatic(); drawSidebarDynamic();

  char buf[16];
  display.setTextSize(2); sprintf(buf, "%-3d", (int)telemetry.azi); display.setCursor(4, 14); display.print(buf);
  display.setTextSize(1); display.drawCircle(45, 16, 2, 1); display.setCursor(53, 18); display.print(getDirection(telemetry.azi));

  formatFloat6(telemetry.roll, buf); display.setCursor(40, 35); display.print(buf);
  formatFloat6(telemetry.pitch, buf); display.setCursor(40, 46); display.print(buf);
  formatYaw5(telemetry.yaw, buf); display.setCursor(42, 57); display.print(buf);

  display.drawBitmap(86, 57, image_Pin_star_bits, 7, 7, 1);
  display.setCursor(97, 57); display.print(cmd.laserEnabled ? ": ON " : ": OFF");
}

void drawScreen3() {
  display2.setTextColor(1); display2.setTextSize(1);
  display2.setCursor(0, 0);    display2.print("CONDITIONS");
  display2.setCursor(5, 28);   display2.print("Pressure");
  display2.setCursor(55, 17);  display2.print("hPa");
  display2.setCursor(5, 57);   display2.print("Altitude");
  display2.setCursor(56, 47);  display2.print("Mts");
  display2.setCursor(120, 52); display2.print("%");

  display2.drawRect(76, 0, 52, 64, 1); display2.drawLine(77, 12, 126, 12, 1); display2.drawLine(77, 38, 126, 38, 1);
  display2.drawBitmap(81, 43, image_weather_humidity_white_bits, 11, 16, 1);
  display2.drawBitmap(108, 18, image_weather_temperature_bits, 16, 16, 1);

  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 0)) {
      int h = timeinfo.tm_hour; int m = timeinfo.tm_min; bool isPM = (h >= 12);
      int dispH = h % 12; if (dispH == 0) dispH = 12;
      char timeBuf[12]; sprintf(timeBuf, "%2d%c%02d %s", dispH, toggleState ? ':' : ' ', m, isPM ? "PM" : "AM");
      display2.setCursor(78, 3); display2.print(timeBuf);
  } else {
      display2.setCursor(78, 3); display2.print("--:--");
  }

  char buf[16];
  display2.setTextSize(2); 
  sprintf(buf, "%4d", (int)telemetry.pressure);
  display2.setCursor(3, 11); display2.print(buf);
  
  sprintf(buf, "%4d", (int)telemetry.baroAlt); 
  display2.setCursor(6, 40); display2.print(buf);
  
  display2.setTextSize(2); 
  sprintf(buf, "%2d", (int)telemetry.temp); 
  display2.setCursor(82, 19); display2.print(buf);
  
  sprintf(buf, "%2d", (int)telemetry.humidity); 
  display2.setCursor(95, 44); display2.print(buf);
}

// =========================================================================
// SETUP
// =========================================================================
void setup() {
  Serial.begin(115200);
  
  // 1. INSTANT LED POWER-ON VISUAL
  pixels.begin();
  pixels.setBrightness(50);
  pixels.setPixelColor(0, pixels.ColorHSV(0, 255, 255));
  pixels.show();

  // 2. INITIALIZE PINS
  pinMode(PIN_JOY1_SW, INPUT_PULLUP); pinMode(PIN_JOY2_SW, INPUT_PULLUP);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP); pinMode(PIN_ENC_DT, INPUT_PULLUP); pinMode(PIN_ENC_SW, INPUT_PULLUP);
  pinMode(PIN_ESTOP, INPUT_PULLUP); pinMode(PIN_BUZZER, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), encoderISR, CHANGE);

  // 3. INITIALIZE SCREENS & CLOCK
  Wire.begin(I2C_SDA, I2C_SCL); Wire.setClock(400000); 
  tmClock.setBrightness(0x0f);
  
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3D)) Serial.println("Display 1 failed");
  else { display.setTextColor(SSD1306_WHITE); display.setTextWrap(false); }

  if(!display2.begin(SSD1306_SWITCHCAPVCC, 0x3C)) Serial.println("Display 2 failed");
  else { display2.setTextColor(SSD1306_WHITE); display2.setTextWrap(false); }

  // 4. INITIALIZE RTC & ESP-NOW
  Rtc.Begin();
  RtcDateTime rtcNow = Rtc.GetDateTime();
  if (rtcNow.IsValid()) {
      struct tm t = {0};
      t.tm_year = rtcNow.Year() - 1900; t.tm_mon = rtcNow.Month() - 1; t.tm_mday = rtcNow.Day();
      t.tm_hour = rtcNow.Hour(); t.tm_min = rtcNow.Minute(); t.tm_sec = rtcNow.Second();
      time_t epoch = mktime(&t); struct timeval tv = {epoch, 0}; settimeofday(&tv, NULL);
  }

  for(int i=0; i<10; i++) batHistory[i] = analogRead(PIN_BATTERY);

  WiFi.mode(WIFI_STA); esp_now_init();
  esp_now_register_send_cb(OnDataSent); 
  esp_now_register_recv_cb(OnDataRecv);
  esp_now_peer_info_t peerInfo; memset(&peerInfo, 0, sizeof(peerInfo)); 
  memcpy(peerInfo.peer_addr, trackerAddress, 6); peerInfo.channel = 0; peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);

  xTaskCreatePinnedToCore(NetworkTask, "NetTask", 4000, NULL, 1, NULL, 0);

  // 5. DRAW SCREENS IMMEDIATELY SO THEY APPEAR AT T=0
  display.clearDisplay(); display2.clearDisplay();
  drawScreen1();
  drawScreen3();
  display.display(); display2.display();

  // 6. MARK BOOT ANIMATION START TIME & TRIGGER FIRST AUDIO NOTE
  bootStartTime = millis();
  nextNoteEvent = bootStartTime + bootMelody[1]; 
  if (!cmd.silentMode) tone(PIN_BUZZER, bootMelody[0]);
}

// =========================================================================
// MAIN LOOP
// =========================================================================
void loop() {
  unsigned long now = millis();

  // --- 1. NON-BLOCKING BOOT ANIMATION (1 SECOND) ---
  if (isBooting) {
    if (now - bootStartTime >= 1000) {  
      isBooting = false; // Boot complete!
      pixels.clear(); 
      pixels.show();
      tmClock.clear(); 
      noTone(PIN_BUZZER);
    } else {
      
      // A. NON-BLOCKING MELODY
      if (!cmd.silentMode && melodyIndex < 8) {
        if (now >= nextNoteEvent) {
          if (isNoteGap) {
            isNoteGap = false;
            melodyIndex += 2;
            if (melodyIndex < 8) {
              tone(PIN_BUZZER, bootMelody[melodyIndex]);
              nextNoteEvent = now + bootMelody[melodyIndex + 1];
            }
          } else {
            noTone(PIN_BUZZER);
            isNoteGap = true;
            nextNoteEvent = now + 20; // 20ms articulation gap
          }
        }
      }

      // B. 240 RPM NEOPIXEL COMET (Updates every 31ms)
      if (now - lastLedStepTime >= 31) {
        lastLedStepTime = now;
        
        for(int i = 0; i < pixels.numPixels(); i++) {
          uint32_t c = pixels.getPixelColor(i);
          uint8_t r = (uint8_t)(c >> 16); uint8_t g = (uint8_t)(c >>  8); uint8_t b = (uint8_t)c;
          pixels.setPixelColor(i, (r * 140) / 256, (g * 140) / 256, (b * 140) / 256);
        }
        
        pixels.setPixelColor(cometHeadIndex, pixels.ColorHSV(cometHue, 255, 255));
        pixels.show();
        cometHeadIndex = (cometHeadIndex + 1) % 8;
        cometHue = (cometHue + 2048) % 65536;
      }

      // C. TM1637 SPINNING OUTER SEGMENTS (Updates every 40ms = 25 FPS)
      if (now - lastClockStepTime >= 40) {
        lastClockStepTime = now;
        uint8_t segs[] = { spinSegments[clockSpinIndex], spinSegments[clockSpinIndex], spinSegments[clockSpinIndex], spinSegments[clockSpinIndex] };
        tmClock.setSegments(segs);
        clockSpinIndex = (clockSpinIndex + 1) % 6;
      }
    }
  } 

  // --- 2. STANDARD SYSTEM LOGIC (RUNS AFTER BOOT) ---
  if (!isBooting) {
    // UPDATE TM1637 CLOCK
    struct tm timeinfo;
    if (getLocalTime(&timeinfo, 0)) {
        int h = timeinfo.tm_hour; int m = timeinfo.tm_min;
        int dispH = h % 12; if (dispH == 0) dispH = 12;
        int timeValue = (dispH * 100) + m;
        uint8_t dots = toggleState ? 0b01000000 : 0x00;
        tmClock.showNumberDecEx(timeValue, dots, true);
    }

    // STANDARD NEOPIXEL MATRIX LOGIC
    static uint32_t lastColors[8] = {0};
    bool ledChanged = false;
    uint32_t newColors[8];
    
    if (!cmd.trackingOn) { newColors[0] = pixels.Color(255, 0, 0); } else { newColors[0] = cmd.trackingDirForward ? pixels.Color(152, 255, 152) : pixels.Color(127, 255, 212); }
    newColors[1] = (cmd.eStopActive || telemetry.eStopActive) ? pixels.Color(255, 0, 0) : pixels.Color(0, 255, 0);

    bool isJoy1Moving = (cmd.joy1_X != 0 || cmd.joy1_Y != 0);
    bool isJoy2Moving = (cmd.joy2_X != 0 || cmd.joy2_Y != 0);
    if (cmd.driveMode == 0) { newColors[2] = isJoy2Moving ? pixels.Color(0, 128, 255) : pixels.Color(0, 0, 255); } else { newColors[2] = isJoy2Moving ? pixels.Color(255, 105, 180) : pixels.Color(128, 0, 128); }

    if (isTransitioning) { newColors[3] = pixels.Color(255, 0, 0); } else { newColors[3] = (currentScreen == 0) ? pixels.Color(255, 255, 0) : pixels.Color(0, 255, 0); }

    newColors[4] = networkFailed ? pixels.Color(255, 0, 0) : (trackerReceivedData ? pixels.Color(0, 255, 0) : pixels.Color(255, 200, 0));
    newColors[5] = pixels.ColorHSV((localEncCount * 50) % 65535, 255, 255);
    newColors[6] = cmd.laserEnabled ? pixels.Color(0, 255, 0) : pixels.Color(255, 0, 0);
    newColors[7] = cmd.fanEnabled ? pixels.Color(0, 255, 0) : pixels.Color(255, 0, 0);

    for(int i=0; i<8; i++) { if(newColors[i] != lastColors[i]) { ledChanged = true; lastColors[i] = newColors[i]; } }
    if (ledChanged) { for(int i=0; i<8; i++) pixels.setPixelColor(i, newColors[i]); pixels.show(); }
  }

  // --- 3. BACKGROUND HARDWARE (RUNS ALWAYS) ---
  static int8_t last_j1x = 0, last_j1y = 0, last_j2x = 0, last_j2y = 0;
  static long last_enc = 0;

  int rawJ1X = analogRead(PIN_JOY1_X); int rawJ1Y = analogRead(PIN_JOY1_Y);
  int rawJ2X = analogRead(PIN_JOY2_X); int rawJ2Y = analogRead(PIN_JOY2_Y);

  cmd.joy1_X = mapJoyZone(rawJ1X);
  cmd.joy1_Y = mapJoyZone(rawJ1Y);
  cmd.joy2_X = mapJoyZone(rawJ2X);
  cmd.joy2_Y = mapJoyZone(rawJ2Y);
  
  cmd.eStopActive = (digitalRead(PIN_ESTOP) == LOW);

  if (cmd.joy1_X != last_j1x || cmd.joy1_Y != last_j1y) { beep(1800, 15); last_j1x = cmd.joy1_X; last_j1y = cmd.joy1_Y; }
  if (cmd.joy2_X != last_j2x || cmd.joy2_Y != last_j2y) { beep(2200, 15); last_j2x = cmd.joy2_X; last_j2y = cmd.joy2_Y; }
  if (localEncCount != last_enc) { beep(3500, 10); last_enc = localEncCount; }

  if (cmd.trackingOn) { 
    if (cmd.joy1_X == 2) cmd.trackingDirForward = true;
    if (cmd.joy1_X == -2) cmd.trackingDirForward = false;
  }

  batHistory[batIndex] = analogRead(PIN_BATTERY);
  batIndex = (batIndex + 1) % 10;
  long batSum = 0; for(int i=0; i<10; i++) batSum += batHistory[i];
  batteryPct = map(batSum/10, 2400, 4095, 0, 100); 
  if(batteryPct > 100) batteryPct = 100; if(batteryPct < 0) batteryPct = 0;

  // --- POTENTIOMETER & OLED BRIGHTNESS CONTROL ---
  int potRaw = analogRead(PIN_POT);
  if (abs(potRaw - lastPotValue) > 100 || lastPotValue == -999) {
    // 1. Calculate the 1-to-8 UI Level
    currentBrightnessLevel = (potRaw / 512) + 1;
    if (currentBrightnessLevel > 8) currentBrightnessLevel = 8;
    lastPotValue = potRaw;

    // 2. Map the 1-8 level to the exponential Gamma Curve
    // (We use currentBrightnessLevel - 1 because arrays start at index 0)
    uint8_t oledContrast = oledGammaCurve[currentBrightnessLevel - 1]; 

    // 3. Send direct hardware commands to both screens
    display.ssd1306_command(SSD1306_SETCONTRAST);
    display.ssd1306_command(oledContrast);
    
    display2.ssd1306_command(SSD1306_SETCONTRAST);
    display2.ssd1306_command(oledContrast);
  }

  bool b1 = digitalRead(j1_btn.pin); if (b1 == LOW && j1_btn.lastState == HIGH) { j1_btn.pressTime = now; j1_btn.longPressTriggered = false; } else if (b1 == LOW && j1_btn.lastState == LOW && now - j1_btn.pressTime > 500 && !j1_btn.longPressTriggered) { onJoy1Long(); j1_btn.longPressTriggered = true; } else if (b1 == HIGH && j1_btn.lastState == LOW && now - j1_btn.pressTime > 50 && !j1_btn.longPressTriggered) { onJoy1Short(); } j1_btn.lastState = b1;
  bool b2 = digitalRead(j2_btn.pin); if (b2 == LOW && j2_btn.lastState == HIGH) { j2_btn.pressTime = now; j2_btn.longPressTriggered = false; } else if (b2 == LOW && j2_btn.lastState == LOW && now - j2_btn.pressTime > 500 && !j2_btn.longPressTriggered) { onJoy2Long(); j2_btn.longPressTriggered = true; } else if (b2 == HIGH && j2_btn.lastState == LOW && now - j2_btn.pressTime > 50 && !j2_btn.longPressTriggered) { onJoy2Short(); } j2_btn.lastState = b2;
  bool b3 = digitalRead(enc_btn.pin); if (b3 == LOW && enc_btn.lastState == HIGH) { enc_btn.pressTime = now; enc_btn.longPressTriggered = false; } else if (b3 == LOW && enc_btn.lastState == LOW && now - enc_btn.pressTime > 500 && !enc_btn.longPressTriggered) { onEncLong(); enc_btn.longPressTriggered = true; } else if (b3 == HIGH && enc_btn.lastState == LOW && now - enc_btn.pressTime > 50 && !enc_btn.longPressTriggered) { onEncShort(); } enc_btn.lastState = b3;

  // 4. TIMERS & SCREEN DRAWING
  if (now - lastFastUpdate >= 250) { lastFastUpdate = now; animFrame = (animFrame > 9) ? 0 : animFrame + 1; }
  if (now - lastSlowUpdate >= 1000) { lastSlowUpdate = now; toggleState = !toggleState; }

  display.clearDisplay(); display2.clearDisplay();

  if (isTransitioning) {
    display.setTextSize(2); display.setCursor(16, 24); 
    display.print("Screen "); display.print(currentScreen + 1);
    if (now - transitionStart >= 400) isTransitioning = false;
  } else {
    if (currentScreen == 0) drawScreen1(); else drawScreen2();
  }
  
  drawScreen3();
  display.display(); display2.display();
}