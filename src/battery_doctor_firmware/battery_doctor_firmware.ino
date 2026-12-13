/**
 * @file battery_doctor_firmware.ino
 * @brief Programmable electronic battery testing and health assessment system.
 *
 * Monitors battery voltage, current, and power using the INA219 sensor.
 * Measures electronic load temperature using an NTC thermistor.
 * Controls an electronic load and displays real-time measurements and
 * battery performance assessments on an SH1106 128x64 OLED display.
 * Implements necessary safety protections and fault detection mechanisms.
 *
 * @author SHAHED ISLAM SWAPNW
 * @date 2026-12-13
 * @version 1.0.0
 */

// ============================================================================
// Libraries
// ============================================================================
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <Adafruit_INA219.h>

/**
 * @defgroup PIN_DEF I/O Definitions
 * @brief Defined the utilized I/O pins
 * @{
*/
#define mosfetGate 5  ///< Mosfet Gate Pin is connected to PWM Capable D5 with a 220Ω series resistor and a 10kΩ pull dwon resistor is connected from Gate to Source (GND)
#define pushBTN 7     ///< The onboard push button is connected to D7 with a pulldown resistor
#define blueLED 10    ///< Blue LED's positive side is connected to the Digital Pin 10 (PB10) with a series resistor of 220Ω
#define greenLED 11   ///< Green Blue LED's positive side is connected to the Digital Pin 10 (PB10) with a series resistor of 220Ω
#define redLED 12     ///< Red Blue LED's positive side is connected to the Digital Pin 10 (PB10) with a series resistor of 220Ω
#define ntcPin A0     ///< NTC Thermistor connected at Analog Pin 0. See @ref getTemperature() for wiring.
/** @} */

/** @name SH1106
 * @brief Display Information
 * @{
*/
#define oledAddress 0x3C  ///< I2C address of the Display
#define oledWidth 128     ///< Maximum pixel count along the width
#define oledHeight 64     ///< Maximum pixel count along the length
#define haveRST -1        ///< There is no RST pin on the Display
/** @}*/

/** @name INA219
 * @brief Sensor Information
 * @{
*/
#define ina219Address 0x40      ///< I2C Addres of the Sensor
#define configREGaddress 0x00   ///< Configuration register address of the sensor
/** @}*/

/** @brief SH1106G 128x64 I2C OLED display object. */
Adafruit_SH1106G oled(oledWidth, oledHeight, &Wire, haveRST);

/** @brief INA219 sensor object. */
Adafruit_INA219 ina219(ina219Address);

/**
 * @defgroup Functions Defined Functions
 * @brief Function definitions at the starting, used in this code.
 * @{
*/
void resetAll();
void setOLED();
void setINA219();
bool isSourcePresent(float threshold = 0.5);
void ledDriver(uint8_t pin, uint8_t mode = 2);
void bootUpLogo(int duration = 1000);
void drawHeader();
void drawResultsHeader(int8_t page);
void showVoltage(float v);
void showEnergy();
void firstPage(bool status = false);
void startPage();
bool prePage(uint8_t msg);
void updateScreen();
void showResults();
void resultPage1();
void resultPage2();
void resultPage3();
void resultPage4();
float average_current(uint8_t sample = 128);
float getTemperature(float adc);
bool scanFaults(bool doScan = true, float p = 0, float i = 0);
void piDriver();
/** @}*/

/**
 * @brief Setup function runs only once at the starting.
*/
void setup() {
  // Set PIN/PORT Directions.
  pinMode(mosfetGate, OUTPUT);
  pinMode(pushBTN, INPUT);
  pinMode(blueLED, OUTPUT);
  pinMode(greenLED, OUTPUT);
  pinMode(redLED, OUTPUT);
  pinMode(ntcPin, INPUT);

  // Set Serial Monitor for Display or Sensor of error.
  Serial.begin(115200);
  Wire.begin();

  // Start OLED.
  setOLED();

  // Start INA219 Sensor.
  setINA219();

  // Reset All at boot.
  resetAll();

  // Show the boot up logo for 3s = 3000ms.
  bootUpLogo(3000);
}

/**
 * @defgroup Constants Firmware Constants
 * @brief Constant declarations.
 * @note Do not change anything without following the individual comment.
 * @{
*/
const float loadR = 10 + 0.1 + 0.1;   ///< Load Resistance: 10Ω is the onboard load, 0.1Ω is the current shunt of the sensor, and 0.1Ω is the wire and MOSFET Drain to Source resistance.
const float ki = 0.025;               ///< Integral gain.
const int8_t PI_HOLD = 8;             ///< Hold the Driver with Feed Forward value for 8 steps. Do not change.
const float targetPower_mW = 1000.0;   ///< should not be greater than 1.5W (1500.0 mW); otherwise hardware can not handle it.
const float overIlim_mA = 1000.0;     ///< Over Current Limit: 1A (1000mA). Do not Change.
const int8_t testDuration = 5;        ///< Test Duration: 5 minute and maximum 10 minute.
const float R2 = 9800.0;              ///< The onboard R2 of the voltage divider was measured 9.8 kΩ.
const float R0 = 8460.0;              ///< The R0 of the NTC at 25°C was measured 8.46 kΩ.
const float beta = 3637.0;            ///< Estimated general beta co-efficient for the NTC.
/** @}*/

float shunt_voltage = 0;        ///< Shunt Voltage in V, during calculation it is divided by 1000 to convert mV to V.
float open_voltage = 0;         ///< Test starting time source voltage in V.
float loaded_voltage = 0;       ///< During Test time source voltage in V.
float final_voltage = 0;        ///< After the Test, source voltage in V.

