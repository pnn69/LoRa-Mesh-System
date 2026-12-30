#include <Arduino.h>

#include "Config.h"
#include "BatteryMonitor.h"
#include "MailboxController.h"
#include "PowerManager.h"

static BatteryMonitor batteryMonitor;
static MailboxController mailbox;
static PowerManager powerManager;

void setup()
{
    Serial.begin(MAILBOX_SERIAL_BAUD);
    delay(1500);

    batteryMonitor.begin(
        MAILBOX_BATTERY_ADC_PIN,
        MAILBOX_BATTERY_ADC_REFERENCE_MV,
        MAILBOX_BATTERY_DIVIDER_RATIO,
        MAILBOX_BATTERY_SAMPLE_COUNT
    );

    mailbox.begin(MAILBOX_NAME);
    mailbox.setPacketSender(
        [](const String& packet)
        {
            Serial.println("[MAILBOX] Packet ready:");
            Serial.println(packet);
            return true;
        }
    );

    powerManager.begin();

    Serial.println("[MAILBOX] Initialised");
}

void loop()
{
    mailbox.setBatteryMillivolts(
        batteryMonitor.readMillivolts()
    );
    mailbox.loop();
    powerManager.enterSleep(MAILBOX_SLEEP_MS);
}
