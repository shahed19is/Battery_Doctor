/*
 @licstart  The following is the entire license notice for the JavaScript code in this file.

 The MIT License (MIT)

 Copyright (C) 1997-2020 by Dimitri van Heesch

 Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 and associated documentation files (the "Software"), to deal in the Software without restriction,
 including without limitation the rights to use, copy, modify, merge, publish, distribute,
 sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all copies or
 substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
 BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

 @licend  The above is the entire license notice for the JavaScript code in this file
*/
var NAVTREE =
[
  [ "Battery Doctor", "index.html", [
    [ "Table of Contents", "index.html#table-of-contents", null ],
    [ "1. What the device does", "index.html#autotoc_md1-what-the-device-does", null ],
    [ "2. Hardware and pin map", "index.html#autotoc_md2-hardware-and-pin-map", null ],
    [ "3. Libraries", "index.html#autotoc_md3-libraries", null ],
    [ "4. Configuration constants", "index.html#autotoc_md4-configuration-constants", null ],
    [ "5. How a test runs", "index.html#autotoc_md5-how-a-test-runs", [
      [ "5.1 Waiting for a source", "index.html#autotoc_md51-waiting-for-a-source", null ],
      [ "5.2 Measuring the offset", "index.html#autotoc_md52-measuring-the-offset", null ],
      [ "5.3 Ready screen", "index.html#autotoc_md53-ready-screen", null ],
      [ "5.4 Pre-test countdown", "index.html#autotoc_md54-pre-test-countdown", null ],
      [ "5.5 The test itself", "index.html#autotoc_md55-the-test-itself", null ],
      [ "5.6 Test end", "index.html#autotoc_md56-test-end", null ],
      [ "5.7 Ways a test can stop early", "index.html#autotoc_md57-ways-a-test-can-stop-early", null ]
    ] ],
    [ "6. Sensor setup (INA219)", "index.html#autotoc_md6-sensor-setup-ina219", null ],
    [ "7. Power control (PI driver)", "index.html#autotoc_md7-power-control-pi-driver", [
      [ "7.1 Why a simple model works", "index.html#autotoc_md71-why-a-simple-model-works", null ],
      [ "7.2 Feed-forward", "index.html#autotoc_md72-feed-forward", null ],
      [ "7.3 Integral trim", "index.html#autotoc_md73-integral-trim", null ],
      [ "7.4 Hold period", "index.html#autotoc_md74-hold-period", null ]
    ] ],
    [ "8. Measurements and the formulas behind them", "index.html#autotoc_md8-measurements-and-the-formulas-behind-them", [
      [ "8.1 Power", "index.html#autotoc_md81-power", null ],
      [ "8.2 Charge: Q = I × Δt", "index.html#autotoc_md82-charge-q--i--δt", null ],
      [ "8.3 Energy: E = V × I × Δt", "index.html#autotoc_md83-energy-e--v--i--δt", null ],
      [ "8.4 Running averages", "index.html#autotoc_md84-running-averages", null ],
      [ "8.5 Internal resistance", "index.html#autotoc_md85-internal-resistance", null ],
      [ "8.6 Voltage drop and end voltage", "index.html#autotoc_md86-voltage-drop-and-end-voltage", null ]
    ] ],
    [ "9. Temperature measurement (NTC thermistor)", "index.html#autotoc_md9-temperature-measurement-ntc-thermistor", [
      [ "9.1 Voltage divider", "index.html#autotoc_md91-voltage-divider", null ],
      [ "9.2 Beta equation", "index.html#autotoc_md92-beta-equation", null ]
    ] ],
    [ "10. Fault protection", "index.html#autotoc_md10-fault-protection", null ],
    [ "11. Display pages", "index.html#autotoc_md11-display-pages", null ],
    [ "12. LED indicators", "index.html#autotoc_md12-led-indicators", null ],
    [ "13. Function reference", "index.html#autotoc_md13-function-reference", null ],
    [ "Topics", "topics.html", "topics" ],
    [ "Files", "files.html", [
      [ "File List", "files.html", "files_dup" ],
      [ "File Members", "globals.html", [
        [ "All", "globals.html", null ],
        [ "Functions", "globals_func.html", null ],
        [ "Variables", "globals_vars.html", null ],
        [ "Macros", "globals_defs.html", null ]
      ] ]
    ] ]
  ] ]
];

var NAVTREEINDEX =
[
"battery__doctor__firmware_8ino.html"
];

const SYNCONMSG = 'click to disable panel synchronization';
const SYNCOFFMSG = 'click to enable panel synchronization';
const LISTOFALLMEMBERS = 'List of all members';