float current_mA = 0;           ///< Current in mA.
float i_max = 0;                ///< Maximum current tracker in mA.
float i_min = 999;              ///< Minimum current tracker in mA.

float intR_ohm = NAN;           ///< Internal Resistance of the Source in Ω.
float load_temp = 0;            ///< Temperature of the Load Resistance.

float power_mW = 0;             ///< Power consumed in mW. Calculated using P = V * I.
float charge_C = 0.0;           ///< Totale charge count in Coulumb.
float energy_J = 0.0;           ///< Total Energy wasted as heat in Joule.

double i_avg = 0;               ///< Moving Average Current flow in mA.
double p_avg = 0;               ///< Moving Average Power wasted in mW.
uint16_t counter = 0;           ///< Sample Counter to calculated moving average.

int8_t m = testDuration;        ///< minute tracker.
int8_t s = 0;                  ///< second tracker.
unsigned long lastRefresh = 0;  ///< Last refreshed time of the Display.
unsigned long lastUpdate = 0;   ///< Last data updated time from the sensor.

int8_t lastStatus = -1;         ///< to prevent continuous drawing when OFFLINE.
bool isPIsetteled = false;      ///< to wait till PI driver setteles near the target.

/**
 * @brief Loop function, runs continuously after setup is complete.
*/
void loop() {
  bool sourceStatus = isSourcePresent();  // Get the source status. is it present or not.
  firstPage(sourceStatus);  // Show informations on the display.

  // If source found then starts the main task.
  if (sourceStatus) {
    float i_offset = average_current(); // Get the offset current reading.

    // If the i_offset is NAN then fallback.
    if (isnan(i_offset)) {
      resetAll();
      return;
    }

    // Source Present and got a offset reading, now go for the continuous loop till source is present.
    while (true) {
      ledDriver(redLED, 0);   // Turn off the RED LED.
      ledDriver(greenLED, 1); // Turn on the Green LED to show that system is ready to start the test.

      shunt_voltage = ina219.getShuntVoltage_mV() / 1000; //Get the shunt voltage.
      open_voltage = ina219.getBusVoltage_V();  // Get the bus voltage.
      open_voltage += shunt_voltage;  // Add the bus voltage and shunt voltage for full source voltage.

      // Draw the Test Starting Home Page
      startPage();

      // Wait for the button to press.
      if (digitalRead(pushBTN) == HIGH) {
        while(digitalRead(pushBTN) == HIGH) {}  // Wait for the button to release.
        if (!prePage(1)) { resetAll(); return; }  // Show a pre stage before starting, if the stage didn't completed succefully then fallback with a reset.

        // Pre Stage completed successfully
        ledDriver(greenLED, 0); // Drive the green LED LOW.
        ledDriver(blueLED, 1);  // Turn the BLUE LED on as On-Going test indication.

        unsigned long delta_T = millis(); // Track the time difference (ΔT) to calculate the Energy and Charge Accurately.
        uint16_t adc_sum = 0; // ADC Sum of A0 pin, read from the NTC
        uint8_t adcSample= 0; // ADC Sample counter

        // As soon as the button is pressed Abort the test.
        while (digitalRead(pushBTN) == LOW) {
          // Read the INA219 Sensor Data in each 50 mili-second
          if (millis() - lastUpdate >= 50) {
            lastUpdate = millis();  // Update the new time

            shunt_voltage = ina219.getShuntVoltage_mV() / 1000; // Read the shunt voltage in V
            loaded_voltage = ina219.getBusVoltage_V();  // Read the bus voltage
            loaded_voltage += shunt_voltage;  // add the bus voltage and shunt voltage to get the source voltage during load
            current_mA = ina219.getCurrent_mA() - i_offset; // get the current after eliminating the offset.
            if (current_mA < 0) current_mA = 0.00;  // if current goes to negative then clamp it to 0.
            power_mW = loaded_voltage * current_mA; // Calculate the power using P= V * I formula in miliWatt (mW).

            // Drive the MOSFET immedieately after the power calculation.
            piDriver();

            charge_C += ((current_mA * (millis() - delta_T)) / 1000000.0);  // Adding the Charges of ΔT time means of each 50 mili-seconds. Charge, Q = I * t
            energy_J += ((loaded_voltage * current_mA * (millis() - delta_T)) / 1000000.0); // Adding the Energy of ΔT time means of each 50 mili-seconds. Energy, E = V * I * t
            delta_T = millis(); // After calculating for ΔT time update it to the current time.

            // After PI Driver setteled near the target now go for maximum current, minimum current, moving averages of current and power
            if (isPIsetteled) {
              if (current_mA > i_max) { i_max = current_mA; }
              if (current_mA < i_min) { i_min = current_mA; }

              counter++;
              i_avg = i_avg + ((current_mA - i_avg) / counter);
              p_avg = p_avg + ((power_mW - p_avg) / counter);

              if (!scanFaults(true, power_mW, current_mA)) { resetAll(); return; }  // Scan for faults, In case of fault get out of the test.
            }
            
            adc_sum += analogRead(A0);  // Read the ADC value of the NTC
            adcSample++; // Count the sample added.
          }

          // After every 1s update the screen to the latest value.
          if (millis() - lastRefresh >= 1000) {
            lastRefresh = millis(); // Update the new time

            // Calculate the Load Temperature and reset the ADC stored values for new average.
            load_temp = getTemperature(adc_sum / adcSample); adc_sum = 0; adcSample = 0;

            // Now update the Screen.
            updateScreen();

            // track the test running time
            if (s == 0) {
              m--;
              s = 60;
            }
            s--;

            // After the first ten seconds calculate the internal resistance of the source for once.
            if (s == 49 && m == testDuration-1) {
              // 59 to 49; 10 sec elapsed; now map the DCIR (DC Internal Resistance)
              intR_ohm = (open_voltage - ina219.getBusVoltage_V() - (ina219.getShuntVoltage_mV() / 1000)) / ((ina219.getCurrent_mA() - i_offset) / 1000);
              isPIsetteled = true;
            }

            // m == -1 means full test time elapsed, stop the test, show results and prepare for exit.
            if (m == -1) {
              digitalWrite(mosfetGate, LOW);  // Stop the MOSFET immedietly.
              if (!prePage(2)) { resetAll(); return; }  // If Pre stage fails before showing results, fall back with a reset.

              // Turn on all LED as a succeful TEST complete indication
              ledDriver(redLED, 1);
              ledDriver(greenLED, 1);
              ledDriver(blueLED, 1);

              shunt_voltage = ina219.getShuntVoltage_mV() / 1000; // Get the final shunt voltage after the test
              final_voltage = ina219.getBusVoltage_V(); // Get the final bus voltage
              final_voltage += shunt_voltage; // Add the bus voltage and shunt voltage to get the recovered voltage after the test.
              showResults();  // Show the findings

              resetAll(); // Now reset all

              return; // Get out
            }
          }

          // During test if source goes for 0.2s abort the test
          if (!isSourcePresent()) {
            delay(200);
            if (!isSourcePresent()) {
              resetAll();
              return;
            }
          }
        }

        // Button pressed, loop breaks, comes here, resets all and gets out
        resetAll();
        return;
      }

      // At Test Starting Home Page, before starting test, if source is gone fallback with a reset
      if (!isSourcePresent()) {
        delay(200);
        if (!isSourcePresent()) {
          resetAll();
          return;
        }
      }
    }
  }
}


