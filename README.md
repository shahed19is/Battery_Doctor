# Battery Doctor

A programmable battery health tester built around an Arduino Nano. It places a controlled electrical load on a battery for a fixed time, measures what happens, and shows the findings on a small OLED screen.

- **Author:** Shahed Islam Swapnw
- **Version:** 1.0.0
- **Firmware file:** `battery_doctor_firmware.ino`
- **Release Date:** 2026-12-13
- **Project Page:** [My Instructable](https://www.instructables.com/Battery-Doctor-Arduino-Based-Smart-Battery-Testing/)

---

| **Battery Doctor Block Diagram** |
| --- |
| ![Block Diagram](images/Battery%20Testing%20System%20Block%20Diagram%20smaller.png) |

| **Battery Doctor Schematic view** |
| --- |
| ![Demo Video](images/Schematic.png) |

---

## Table of Contents

1. [What the device does](#1-what-the-device-does)
2. [System Flowchart](#2-system-flowchart)
3. [Hardware and pin map](#3-hardware-and-pin-map)
4. [Libraries](#4-libraries)
5. [Configuration constants](#5-configuration-constants)
6. [How a test runs](#6-how-a-test-runs)
7. [Sensor setup (INA219)](#7-sensor-setup-ina219)
8. [Power control (PI driver)](#8-power-control-pi-driver)
9. [Measurements and the formulas behind them](#9-measurements-and-the-formulas-behind-them)
10. [Temperature measurement (NTC thermistor)](#10-temperature-measurement-ntc-thermistor)
11. [Fault protection](#11-fault-protection)
12. [Display pages](#12-display-pages)
13. [LED indicators](#13-led-indicators)
14. [Function reference](#14-function-reference)
15. [Gallery](#15-gallery)

---

## 1. What the device does

A healthy battery can hold its voltage while delivering power. A weak one cannot. The Battery Doctor makes that difference visible.

Once a battery is connected, the device measures its voltage and current, then switches a resistor on and off very quickly with a MOSFET. By changing how long the MOSFET stays on in each cycle, the firmware holds the power drawn from the battery at a chosen target. This continues for the full test time. Along the way, the firmware records voltage, current, power, charge, energy, internal resistance and the temperature of the load resistor. At the end, everything is presented on four result pages.

Three parts do the work:

| Part | Role |
| --- | --- |
| **INA219 sensor** | Measures the battery voltage and the current flowing out of it. |
| **MOSFET + power resistor** | Acts as the electronic load. The MOSFET gate receives a PWM signal. |
| **SH1106 OLED** | Shows the status, live readings and results. |

---

### See Demonstration Video on Youtube

[![Battery Doctor demo video](images/thumbnail.jpeg)](https://youtu.be/cx3GVYu1-tg)

---

## 2. System Flowchart

![System Flowchart](images/flowchart.png)

---

## 3. Hardware and pin map

The code is written for an Arduino Nano (ATmega328P). It writes directly to the `PORTB` register to drive the LEDs.

| Name in code | Pin | Purpose |
| --- | --- | --- |
| `mosfetGate` | D5 | PWM output to the MOSFET gate |
| `pushBTN` | D7 | Push button, read as HIGH when pressed (pull-down resistor on the board) |
| `blueLED` | D10 | Test running / computing indicator |
| `greenLED` | D11 | Ready / engaging indicator |
| `redLED` | D12 | Calibration / fault indicator |
| `ntcPin` | A0 | NTC thermistor voltage divider |

The two I2C devices share the same bus.

| Device | I2C address |
| --- | --- |
| SH1106 OLED (128 × 64) | `0x3C` |
| INA219 current sensor | `0x40` |

---

## 4. Libraries

The sketch includes four libraries:

- `Wire.h`, for I2C communication.
- `Adafruit_GFX.h`, for drawing text and shapes.
- `Adafruit_SH110X.h`, the driver for the SH1106 OLED.
- `Adafruit_INA219.h`, the driver for the INA219 sensor.

Serial output runs at 115200 baud and carries error messages only.

### 4.1 Memory usage

The figures below come from the Arduino IDE compiler output for firmware version 1.0 on the Arduino Nano (ATmega328P).

| Memory | Used | Maximum | Share used | Left over |
| --- | --- | --- | --- | --- |
| Program storage (flash) | 26,480 bytes | 30,720 bytes | 86 % | 4,240 bytes |
| Dynamic memory (RAM) for global variables | 719 bytes | 2,048 bytes | 35 % | 1,329 bytes |

### What the numbers mean

**Program storage** holds the compiled code, the libraries and every constant stored in flash, such as the logo bitmap and the text wrapped in `F()`. The Nano's flash is 32 KB in total. The compiler's limit of 30,720 bytes is lower because the bootloader occupies the remaining space.

**Dynamic memory** holds the variables the program changes while it runs. The compiler reports only the global variables (719 bytes). The rest of the 2,048 bytes is shared by two things that appear while the program is running:

- the **stack**, which holds local variables and function calls, and
- the **heap**, where the OLED library places its display buffer.

The display buffer is not counted in the 719 bytes, because the library creates it at start-up with `oled.begin()`. Its size follows from the screen: 128 × 64 pixels at one bit per pixel is 1,024 bytes. Subtracting it from the 1,329 bytes the compiler reports leaves roughly 300 bytes for the stack.

### Why flash and RAM are treated differently

The logo bitmap uses the `PROGMEM` keyword and the display text uses `F()`. Both keep their data in flash and read it from there when needed. This way, constant data does not take up the scarce RAM.

---

## 5. Configuration constants

All fixed settings sit together near the top of the file.

| Constant | Value | Meaning |
| --- | --- | --- |
| `loadR` | 10.2 Ω | Total load resistance: the 10 Ω resistor, the 0.1 Ω sensor shunt and 0.1 Ω for wiring and the MOSFET's drain-to-source resistance. |
| `ki` | 0.025 | Integral gain of the power controller. |
| `PI_HOLD` | 8 | Number of control steps at the start that use the feed-forward value alone. |
| `targetPower_mW` | 1000 mW | Power the controller tries to hold. The comment in the code marks 1.5 W as the hardware limit. |
| `overIlim_mA` | 1000 mA | Over-current limit used by the fault scanner. |
| `testDuration` | 5 min | Length of one test (the comment gives 10 min as the maximum). |
| `R2` | 9800 Ω | Measured value of the fixed resistor in the NTC voltage divider. |
| `R0` | 8460 Ω | Measured NTC resistance at 25 °C. |
| `beta` | 3637 | Beta coefficient of the NTC. |

---

## 6. How a test runs

Everything happens inside `loop()`, which behaves like a small state machine.

### 6.1 Waiting for a source

At the start of each pass, `isSourcePresent()` checks whether the INA219 bus voltage is above 0.5 V. The result goes to `firstPage()`, which draws **OFFLINE** or **TUNING...** only when the status changes. That way the screen is not redrawn needlessly while nothing happens.

### 6.2 Measuring the offset

When a source appears, `average_current()` takes 128 current readings, one every 35 ms, and averages them. Because the MOSFET is still off during this time, the result is the sensor's own zero-load offset. It takes about 4.5 seconds, and the red LED toggles throughout. If the source disappears midway, the function returns `NAN` and the device resets.

The 35 ms delay is the sum of the sensor's two conversion times (17.02 ms for the shunt channel and 17.02 ms for the bus channel). This way, each reading is a fresh result from the sensor.

### 6.3 Ready screen

With the offset known, the device enters a loop that shows the **start page**. The green LED is on. The page lists the live source voltage, the power setup and the test length. A press of the button starts the test.

### 6.4 Pre-test countdown

Pressing the button calls `prePage(1)`, which shows **ENGAGING** and counts down from 5 to 0. Pressing the button again, or losing the source, cancels the test.

### 6.5 The test itself

Two timers run side by side inside the test loop.

**Every 50 ms**, the firmware:

1. Reads the shunt voltage, the bus voltage and the current.
2. Subtracts the offset from the current and clamps negative values to zero.
3. Calculates the power as voltage × current.
4. Calls `piDriver()` to update the MOSFET PWM.
5. Adds the new charge and energy to the running totals.
6. Updates the current and power statistics, and scans for faults (only once the controller has settled, see below).
7. Takes one ADC reading of the NTC thermistor.

**Every 1 second**, the firmware:

1. Converts the averaged NTC readings into a temperature.
2. Redraws the live screen.
3. Moves the minute and second counters forward.

After 10 seconds, the firmware measures the internal resistance and sets the `isPIsetteled` flag. From this moment on, the peak, minimum and average values are recorded, and the fault scanner becomes active. The first ten seconds are therefore treated as settling time.

### 6.6 Test end

When the clock passes 0:00, the MOSFET is switched off. A **COMPUTING** countdown follows. After it ends, the device reads the final battery voltage, turns all three LEDs on and opens the result pages. Everything is reset when the last page is closed.

### 6.7 Ways a test can stop early

| Event | What the device does |
| --- | --- |
| Button pressed during the test | Resets everything and returns to the start. |
| Source voltage below 0.5 V for 200 ms | Resets everything and returns to the start. |
| A fault is detected | Shows a fault screen, then resets. |

---

## 7. Sensor setup (INA219)

`setINA219()` configures the sensor in two steps.

**Step 1: library calibration.** The call `ina219.setCalibration_32V_1A()` loads the library's preset for a 32 V bus and a 1 A range.

**Step 2: configuration register.** The function then writes the sensor's configuration register directly with the value `0x36EF`. Each group of bits has its own job:

| Bits | Setting | Value used |
| --- | --- | --- |
| Reset | No reset | 0 |
| Bus voltage range | 32 V | 1 |
| Shunt gain | ÷4, ±160 mV range | 10 |
| Bus ADC | 12-bit, 32 samples averaged | 1101 |
| Shunt ADC | 12-bit, 32 samples averaged | 1101 |
| Mode | Shunt and bus, continuous | 111 |

Averaging 32 samples smooths the readings. The cost is speed: a fresh value arrives roughly every 34 ms.

The source voltage used throughout the program is **bus voltage + shunt voltage**. The INA219 measures the bus voltage after the shunt resistor, so adding the voltage across the shunt gives the voltage at the battery terminal.

If the sensor does not answer during start-up, the program prints `INA219 fail` on the Serial Monitor and chases the three LEDs until the sensor responds. The OLED setup works the same way with the message `OLED fail`.

---

## 8. Power control (PI driver)

`piDriver()` decides how long the MOSFET stays on in each PWM cycle. It runs once per 50 ms update.

### 8.1 Why a simple model works

The load is a fixed resistor. When the MOSFET is fully on, the power in it is V² ÷ R. The MOSFET switches rapidly, so the average power is that value multiplied by the fraction of time the switch is on:

```text
Average power = (pwm / 255) × V² / R
```

Here `pwm` is the 8-bit value written with `analogWrite()` (0 to 255), so `pwm / 255` is the on-time fraction.

### 8.2 Feed-forward

Rearranging the formula gives the PWM value that should deliver the target power:

```text
mW per PWM count = 1000 × V² / (255 × loadR)
feed_forward     = targetPower_mW / (mW per PWM count)
```

This is called feed-forward because it is calculated directly from the model and the present battery voltage, without waiting for the measured power to show an error. As the battery voltage drops during a test, the value is recalculated and follows the change.

### 8.3 Integral trim

A model is never exact. Resistor tolerance, for example, shifts the real result slightly. The firmware therefore adds a slow correction:

```text
integral += ki × (targetPower_mW − power_mW) / (mW per PWM count)
```

Dividing the power error by the "mW per count" figure turns it into an error measured in PWM counts. The result is limited to ±30 % of the feed-forward value, and never less than ±10 counts. The final output is:

```text
pwm = constrain(feed_forward + integral, 0, 255)
```

The controller has no proportional term, so it is a feed-forward plus integral design.

### 8.4 Hold period

For the first `PI_HOLD` (8) calls, only the feed-forward value is used. The sensor averages 32 samples, so at the start it still reports readings from before the PWM began. The hold lets fresh readings arrive before the integral starts to react.

---

## 9. Measurements and the formulas behind them

### 9.1 Power

$P = V × I$

Power is voltage multiplied by current. With the voltage in volts and the current in milliamps, the result comes out directly in milliwatts. The code uses this for the live power reading and for the controller's feedback.

### 9.2 Charge: $Q = I × Δt$

Current is the rate at which electric charge flows. One ampere means one coulomb per second. If the current stays roughly constant over a short time interval Δt, the charge that moved in that interval is the current multiplied by the time.

$Q = I × Δt$

The firmware measures a new current every 50 ms. Each time, it multiplies the current by the real time that has passed since the last update (`delta_T`) and adds the result to a running total. Adding many small pieces together approximates the total charge that left the battery.

The code works in milliamps and milliseconds. Since 1 mA × 1 ms = 10⁻⁶ C, the product is divided by 1,000,000 to get coulombs:

```text
charge_C += (current_mA × Δt_ms) / 1,000,000
```

Charge is useful because it connects to battery capacity: a capacity figure in ampere-hours is simply stored charge (1 Ah = 3600 C).

### 9.3 Energy: $E = V × I × Δt$

Power is the rate at which energy is used, so energy is power multiplied by time. Since power is voltage × current, this becomes:

$E = V × I × Δt$

The firmware handles it the same way as the charge. For every 50 ms interval, it multiplies the voltage, current and elapsed time, then adds the result to the running total. The unit conversion is again 10⁻⁶, giving joules:

```text
energy_J += (loaded_voltage × current_mA × Δt_ms) / 1,000,000
```

The load resistor turns this energy into heat, which is why the code describes it as energy "wasted as heat". The value is shown in joules, or in kilojoules once it passes 1000.

### 9.4 Running averages

Peak, minimum and average values are tracked from the 10-second mark onward. The averages use an incremental form, so past readings do not have to be stored:

```text
average = average + (new_value − average) / n
```

Here `n` is the number of readings so far. After each update, the result equals the ordinary mean of all readings. This form fits the Nano well, since memory is limited. It is used for the average current, the average power and the fault scanner's windows.

### 9.5 Internal resistance

Every battery has some internal resistance. When current flows, a part of the voltage drops across it, so the terminal voltage sags below its no-load value. Ohm's law links the sag to the resistance:

$R_{internal} = \frac{(V_{open} − V_{loaded})}{I}$

The firmware takes $V_{open}$ from the reading made just before the test starts. At the 10-second mark, it reads the loaded voltage and the current again. The voltage drop divided by the current (converted to amperes) gives the internal resistance in ohms. The calculation runs once per test.

### 9.6 Voltage drop and end voltage

After the test, the load is removed and the device waits for the COMPUTING countdown. It then reads the final voltage. Result page 1 shows the starting voltage, the final voltage and the difference between them.

---

## 10. Temperature measurement (NTC thermistor)

The load resistor heats up during a test, so an NTC thermistor monitors it. An NTC (negative temperature coefficient) thermistor is a resistor whose resistance falls as its temperature rises. The Arduino cannot measure resistance directly. It reads a voltage instead.

### 10.1 Voltage divider

The NTC and a fixed 9.8 kΩ resistor form a voltage divider. The wiring noted in the code is:

```text
[+5V] --- [NTC] --- (A0) --- [fixed resistor] --- [GND]
```

The ADC returns a number from 0 to 1023. Solving the divider equation for the NTC resistance gives:

$R_{ntc} = R_2 × (\frac{1023}{adc} − 1)$

The firmware adds up the ADC readings taken during one second and divides by the number of readings. This average reduces noise before the conversion.

### 10.2 Beta equation

The relationship between an NTC's resistance and its temperature is not a straight line. A common model for it is the Beta equation:

$\frac{1}{T} = \frac{1}{T_0} + (\frac{1}{β}) × ln(\frac{R}{R_0})$

| Symbol | Meaning | Value in the code |
| --- | --- | --- |
| $T$ | Temperature to find, in kelvin | calculated |
| $T_0$ | Reference temperature, 25 °C | 298.15 K |
| $R_0$ | Resistance at T0 | 8460 Ω (measured) |
| $R$ | Present resistance | from the divider |
| $β$ | Beta coefficient of the thermistor | 3637 |

The equation is solved for $T$. Subtracting 273.15 converts the kelvin result into degrees Celsius. The value appears at the bottom of the live screen and feeds the thermal fault check.

---

## 11. Fault protection

`scanFaults()` is called on every 50 ms update once the controller has settled. It looks at three conditions. Instead of reacting to one noisy reading, it works on windows of 41 readings. At the end of a window, it compares the window averages against the limits.

| Fault | Condition checked at the end of each window | Trips after |
| --- | --- | --- |
| **Over-current** | Average current above `overIlim_mA` (1 A) | The first window |
| **Power below target** | Average power below 97 % of `targetPower_mW` | Two windows in a row |
| **Over-temperature** | Load temperature above 60 °C or below −27 °C | Two windows in a row |

A separate flag tracks each fault. A passing window resets that flag, which is why two failures must follow each other directly.

When a fault trips, the firmware:

1. Drives the MOSFET gate low to switch the load off.
2. Calls `prePage()` with code 3, 4 or 5 to show the fault screen.
3. Returns `false` to the main loop, which resets everything.

The fault screen shows **! FAULT !**, a short description and a 60-second countdown with the red LED blinking.

| Code | Text on screen |
| --- | --- |
| 3 | `OVER-CURRENT (> 1.0 A)` |
| 4 | `Invalid PWR Setpoint!` |
| 5 | `Thermal Trip: COOLING` |

The countdown ends early if the button is pressed or the source is lost. The function always returns `false` for fault screens.

---

## 12. Display pages

The display is a 128 × 64 pixel SH1106 OLED. Every page is drawn into a memory buffer first, and `oled.display()` sends the finished frame to the screen once.

| Page | Function | Content |
| --- | --- | --- |
| Boot logo | `bootUpLogo()` | A 25 × 32 pixel bitmap with the name **BATTERY DOCTOR**. Shown for 3 seconds at power-up. |
| Offline / Tuning | `firstPage()` | **OFFLINE** with no source, **TUNING...** while the offset is measured. |
| Start page | `startPage()` | Source voltage, power setup, test length and **Ready to Begin**. |
| Countdown / fault | `prePage()` | Full-screen inverted page with a countdown: **ENGAGING**, **COMPUTING** or a **! FAULT !**. |
| Live screen | `updateScreen()` | Voltage, shunt voltage, current, power, internal resistance, energy, temperature and the remaining time. |
| Result 1/4 | `resultPage1()` | Open voltage, end voltage and the voltage drop. |
| Result 2/4 | `resultPage2()` | Peak, average and minimum current. |
| Result 3/4 | `resultPage3()` | Average power, total charge and total energy. |
| Result 4/4 | `resultPage4()` | Internal resistance. |

Helper functions keep the look consistent. `drawHeader()` and `drawResultsHeader()` draw the title bars. `showVoltage()` prints a voltage with three decimals below 10 V and two decimals above. `showEnergy()` prints joules, or kilojoules from 1000 J upwards.

On the result pages, each button press moves to the next page. A press on the fourth page closes the results.

### 12.1 Boot-up logo and PROGMEM

When the device powers up, `bootUpLogo()` draws the Battery Doctor logo and name. The screen stays this way for the time passed to the function. `setup()` passes 3000, so the logo is visible for three seconds. After that, the buffer is cleared and the blank frame is sent to the display.

#### How the logo is stored

The logo is a small black-and-white picture, 25 pixels wide and 32 pixels tall. It is not saved as an image file. Instead, it lives inside the code as a list of bytes:

```cpp
static const unsigned char PROGMEM logo16_glcd_bmp[] = { 0x01, 0xe0, 0x00, 0x00, 0x01, 0xf0, 0x00, 0x00, ... };
```

Every pixel needs only one bit: `1` lights the pixel and `0` leaves it dark. Eight pixels therefore fit into one byte. A row of 25 pixels is padded up to 32 bits, so each row takes 4 bytes. The last 7 bits of the fourth byte are unused. With 32 rows, the whole picture takes 4 × 32 = **128 bytes**.

Reading the bytes works from left to right, with the highest bit first. For example, the byte `0xe0` is `11100000` in binary. It lights the first three pixels of that group and leaves the next five dark. Together, the 128 bytes draw the battery symbol on the left side of the screen.

#### Why PROGMEM is used

The Arduino Nano has two kinds of memory. Flash memory is large (32 KB) and keeps its content when the power is off. RAM is small (2 KB) and holds the variables the program changes while it runs. On this board, the OLED's frame buffer alone takes 1 KB of that RAM (128 × 64 pixels ÷ 8 bits per byte = 1024 bytes).

Normally, a constant array is copied from flash into RAM when the program starts. For the logo, that would use another 128 bytes of RAM for something that never changes. The `PROGMEM` keyword avoids this. It tells the compiler to leave the array in flash only. When the logo is drawn, the display library reads the bytes straight from flash, one at a time.

The same idea explains the `F()` wrapper around text such as `oled.print(F("BATTERY"))`. It keeps the string in flash instead of copying it to RAM.

The array is declared `static const` inside `bootUpLogo()`. Therefore, it exists only for this function and cannot be changed by accident.

#### How the screen is built

The function draws everything into the display buffer first and sends one finished frame at the end.

| Step | What is drawn | Position |
| --- | --- | --- |
| 1 | Logo bitmap (25 × 32 px), white on black | x = 9, y = 16 |
| 2 | Text "BATTERY", size 2, inverse colour | x = 39, y = 14 |
| 3 | Filled white rectangle (76 × 20 px) | x = 42, y = 31 |
| 4 | Text "DOCTOR", size 2, inverse colour | x = 45, y = 34 |

Inverse colour is the reason that "DOCTOR" appears dark on the white rectangle. Where the background is black, inverse text is white. Where the background is white, it turns black. The same text colour therefore works on both surfaces.

---

## 13. LED indicators

`ledDriver(pin, mode)` sets, clears or toggles one of the three LEDs by writing to the `PORTB` register. Mode 0 turns the LED off, mode 1 turns it on and mode 2 toggles it.

| LED state | Meaning |
| --- | --- |
| Red blinking (during OFFLINE → TUNING) | Offset measurement in progress |
| Green steady | Ready to begin a test |
| Green blinking | ENGAGING countdown |
| Blue steady | Test running |
| Blue blinking | COMPUTING countdown |
| Red blinking on the fault page | Fault countdown |
| Red, green and blue all on | Test finished and results available |
| Red → green → blue in turn | A start-up error with the OLED or the INA219 |

---

## 14. Function reference

| Function | What it does |
| --- | --- |
| `setup()` | Sets pin directions, starts serial and I2C, initialises the OLED and the INA219, resets all values and shows the boot logo. |
| `loop()` | Runs the whole sequence: source detection, offset measurement, ready screen, test and results. |
| `setOLED()` | Starts the OLED. Retries with an LED chase if it does not respond. |
| `setINA219()` | Starts and configures the INA219. Retries with an LED chase if it does not respond. |
| `isSourcePresent(float threshold = 0.5)` | Returns true if the bus voltage is above the threshold (default 0.5 V). |
| `ledDriver(uint8_t pin, uint8_t mode = 2)` | Turns an LED off, on or toggles it through the port register. |
| `average_current(uint8_t sample = 128)` | Averages the sensor's current readings to find the zero-load offset. |
| `getTemperature(float adc)` | Converts an averaged ADC value into degrees Celsius with the Beta equation. |
| `piDriver()` | Calculates and writes the MOSFET PWM value. |
| `scanFaults(bool doScan = true, float p = 0, float i = 0)` | Checks for over-current, low power and over-temperature, or clears its state when `doScan` is false. |
| `prePage(uint8_t msg)` | Shows a timed full-screen page for the countdowns and fault messages. |
| `bootUpLogo(int duration = 1000)` | Draws the start-up logo. |
| `drawHeader()` | Clears the screen and draws the common title bar. |
| `drawResultsHeader(int8_t page)` | Draws the "Results (X)  n/4" title bar. |
| `showVoltage(float v)` | Prints a voltage value with its unit. |
| `showEnergy()` | Prints the energy total in J or kJ. |
| `firstPage(bool status = false)` | Draws OFFLINE or TUNING... when the status changes. |
| `startPage()` | Draws the ready screen. |
| `updateScreen()` | Draws the live test screen. |
| `showResults()` | Steps through the four result pages with the button. |
| `resultPage1()`, `resultPage2()`, `resultPage3()`, `resultPage4()` | Draw the individual result pages. |
| `resetAll()` | Switches off the MOSFET and the LEDs, clears every measurement, counter, flag and controller state. |

---

## 15. Gallery
| <img src="images/boot%20Logo.jpg" alt="Boot" width="400"> | <img src="images/offline.jpg" alt="Offline" width="400"> |
| :---: | :---: |
| _Boot Up Logo_ | _`Offline`: Source is not Present_ |

| <img src="images/tune.jpg" alt="Tuning" width="400"> | <img src="images/begin.jpg" alt="Begin" width="400"> |
| :---: | :---: |
| _`Tuning`: Getting an average offset current_ | _Ready to Begin the Test_ |

| <img src="images/engage.jpg" alt="Engaging" width="400"> | <img src="images/live.jpg" alt="Live" width="400"> |
| :---: | :---: |
| _Engaging the load to the source_ | _Live Measurement Update_ |

| <img src="images/compute.jpg" alt="Compute" width="400"> | <img src="images/result1.jpg" alt="First Result Page" width="400"> |
| :---: | :---: |
| _Computing Final Values_ | _First Result page out of 4 pages_ |

| <img src="images/result2.jpg" alt="Second Result Page" width="400"> | <img src="images/result3.jpg" alt="Third Result Page" width="400"> |
| :---: | :---: |
| _Second Result page out of 4 pages_ | _Third Result page out of 4 pages_ |

| <img src="images/result4.jpg" alt="Fourth Result Page" width="400"> | <img src="images/iFault.jpg" alt="Current Fault" width="400"> |
| :---: | :---: |
| _Fourth Result page out of 4 pages_ | _Current Fault Triggered_ |

| <img src="images/pFault.jpg" alt="Power Fault" width="400"> | <img src="images/tFault.jpg" alt="Temp. Fault" width="400"> |
| :---: | :---: |
| _Bad Power setpoint triggered_ | _Over-Heat_ |
