/*
  ==========================================================================
  SMART CLASSROOM ENERGY SAVER
  Automatic Occupancy Detection and Fan Control System
  ==========================================================================
  Board        : Arduino Uno (ATmega328P)
  Inputs       : 2 x PIR motion sensors (digital output, HIGH = motion)
  Output 1     : Relay module, channel 1 (switches the fan circuit)
  Output 2     : 16x2 LCD (I2C or parallel - choose below)
  LCD LIBRARY NEEDED
    - I2C LCD      : "LiquidCrystal I2C" library (Library Manager) + Wire (built in)
    - Parallel LCD : "LiquidCrystal" library (built in with Arduino IDE)
  IMPORTANT - CHECK YOUR REAL HARDWARE BEFORE UPLOADING
    1. LCD type (I2C or parallel) and, for I2C, its address (0x27 or 0x3F are
       common, but scan your module - see the I2C scanner in the report).
    2. Relay active level (does the relay switch ON with LOW or HIGH?).
    3. PIR module warm-up time and supply voltage from its datasheet.
  ==========================================================================
*/
// -----------------------------------------------------------------------
// 1. HARDWARE CONFIGURATION  (edit these lines to match your real hardware)
// -----------------------------------------------------------------------
// LCD type:  1 = I2C LCD (4 pins: GND, VCC, SDA, SCL)
//            0 = Parallel LCD (16-pin HD44780 type)
#define USE_I2C_LCD 1
// Relay logic:  1 = ACTIVE LOW  (relay switches ON when the IN pin is LOW)
//               0 = ACTIVE HIGH (relay switches ON when the IN pin is HIGH)
// Many red opto-isolated relay boards are active LOW, but VERIFY yours by
// testing with a low-voltage load or by watching the relay LED and click.
#define RELAY_ACTIVE_LOW 1
KPR Institute of Engineering and Technology (Autonomous) – Project Report Smart Classroom Energy Saver
18
// Arduino pin numbers used in this project
const uint8_t PIR1_PIN  = 2;   // PIR sensor 1 OUT  -> Arduino D2
const uint8_t PIR2_PIN  = 3;   // PIR sensor 2 OUT  -> Arduino D3
const uint8_t RELAY_PIN = 8;   // Relay IN1         -> Arduino D8
// LCD size
const uint8_t LCD_COLUMNS = 16;
const uint8_t LCD_ROWS    = 2;
#if USE_I2C_LCD
  // I2C LCD: SDA -> A4, SCL -> A5 on Arduino Uno (fixed by the hardware)
  #include <Wire.h>
  #include <LiquidCrystal_I2C.h>
  const uint8_t LCD_I2C_ADDRESS = 0x27;            // change to 0x3F etc. if needed
  LiquidCrystal_I2C lcd(LCD_I2C_ADDRESS, LCD_COLUMNS, LCD_ROWS);
#else
  // Parallel LCD wiring used in this design (4-bit mode):
  // RS -> D12, E -> D11, D4 -> D10, D5 -> D9, D6 -> D6, D7 -> D5
  #include <LiquidCrystal.h>
  LiquidCrystal lcd(12, 11, 10, 9, 6, 5);          // (RS, E, D4, D5, D6, D7)
#endif
// -----------------------------------------------------------------------
// 2. TIMING SETTINGS
// -----------------------------------------------------------------------
// Time given to the PIR sensors to settle after power-up.
// Many PIR modules need about 30-60 seconds; check your datasheet.
const unsigned long WARMUP_TIME_MS = 60000UL;
// Absence timeout: how long with NO motion before the room is called EMPTY.
// 30 seconds is convenient for a demonstration.
// For real classroom use choose a longer time (for example 10 minutes
// = 600000UL) so that a person sitting still does not lose the fan.
const unsigned long ABSENCE_TIMEOUT_MS = 30000UL;
KPR Institute of Engineering and Technology (Autonomous) – Project Report Smart Classroom Energy Saver
19
// Short pause between sensor reads (keeps the loop calm, does not block timing)
const unsigned long LOOP_DELAY_MS = 50UL;
// -----------------------------------------------------------------------
// 3. RELAY LEVELS (derived from the setting above)
// -----------------------------------------------------------------------
#if RELAY_ACTIVE_LOW
  const uint8_t RELAY_ON_LEVEL  = LOW;
  const uint8_t RELAY_OFF_LEVEL = HIGH;