// ============================================================================
// Custom Functions
// ============================================================================

/**
 * @brief make the Library ready to drive the SH1106 128px X 64px 1.3" I2C OLED Display
 *
 * If your oled display uses different address must change the @p oledAddress value.
 *
 * @note If error happens, all LED will blink one after another continuously untill it fixed, See the Serial Monitor.
 *
 * @see
 *      - setINA219()
 *      - ledDriver()
*/
void setOLED() {
  
  while (!oled.begin(oledAddress, true)) {
    Serial.println(F("OLED fail"));

    ledDriver(redLED);
    delay(333);
    ledDriver(redLED);
    ledDriver(greenLED);
    delay(333);
    ledDriver(greenLED);
    ledDriver(blueLED);
    delay(333);
    ledDriver(blueLED);
    // wait 0.999 and try again.
  }
  oled.clearDisplay();
}

/**
 * @brief make the Library ready to read/write the INA219 Bi-Directional Current Sensor
 *
 * This function first sets using the library defined function then this function does change the
 * "Configuration Register" manually
 *
 * @warning Do not call any setup function from the Adafruit Ina219 library after calling this function, this 
 * will cause malfunction.
 *
 * @note To change the configuration see the Hard Configure part of this function and also
 * be aware of the values. Take a look at the sensor's datasheet before doing anything.
 *
 * @see
 *      - setOLED()
 *      - ledDriver()
*/
void setINA219() {
  while (!ina219.begin()) {
    Serial.println(F("INA219 fail"));

    ledDriver(redLED);
    delay(333);
    ledDriver(redLED);
    ledDriver(greenLED);
    delay(333);
    ledDriver(greenLED);
    ledDriver(blueLED);
    delay(333);
    ledDriver(blueLED);
    // wait 0.999s and try again.
  }
  /**
   * Library Configuration
   * SOFT Configuration
  */
  ina219.setCalibration_32V_1A();
  
  /**
   * INA219 Configuration Register
   * HARD Configuration
  */
  Wire.beginTransmission(ina219Address);
  Wire.write(configREGaddress);
  Wire.write(0b00110110);  // bitRST: 0; bitNotUsed: 0; bitBRNG: 1; bitPG: 10; bitBADC(321): 110;
  Wire.write(0b11101111);  // bitBADC(0): 1; bitSADC: 1101; bitMODE: 111;
  Wire.endTransmission();
}

/**
 * @brief Checks the bus voltage and compares it against a minimum threshold.
 *
 * @param threshold Minimum bus voltage (in Volts) required to consider the source present.
 * @retval true  Source present (bus voltage >= @p threshold).
 * @retval false No source detected (bus voltage < @p threshold).
 *
 * @warning Avoid passing @p threshold too close to 0 V to avoid false triggers.
*/
bool isSourcePresent(float threshold) {
  return ina219.getBusVoltage_V() > threshold;
}

/**
 * @brief Turns on, turns off, or toggles an LED at the hardware register level.
 *
 * @param pin Target digital pin ( @c D10, @c D11, or @c D12 ).
 * @param mode Drive mode:
 *             - @c 0 : OFF
 *             - @c 1 : ON
 *             - @c 2 : Toggle current state
 *
 * @see resetAll()
*/
void ledDriver(uint8_t pin, uint8_t mode) {
  // Check that if the passed pin is within the range
  if (pin < 10 || pin > 12) {
    Serial.println(F("Wrong LED Pin. Please Check!"));
    return;
  }

  // Hardware Drive using BIT
  if (mode == 0) {
    PORTB &= ~_BV(pin - 8); // Clear the Bit
  } else if (mode == 1) {
    PORTB |= _BV(pin - 8);  // Set the Bit
  } else if (mode == 2) {
    PORTB ^= _BV(pin - 8);  // Toggle the Bit
  } else {
    Serial.println(F("Invalid LED Driver MODE!"));
    return;
  }
}

