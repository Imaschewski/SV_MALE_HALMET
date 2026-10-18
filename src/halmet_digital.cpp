#include "halmet_digital.h"

#include "sensesp/sensors/digital_input.h"
#include "sensesp/sensors/digital_pcnt_input.h"
#include "sensesp/sensors/sensor.h"
#include "sensesp/signalk/signalk_output.h"
#include "sensesp/transforms/frequency.h"
#include "sensesp/ui/config_item.h"

using namespace sensesp;

halmet::RpmController* ConnectTachoSender(int pin, String name,
                                  bool enable_signalk_output) {
  char config_path[80];
  char sk_path[80];
  char config_title[80];
  char config_description[80];

  snprintf(config_path, sizeof(config_path), "/Tacho %s/Pin", name.c_str());
  snprintf(config_title, sizeof(config_title), "Tacho %s Pin", name.c_str());
  snprintf(config_description, sizeof(config_description), "Tacho %s Input Pin",
           name.c_str());
  // Hardware pulse counter (PCNT) rather than the interrupt-based
  // DigitalInputCounter: the software ISR drops edges under load (flash, WiFi,
  // and N2K interrupt masking), reading progressively low and jittery as rpm
  // rises. PCNT counts edges in hardware, immune to that.
  auto tacho_input =
      new DigitalInputPcntCounter(pin, INPUT, RISING, 500, config_path);

  ConfigItem(tacho_input)
      ->set_title(config_title)
      ->set_description(config_description);

  // Raw RPM uses one pulse as one nominal revolution; W scaling is calibrated
  // exclusively by RpmController, not by a second persisted multiplier.
  auto tacho_frequency = new Frequency(1);
  tacho_input->connect_to(tacho_frequency);
  snprintf(config_path, sizeof(config_path), "/Tacho %s/RPM", name.c_str());
  auto rpm = new halmet::RpmController(config_path);
  tacho_frequency->connect_to(rpm);

  if (enable_signalk_output) {
    snprintf(config_path, sizeof(config_path), "/Tacho %s/Revolutions SK Path",
             name.c_str());
    snprintf(sk_path, sizeof(sk_path), "propulsion.%s.revolutions",
             name.c_str());
    snprintf(config_title, sizeof(config_title), "Tacho %s Signal K Path",
             name.c_str());
    snprintf(config_description, sizeof(config_description),
             "Tacho %s Signal K Path", name.c_str());

    char meta_display_name[80];
    snprintf(meta_display_name, sizeof(meta_display_name), "Revolutions %s",
             name.c_str());

    auto tacho_frequency_sk_output =
        new SKOutputFloat(sk_path, config_path,
                          new SKMetadata("Hz", meta_display_name,
                                         "Engine revolutions (x60 for RPM)"));

    ConfigItem(tacho_frequency_sk_output)
        ->set_title(config_title)
        ->set_description(config_description);

    rpm->connect_to(tacho_frequency_sk_output);
  }

  return rpm;
}

BoolProducer* ConnectAlarmSender(int pin, String name,
                                 bool enable_signalk_output) {
  char config_path[80];
  char sk_path[80];
  char config_title[80];
  char config_description[80];

  auto* alarm_input = new DigitalInputState(pin, INPUT, 100);

  if (enable_signalk_output) {
    snprintf(config_path, sizeof(config_path), "/Alarm %s/SK Path",
             name.c_str());
    snprintf(sk_path, sizeof(sk_path), "alarm.%s", name.c_str());
    snprintf(config_title, sizeof(config_title), "Alarm %s Signal K Path",
             name.c_str());
    snprintf(config_description, sizeof(config_description),
             "Alarm %s Signal K Path", name.c_str());

    auto alarm_sk_output = new SKOutputBool(sk_path, config_path);

    ConfigItem(alarm_sk_output)
        ->set_title(config_title)
        ->set_description(config_description);

    alarm_input->connect_to(alarm_sk_output);
  }

  return alarm_input;
}
