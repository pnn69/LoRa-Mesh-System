
/*
 * main.cpp
 *
 * Temporary build test for the Wio-E5 node.
 *
 * This confirms that PlatformIO can compile and link
 * an application for the selected board.
 *
 * This file will be replaced by the actual node firmware.
 */

#include <Arduino.h>

/*
 * setup()
 *
 * Runs once when the Wio-E5 starts.
 * For this temporary test, we only initialise serial output.
 */
void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("Wio-E5 build test started");
}

/*
 * loop()
 *
 * Runs repeatedly after setup().
 * We print a short message to confirm the application runs.
 */
void loop() {
    Serial.println("Wio-E5 is running");
    delay(5000);
}