/**
 * @brief Show the LOGO at startup
 *
 * @param duration Time to keep the boot logo visible (in milliseconds).
 *
 * @note  If you change the logo @p logo16_glcd_bmp[], then must change the @p logoWidth and @p logoHeight.
 *        Also carefull about the position @c oled.drawBitmap(x, y, ...). Change the @p x and @p y accordingly.
*/
void bootUpLogo(int duration) {

  int logoWidth = 25;   // 25 Pixel Wide
  int logoHeight = 32;  // 32 Pixel Long

  static const unsigned char PROGMEM logo_bmp[] = { 0x01, 0xe0, 0x00, 0x00, 0x01, 0xf0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0xfc, 0x00, 0x00,
                                                           0x3f, 0xff, 0x00, 0x00, 0x7c, 0x07, 0x80, 0x00, 0x60, 0x01, 0xc0, 0x00, 0x67, 0xf8, 0xc0, 0x00,
                                                           0xcf, 0xfc, 0xc0, 0x00, 0xcf, 0xfc, 0xc0, 0x00, 0xcf, 0xfc, 0xc0, 0x00, 0xc0, 0x00, 0xc0, 0x00,
                                                           0xc0, 0x00, 0xc0, 0x00, 0xcf, 0xfc, 0xc0, 0x00, 0xcf, 0xfc, 0xc0, 0x00, 0xcf, 0xfc, 0xc0, 0x00,
                                                           0xcf, 0xc0, 0xc0, 0x00, 0xc0, 0x00, 0xc0, 0x00, 0xcf, 0x1e, 0x1e, 0x00, 0xcf, 0x3f, 0x3f, 0x00,
                                                           0xcf, 0x3f, 0x3f, 0x00, 0xcf, 0x7f, 0xff, 0x80, 0xc0, 0x7f, 0xff, 0x00, 0xc7, 0x3f, 0xff, 0x00,
                                                           0xcf, 0x3f, 0xff, 0x00, 0xcf, 0x9f, 0xfe, 0x00, 0xef, 0x9f, 0xfc, 0x00, 0x67, 0x8f, 0xfc, 0x00,
                                                           0x60, 0x07, 0xf8, 0x00, 0x7f, 0xf3, 0xf0, 0x00, 0x3f, 0xf8, 0xc0, 0x00, 0x07, 0xf8, 0x00, 0x00 };
  oled.clearDisplay();
  // miniature bitmap display
  oled.drawBitmap(9, 16, logo_bmp, logoWidth, logoHeight, SH110X_WHITE);

  // Show the system name in bigger font
  oled.setTextSize(2);
  oled.setTextColor(SH110X_INVERSE);
  oled.setCursor(39, 14);
  oled.print(F("BATTERY"));
  oled.fillRect(42, 31, 76, 20, SH110X_WHITE);
  oled.setCursor(45, 34);
  oled.print(F("DOCTOR"));
  oled.display();

  delay(duration); // wait for the time
  
  oled.clearDisplay();
  
  oled.display();
}

/**
 * @brief Draws a common header bar at the top of every OLED page.
 * 
 * @note This only writes to the display buffer; call @c oled.display() afterward
 *       to push the header to the screen.
 *
 * @see
 *      - firstPage()
 *      - startPage()
 *      - drawResultsHeader()
*/
void drawHeader() {
  oled.clearDisplay();
  oled.setTextColor(SH110X_WHITE);
  oled.setTextSize(1);
  oled.setCursor(22, 0);
  oled.print(F("BATTERY DOCTOR"));
  oled.drawFastHLine(0, 10, 128, SH110X_WHITE);
}

/**
 * @brief Draws the shared header bar at the top of every Result page.
 * 
 * @note This only writes to the display buffer; call @c oled.display() afterward
 *       to push the header to the screen.
 *
 * @see
 *      - resultPage1()
 *      - resultPage2()
 *      - resultPage3()
 *      - resultPage4()
*/
void drawResultsHeader(int8_t page) {
  oled.clearDisplay();
  oled.setCursor(0, 0);
  oled.print(F("Results ("));
  if (page == 1) { oled.write(86); }
  else if (page == 2) { oled.write(73); }
  else if (page == 3) { oled.write(80); }
  else if (page == 4) { oled.write(79); }
  oled.write(41);
  oled.setCursor(110, 0);
  if (page == 1) { oled.write(49); }
  else if (page == 2) { oled.write(50); }
  else if (page == 3) { oled.write(51); }
  else if (page == 4) { oled.write(52); }
  oled.print(F("/4"));
  oled.drawFastHLine(0, 10, 128, SH110X_WHITE);
}

/**
 * @brief Renders a voltage value on the OLED display using consistent formatting.
 *
 * @param v Voltage value to display (in Volts).
 *
 * @note This only writes to the display buffer; call @c oled.display() afterward
 *       to push the header to the screen.
 *
 * @see showEnergy()
*/
void showVoltage(float v) {
  // Show the Live Source voltage till 3 decimal points if it is less than 10. Greater than 10 show only 2 decimal points
  oled.print(v, (v < 10.0f) ? 3 : 2);
  oled.write(32); oled.write(86); //  writes "V"
}

