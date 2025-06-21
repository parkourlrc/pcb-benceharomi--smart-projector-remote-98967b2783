/*********************************************************************************
 *  MIT License
 *
 *  Copyright (c) 2021-2022 Gregg E. Berman
 *
 *  https://github.com/HomeSpan/HomeSpan
 *
 *  Permission is hereby granted, free of charge, to any person obtaining a copy
 *  of this software and associated documentation files (the "Software"), to deal
 *  in the Software without restriction, including without limitation the rights
 *  to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *  copies of the Software, and to permit persons to whom the Software is
 *  furnished to do so, subject to the following conditions:
 *
 *  The above copyright notice and this permission notice shall be included in all
 *  copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *  IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *  FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *  AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *  LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *  OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *  SOFTWARE.
 *
 ********************************************************************************/

/*********************************************************************************
 *  Modifications by Bence Haromi, 2025
 *
 *  - Replaced placeholder logic with working IR control via IRremote
 *  - Implemented power control using NEC IR codes for a projector
 *  - Added delayed startup sequence to accommodate projector warm-up
 *  - Added input source configuration
 ********************************************************************************/

#include <Arduino.h>
#include <IRremote.hpp>
#include <HomeSpan.h>

#define SERIAL_BAUDRATE 115200
#define IR_SEND_PIN 4

// NEC IR codes for a TOPTRO projector
const uint16_t PROJECTOR_ADDRESS = 0xF708;
const uint16_t PROJECTOR_ONOFF = 0xF40B;
const uint16_t PROJECTOR_UP = 0xAF50;
const uint16_t PROJECTOR_DOWN = 0xAC53;
const uint16_t PROJECTOR_LEFT = 0xAE51;
const uint16_t PROJECTOR_RIGHT = 0xAD52;
const uint16_t PROJECTOR_OK = 0xE31C;
const uint16_t PROJECTOR_BACK = 0xEA15;
const uint16_t PROJECTOR_SOURCE = 0xF30C;

// Constant for warmup time (20 seconds)
const unsigned long WARMUP_TIME = 20000;

// Variables for startup
bool isStartingUp = false;
unsigned long startupStartTime = 0;

struct HomeSpanTV : Service::Television
{
  // On ESP start-up setting the defaults (TV state to OFF and source to HDMI 1)
  SpanCharacteristic *active = new Characteristic::Active(0);
  SpanCharacteristic *activeID = new Characteristic::ActiveIdentifier(1);

  HomeSpanTV(const char *name) : Service::Television()
  {
    new Characteristic::ConfiguredName(name);
    Serial.printf("Configured TV: %s\n", name);
  }

  boolean update() override
  {
    if (active->updated())
    {
      switch (active->getNewVal())
      {
      case 0:
        Serial.printf("Sending power off command\n");
        IrSender.sendNEC(PROJECTOR_ADDRESS, PROJECTOR_ONOFF, 1);

        // Wait 1 sec to allow the power off menu to appear
        delay(1000);

        Serial.printf("Sending OK command\n");
        IrSender.sendNEC(PROJECTOR_ADDRESS, PROJECTOR_OK, 1);
        break;
      case 1:
        Serial.printf("Sending power on command\n");
        IrSender.sendNEC(PROJECTOR_ADDRESS, PROJECTOR_ONOFF, 1);
        isStartingUp = true;
        startupStartTime = millis();
        break;
      }
    }

    return (true);
  }
};

void setup()
{
  Serial.begin(SERIAL_BAUDRATE);

  // Clearing the pin so it can be used for IR
  ledcDetach(4);
  // Give some time for the detach to complete
  delay(100);
  // Initializing IR transmission
  IrSender.begin(IR_SEND_PIN);

  homeSpan.begin(Category::Television, "HomeSpan Television");

  SPAN_ACCESSORY();

  SpanService *hdmi1 = new Service::InputSource();
  new Characteristic::ConfiguredName("HDMI 1");
  new Characteristic::Identifier(1);

  SpanService *hdmi2 = new Service::InputSource();
  new Characteristic::ConfiguredName("HDMI 2");
  new Characteristic::Identifier(2);

  (new HomeSpanTV("Projector"))
      ->addLink(hdmi1)
      ->addLink(hdmi2);
}

// Workaround to allow the projector to warm up before changing source
void processStartup()
{
  if (!isStartingUp)
    return;

  unsigned long currentTime = millis();
  if (currentTime - startupStartTime >= WARMUP_TIME)
  {
    // Setting source to HDMI 1
    Serial.printf("Sending source change command\n");
    IrSender.sendNEC(PROJECTOR_ADDRESS, PROJECTOR_SOURCE, 1);

    // Wait for 500ms to allow the source change menu to appear
    delay(500);

    Serial.printf("Sending OK command\n");
    IrSender.sendNEC(PROJECTOR_ADDRESS, PROJECTOR_OK, 1);

    // Reset the startup flag
    isStartingUp = false;
  }
}

void loop()
{
  homeSpan.poll();
  processStartup();
}