#else
  const uint8_t RELAY_ON_LEVEL  = HIGH;
  const uint8_t RELAY_OFF_LEVEL = LOW;
#endif
// -----------------------------------------------------------------------
// 4. PROGRAM STATE
// -----------------------------------------------------------------------
enum RoomState { ROOM_EMPTY, ROOM_OCCUPIED };
RoomState     roomState      = ROOM_EMPTY;  // current classroom status
unsigned long lastMotionTime = 0;           // millis() value at the last motion
// -----------------------------------------------------------------------
// 5. HELPER FUNCTIONS
// -----------------------------------------------------------------------
// Switch the fan relay ON or OFF using the correct active level.
void setFan(bool fanOn) {
  digitalWrite(RELAY_PIN, fanOn ? RELAY_ON_LEVEL : RELAY_OFF_LEVEL);
}
// Show the classroom status on the LCD.
// "CLASSROOM OCCUPIED" has 18 characters, which does not fit on one
// 16-character row, so the text is split over the two rows.
// This function is called ONLY when the status changes, so the LCD does
// not flicker from repeated updates.
void showStatus(RoomState state) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("CLASSROOM");
  lcd.setCursor(0, 1);
  lcd.print(state == ROOM_OCCUPIED ? "OCCUPIED" : "EMPTY");
}
KPR Institute of Engineering and Technology (Autonomous) – Project Report Smart Classroom Energy Saver
20
// -----------------------------------------------------------------------
// 6. SETUP - runs once after power-up or reset
// -----------------------------------------------------------------------
void setup() {
  // Set the relay to OFF *before* making the pin an output, so that the
  // relay (and fan) does not click ON for a moment during start-up.
  digitalWrite(RELAY_PIN, RELAY_OFF_LEVEL);
  pinMode(RELAY_PIN, OUTPUT);
  // PIR outputs are digital inputs
  pinMode(PIR1_PIN, INPUT);
  pinMode(PIR2_PIN, INPUT);
  Serial.begin(9600);                       // optional: helps with testing
  // Initialise the LCD (different calls for I2C and parallel types)
#if USE_I2C_LCD
  lcd.init();
  lcd.backlight();
#else
  lcd.begin(LCD_COLUMNS, LCD_ROWS);
#endif
  // Tell the user the PIR sensors are warming up
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SENSORS WARMING");
  lcd.setCursor(0, 1);
  lcd.print("PLEASE WAIT...");
  delay(WARMUP_TIME_MS);                    // blocking delay is fine in setup()
  // After warm-up, start with an EMPTY classroom and the fan OFF
  roomState      = ROOM_EMPTY;
  lastMotionTime = millis();
  setFan(false);
  showStatus(roomState);
  Serial.println(F("System ready: classroom EMPTY, fan OFF"));
}
// -----------------------------------------------------------------------
// 7. MAIN LOOP - runs again and again
// -----------------------------------------------------------------------
void loop() {
  // Step 1: read both PIR sensors; motion from EITHER sensor counts
  bool motionDetected = (digitalRead(PIR1_PIN) == HIGH) ||
                        (digitalRead(PIR2_PIN) == HIGH);
  unsigned long now = millis();
  if (motionDetected) {
    // Step 2: motion seen -> remember the time (this restarts the timeout)
    lastMotionTime = now;
    // Step 3: if the room was not already OCCUPIED, change the status once
    if (roomState != ROOM_OCCUPIED) {
      roomState = ROOM_OCCUPIED;
      setFan(true);                         // relay ON  -> fan runs
      showStatus(roomState);                // LCD: CLASSROOM / OCCUPIED
      Serial.println(F("Motion detected: OCCUPIED, fan ON"));
    }
  }
  else if (roomState == ROOM_OCCUPIED &&
           (now - lastMotionTime) >= ABSENCE_TIMEOUT_MS) {
    // Step 4: no motion for the whole timeout -> room is EMPTY
    // (now - lastMotionTime stays correct even when millis() rolls over)
    roomState = ROOM_EMPTY;
    setFan(false);                          // relay OFF -> fan stops
    showStatus(roomState);                  // LCD: CLASSROOM / EMPTY
    Serial.println(F("Timeout reached: EMPTY, fan OFF"));
  }
  delay(LOOP_DELAY_MS)