/**
 * @brief Renders a energy value on the OLED display using consistent formatting.
 *
 * @note This only writes to the display buffer; call @c oled.display() afterward
 *       to push the header to the screen.
 *
 * @see showVoltage()
*/
void showEnergy() {
  if (energy_J < 1000) {
    oled.print(energy_J, (energy_J < 100) ? 2 : 1);
    oled.write(32);
    oled.write(74);  // writes "J"
  } else {
    oled.print(energy_J / 1000, 2);
    oled.write(32);
    oled.write(107);
    oled.write(74);  // writes "kJ"
  }
}

/**
 * @brief Renders the home page on the OLED display based on source availability.
 *
 * @param status Indicates whether a power source is detected:
 *               - @c true  : Source present; displays "TUNING".
 *               - @c false : No source present; displays "OFFLINE".
 *
 * @note In offline mode (@c false), the screen renders only once until @p status
 *       changes, avoiding unnecessary continuous I2C redraws by the MCU.
 *
 * @see drawHeader()
*/
void firstPage(bool status) {
  if (status == lastStatus) return;  // same as before: do nothing
  lastStatus = status;

  drawHeader();
  oled.setTextColor(SH110X_WHITE);
  oled.setTextSize(2);
  
  // Source is not present
  if (!status) {
    oled.setCursor(22, 29);
    oled.print(F("OFFLINE"));
  }
  // Source is Present
  else {
    oled.setCursor(10, 29);
    oled.print(F("TUNING..."));
  }
  oled.display();
}

/**
 * @brief Renders the test starting page on the OLED display.
 *
 * Displays the following pre-test parameters:
 * - Live source voltage.
 * - Preset target power setpoint for loading the source.
 * - Configured test duration.
 *
 * @see drawHeader()
*/
void startPage() {
  drawHeader();

  // Show the begin instruction
  oled.setCursor(22, 55);
  oled.print(F("Ready to Begin"));

  oled.setCursor(0, 16);
  oled.print(F("Source Volt: "));
  showVoltage(open_voltage);

  // Show the target power setpoint in mW if less than 1000 and in W if greater than 1000
  oled.setCursor(0, 27);
  oled.print(F("Power Setup: "));
  if (targetPower_mW < 1000) { oled.print(targetPower_mW, 0); oled.write(32); oled.write(109); oled.write(87); }  // writes "mW"
  else if (targetPower_mW >= 1000) { oled.print(targetPower_mW / 1000, 3); oled.write(32); oled.write(87); }  // writes "W"

  // Show the configured test duration in minute.
  oled.setCursor(0, 38);
  oled.print(F("Test Length: "));
  oled.print(testDuration);
  oled.print(F(" min"));
  
  oled.display();
}

/**
 * @brief Displays a timed transition or fault lockout screen with a countdown timer.
 *
 * Shows a pre-test, post-test, or fault page for a fixed duration while
 * monitoring for user cancellation or source disconnection.
 *
 * @param msg Screen code (`1` to `5`) selecting the displayed message and countdown duration:
 *            - @c 1 : "ENGAGING" — Pre-test countdown before applying load (5 s).
 *            - @c 2 : "COMPUTING" — Post-test countdown before displaying results (5 s).
 *            - @c 3 : Over-current fault lockout page (60 s).
 *            - @c 4 : Invalid power setpoint fault page (60 s).
 *            - @c 5 : Over-temperature fault lockout page (60 s).
 *
 * @retval true  Countdown completed with no button press or source loss.
 * @retval false Aborted early due to a button press or missing power source. Or exited from a fault screen (@p msg = 3 to 5).
 *
 * @note Continuously polls the control button and bus voltage during the countdown;
 *       if either interrupts the sequence, the routine exits early and returns to the start state.
 *
 * @see
 *      - scanFaults()
 *      - isSourcePresent()
 *      - ledDriver()
*/
bool prePage(uint8_t msg) {
  int8_t q;  // maximum 127
  unsigned long lastTime = 0;
  unsigned long lastToggle = 0;

  oled.clearDisplay();
  oled.fillRect(0, 0, 128, 64, SH110X_WHITE);
  oled.setTextColor(SH110X_BLACK, SH110X_WHITE);
  
  oled.setTextSize(1);
  oled.setCursor(19, 56);
  oled.print(F("Press to Return"));
  
  oled.setTextSize(2);

  // Depending on the msg value show the proper text message
  if (msg == 1) {
    oled.setCursor(16, 4);
    oled.print(F("ENGAGING"));
    q = 5;
  } else if (msg == 2) {
    oled.setCursor(10, 4);
    oled.print(F("COMPUTING"));
    q = 5;
  } else if (msg >= 3) { // For msg == 3, 4 or 5 show a common fault title and then specific description
    oled.setCursor(10, 4);
    oled.print(F("! FAULT !"));
    oled.setTextSize(1);
    oled.setCursor(1, 24);
    q = 60;

    if (msg == 3) { // Current has hit the limit
      oled.print(F("OVER-CURRENT (>"));
      oled.print(overIlim_mA/1000, 1);
      oled.print(F(" A)"));
    }
    else if (msg == 4) {  // The target power can not be reached
      oled.print(F("Invalid PWR Setpoint!"));
    }
    else if (msg == 5) {  // The load temperetaure exceeded
      oled.print(F("Thermal Trip: COOLING"));
    }
  }

  oled.setTextSize(2);

  // run a blocked loop with continuous check for button press and source presence
  while(true) {
    // Timer
    if(millis() - lastTime >= 1000) {
      if(q < 0) break;
      lastTime = millis();
      oled.setCursor(52, 36);
      if(q < 10) { oled.write(48); }  // Writes 0
      oled.print(q);
      oled.display();
      q--;
    }

    // Source Status
    if (!isSourcePresent()) {
      delay(200);
      if (!isSourcePresent()) {
        resetAll();
        return false;
      }
    }

    // Button Status
    if(digitalRead(pushBTN) == HIGH) {
      while(digitalRead(pushBTN) == HIGH) {}  // Wait till release
      return false;
    }

    // Blink corresponding LED
    if(millis() - lastToggle >= 100) {
      lastToggle = millis();
      if (msg == 1) ledDriver(greenLED);
      else if (msg == 2) ledDriver(blueLED);
      else if (msg >= 3) ledDriver(redLED);
    }
  }

  // Return Fault or Interrupt
  if (msg >= 3) {
    return false;
  }
  return true;
}

/**
 * @brief Renders the active test screen on the OLED display.
 *
 * Displays live telemetry and countdown progress during an ongoing load test:
 * - Shunt voltage and source (bus) voltage.
 * - Source current and instantaneous power.
 * - Calculated internal resistance.
 * - Cumulative energy consumed.
 * - Load temperature (NTC thermistor reading).
 * - Remaining test timer.
 *
 * @see
 *      - showVoltage()
 *      - showEnergy()
*/
void updateScreen() {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SH110X_WHITE);

  // Show the information titles first
  oled.setCursor(0, 0);
  oled.print(F("Voltage"));
  oled.setCursor(86, 0);
  oled.print(F("Shunt"));
  oled.setCursor(0, 23);
  oled.print(F("Current"));
  oled.setCursor(86, 23);
  oled.print(F("Power"));
  oled.setCursor(0, 46);
  oled.print(F("Int. R"));
  oled.setCursor(86, 46);
  oled.print(F("Energy"));

  oled.setCursor(0, 10);
  showVoltage(loaded_voltage);
  
  // Show the shunt voltage in mV for 1 decimal point 
  oled.setCursor(86, 10);
  oled.print(shunt_voltage*1000, 1);
  oled.write(32); oled.write(109); oled.write(86); //  writes "mV"

  // Show the current in A for 3 decimal points
  oled.setCursor(0, 33);
  oled.print(current_mA / 1000, 3);
  oled.write(32); oled.write(65); //  writes "A"
  
  // Show the instantaneous power in mW if less than 1000 and in W if greater than 1000
  oled.setCursor(86, 33);
  if (power_mW < 1000) { oled.print(power_mW, 0); oled.write(32); oled.write(109); oled.write(87); }  // writes "mW"
  else if (power_mW >= 1000) { oled.print(power_mW / 1000, 3); oled.write(32); oled.write(87); }  // writes "W"
  
  // Show the internal resistance in Ω. Show placeholder while value is NaN
  oled.setCursor(0, 56);
  if (isnan(intR_ohm)) {
    oled.write(45); //  writes "-"
  } else {
    oled.print(intR_ohm, 2);
  }
  oled.write(32); oled.write(233);  // writes "Ω"
  
  // Show energy
  oled.setCursor(86, 56);
  showEnergy();

  // Show the text "LIVE" at the top of the page with a filled rectangle
  oled.fillRect(49, 0, 30, 9, SH110X_WHITE);
  oled.setTextColor(SH110X_INVERSE);
  oled.setCursor(52, 1);
  oled.print(F("LIVE"));

  // Show the temperature at the bottom of the page with a filled rectangle
  oled.fillRect(49, 55, 30, 9, SH110X_WHITE);
  oled.setCursor(52, 56);
  oled.print(load_temp, 0);
  oled.write(247); oled.write(67);

  // Show the Live Counter
  oled.fillRect(49, 11, 30, 42, SH110X_WHITE);
  oled.setTextColor(SH110X_BLACK, SH110X_WHITE);
  oled.setTextSize(2);
  oled.setCursor(53, 14);
  oled.write(48); // Writes 0
  oled.print(m);
  oled.setCursor(53, 35);
  if (s < 10) oled.write(48); // Writes 0;
  oled.print(s);

  oled.display();
}

/**
 * @brief Shows the results at seperate pages and handles the button press.
 *
 * @see
 *      - resultPage1()
 *      - resultPage2()
 *      - resultPage3()
 *      - resultPage4()
*/
void showResults() {
  oled.clearDisplay();
  oled.setTextColor(SH110X_WHITE);
  oled.setTextSize(1);

  int8_t btnCounter = 1;  // Tracks how many times button is pressed.
  resultPage1();  // Show the first result page.

  while (true) {
    // Wait for button to press.
    if (digitalRead(pushBTN) == HIGH) {
      while (digitalRead(pushBTN) == HIGH) {} //Wait for release.
      btnCounter++; // track the button press.
    } else {
      continue; // No press do nothing.
    }

    if (btnCounter == 2) {
      // Show the second page.
      resultPage2();
    } else if (btnCounter == 3) {
      // Show the third page.
      resultPage3();
    } else if (btnCounter == 4) {
      // Show the fourth page.
      resultPage4();
    } else {
      return;
    }
  }
}

/**
 * @brief Renders the first result page, displaying voltage summary metrics.
 *
 * Displays the following post-test voltage measurements:
 * - Pre-test voltage: Open-circuit voltage recorded before starting the test.
 * - Post-test voltage: Voltage recorded after completing a successful test.
 * - Voltage drop: Total voltage sag across the test duration.
 *
 * @see
 *      - drawResultsHeader()
 *      - showVoltage()
 *      - showResults()
*/
void resultPage1() {
  //Draw the Result page Header.
  drawResultsHeader(1);

  // Show the information titles first.
  oled.setCursor(0, 15);
  oled.print(F("Open V:"));
  oled.setCursor(0, 26);
  oled.print(F("End V:"));
  oled.setCursor(0, 37);
  oled.print(F("Drop:"));

  oled.setCursor(86, 15);
  showVoltage(open_voltage);

  oled.setCursor(86, 26);
  showVoltage(final_voltage);

  // Show the Voltage Drop.
  oled.setCursor(86, 37);
  showVoltage(open_voltage - final_voltage);

  oled.display();
}

/**
 * @brief Renders the second result page, displaying current summary metrics.
 *
 * Displays the following post-test voltage measurements:
 * - Peak Current: The maximum value the current hit during test.
 * - Trough Current: The minimum value the current touched during test.
 * - Average Current: The average value the current stayed during test.
 *
 * @see
 *      - drawResultsHeader()
 *      - showResults()
*/
void resultPage2() {
  //Draw the Result page Header.
  drawResultsHeader(2);

  // Show the information titles first.
  oled.setCursor(0, 15);
  oled.print(F("Peak I:"));
  oled.setCursor(0, 26);
  oled.print(F("Avg I:"));
  oled.setCursor(0, 37);
  oled.print(F("Min I:"));

  oled.setCursor(86, 15);
  oled.print(i_max / 1000, 3);
  oled.setCursor(86, 26);
  oled.print(i_avg / 1000, 3);
  oled.setCursor(86, 37);
  oled.print(i_min / 1000, 3);

  // Display the units
  for (int8_t q = 15; q <= 37;) {
    oled.setCursor(122, q);
    oled.write(65); //  writes "A"
    q += 11;
  }

  oled.display();
}

/**
 * @brief Renders the third result page, displaying power and energy summary metrics.
 *
 * Displays the following post-test voltage measurements:
 * - Average Power: The average value the power drawn during test.
 * - Charge in Coulomb: The total value of the charge drawn during test.
 * - Energy in Joule: The total value of the energy drawn during test.
 *
 * @see
 *      - drawResultsHeader()
 *      - showEnergy()
 *      - showResults()
*/
void resultPage3() {
  //Draw the Result page Header.
  drawResultsHeader(3);

  // Show the information titles first.
  oled.setCursor(0, 15);
  oled.print(F("Avg Power:"));
  oled.setCursor(0, 26);
  oled.print(F("Charge:"));
  oled.setCursor(0, 37);
  oled.print(F("Energy:"));

  oled.setCursor(86, 15);
  if (p_avg < 1000) { oled.print(p_avg, 0); oled.write(32); oled.write(109); oled.write(87); }  // writes "mW"
  else if (p_avg>= 1000) { oled.print(p_avg/ 1000, 3); oled.write(32); oled.write(87); }  // writes "W"

  oled.setCursor(86, 26);
  oled.print(charge_C, 1);
  oled.write(32); oled.write(67);  // writes "C"
  
  oled.setCursor(86, 37);
  showEnergy();

  oled.display();
}

/**
 * @brief Renders the final result page, displaying internal resistance.
 *
 * Displays the only the internal resistance of the battery.
 *
 * @see
 *      - drawResultsHeader()
 *      - showResults()
*/
void resultPage4() {
  //Draw the Result page Header.
  drawResultsHeader(4);

  // Show the information titles first.
  oled.setCursor(0, 15);
  oled.print(F("Int Res:"));

  oled.setCursor(86, 15);
  oled.print(intR_ohm, 2);
  oled.write(32); oled.write(233);  // writes "Ω"

  oled.display();
}

/**
 * @brief Calculates the zero-load offset current using a moving average.
 *
 * @param sample Number of current readings to average (default: @c 128).
 * @return Mean offset current across @p sample readings (in mA).
 *
 * @warning This is a blocking function. With a 35 ms sampling interval,
 *          collecting 128 samples takes up to ~4.6 seconds.
 *
 * @note Do not modify the internal @c delay() duration without checking its
 *       inline comment first, as altering the sampling timing will break calibration.
 *
 * @see isSourcePresent()
*/
float average_current(uint8_t sample) {
  float sampling_avg = 0;

  for (int j = 0; j < sample; j++) {
    if (!isSourcePresent()) return NAN;
    sampling_avg = sampling_avg + ((ina219.getCurrent_mA() - sampling_avg) / (j + 1));
    ledDriver(redLED, 2);  // Toggle the LED for calibration indication; not calibrating? led = 0
    delay(35);             // This delay value is important; check the sensor's bitBADC and bitSADC; add both time and write it here.
  }

  return sampling_avg;
}

/**
 * @brief Calculates temperature from an NTC thermistor reading using the two-parameter Beta formula.
 *
 * @param adc Raw ADC value read from the analog input pin.
 * @return Calculated temperature in degrees Celsius (°C).
 *
 * @note Relies on three calibration constants defined in @ref Constants
 *       - @c beta : Thermistor Beta coefficient (in Kelvin).
 *       - @c R2   : Fixed series resistor value in the voltage divider (in Ohms).
 *       - @c R0   : Nominal thermistor resistance at 25 °C (in Ohms).
 *
 * @warning Assumes the following voltage divider wiring:
 * @verbatim [+5V] --- [NTC] --- (ADC Pin) --- [10k Fixed Resistor] --- [GND] @endverbatim
 * Swapping the NTC and fixed resistor positions requires inverting the @c R calculation formula.
*/
float getTemperature(float adc) {
  float R = R2 * ((1023.0f / adc) - 1);   // get the present resistance of the NTC Thermistor
  float t = (1.0f / 298.15f) + (log(R / R0) * (1.0f / beta));
  
  return (1.0f / t) - 273.15;
}

/**
 * @brief Monitors system telemetry for critical fault conditions and triggers lockout handling.
 *
 * Checks for three fault states:
 * - Over-current
 * - Invalid power setpoint
 * - Over-temperature
 *
 * @param doScan Operation mode:
 *               - @c true  : Perform active fault scanning against threshold limits.
 *               - @c false : Reset internal static state variables (used during a software reset).
 * @param p      Measured load power (in mW).
 * @param i      Measured load current (in mA).
 *
 * @retval true  No fault conditions detected (or internal states reset when @p doScan is @c false).
 * @retval false A fault condition occurred and lockout was triggered.
 *
 * @note When a fault is detected, this function invokes @c prePage() to display the
 *       corresponding fault lockout screen for a fixed duration. Whether interrupted by
 *       a button press, source loss, or full timeout, @c prePage() returns @c false so
 *       the active test aborts cleanly.
 *
 * @see prePage()
*/
bool scanFaults(bool doScan, float p, float i) {
  static int8_t flagI = -1;         // Tracks the Current Fault
  static int8_t flagP = -1;         // Tracks the Power Fault
  static int8_t flagT = -1;         // Tracks the Temperature Fault
  static uint8_t callTracker = 0;   // Counts function calls to average power and current over a fixed sample window.
  static float pAvg = 0;            // Average Power
  static float iAvg = 0;            // Average Current

  // If false then just reset the variables and get out
  if ( !doScan ) {
    flagI = flagP = flagT = -1;
    callTracker = pAvg = iAvg = 0;
    return true;
  }

  // Track each call and run the moving average
  callTracker++;
  pAvg += (p - pAvg) / callTracker;
  iAvg += (i - iAvg) / callTracker;

  // After the fixed window check and trigger faults
  if (callTracker > 40) {
    flagI = (iAvg > overIlim_mA) ? (flagI + 1) : -1;
    flagP = (pAvg/targetPower_mW < 0.97f) ? (flagP + 1) : -1;
    flagT = (load_temp > 60 || load_temp < -27) ? (flagT + 1) : -1;
    
    callTracker = pAvg = iAvg = 0;
  }

  if (flagI == 0) { flagI = -1; digitalWrite(mosfetGate, LOW); return prePage(3);}
  if (flagP == 1) { flagP = -1; digitalWrite(mosfetGate, LOW); return prePage(4);}
  if (flagT == 1) { flagT = -1; digitalWrite(mosfetGate, LOW); return prePage(5);}
  
  return true;
}

float integral = 0;   ///< stores integral part of the PI driver
uint8_t piHold = 8;   ///< minimum steps to take at start

/**
 * @brief Holds the load at the target power using feed-forward plus a slow integral trim.
 *
 * Called once per 50 ms sensor update, after @c loaded_voltage and @c power_mW are refreshed.
 * - Feed-forward: the load is a fixed resistor, so the average power is
 *   P = (pwm / 255) * V^2 / loadR. Solving for pwm gives the PWM count that the model
 *   says is needed for @c targetPower_mW.
 * - Integral trim: the power error is converted to PWM counts and accumulated slowly
 *   ( @c ki ) to correct what the model misses, such as resistor tolerance.
 * - The result is limited to the 8-bit PWM range and written to the MOSFET gate.
 *
 * @note There is no proportional term; the sensor reading ripples, and a P term would only follow that ripple.
*/
void piDriver() {
  float gain = (1000/ (255 * loadR)) * loaded_voltage * loaded_voltage;   // Power change per PWM count (mW per count) = 1000 * V^2 / (255 * loadR).
  float feed_forward = targetPower_mW / gain;   // PWM count that the model needs for the target power.

  if(piHold < PI_HOLD) { piHold++; }  // Hold: use feed-forward only while the sensor still shows readings from before the PWM started.
  else{
    float lim = max(10.0f, 0.3f * feed_forward);  // Trim limit: +/-30% of the feed-forward value, but at least +/-10 counts.

    // Power error (mW) / gain = error in PWM counts; ki sets how much is added per step.
    integral += ki * (targetPower_mW - power_mW) / gain;
    integral = constrain(integral, -lim, lim);
  }

  float out = constrain(feed_forward + integral, 0.0f, 255.0f);   // PWM count = model value + trim, limited to the 8-bit range 0-255.
  analogWrite(mosfetGate, (uint8_t)out);
}

/**
 * @brief Resets all hardware outputs and critical telemetry variables to their default safe states.
 *
 * Performs a full software reset between test cycles:
 * - Drives all configured hardware output pins (MOSFET gate/PWM and status LEDs) to their safe OFF states.
 * - Clears accumulated test metrics, timers, and internal fault/control loop states.
 *
 * @see
 *      - scanFaults()
 *      - ledDriver()
*/
void resetAll() {
  integral = 0;
  piHold = 0;

  shunt_voltage = 0;
  open_voltage = 0;
  loaded_voltage = 0;
  final_voltage = 0;

  current_mA = 0;
  i_max = 0;
  i_min = 999;

  intR_ohm = NAN;

  power_mW = 0;
  charge_C = 0.0;
  energy_J = 0.0;

  i_avg = 0;
  p_avg = 0;
  counter = 0;

  m = testDuration; s = 0;  //5 min 0 sec
  lastRefresh = 0;
  lastUpdate = 0;
  lastStatus = -1;
  isPIsetteled = false;

  scanFaults(false);

  digitalWrite(mosfetGate, LOW); // Turn off the MOSFET
  ledDriver(redLED, 0);     // Turn off the red LED
  ledDriver(greenLED, 0);   // Turn off the green LED
  ledDriver(blueLED, 0);    // Turn off the blue LED
}