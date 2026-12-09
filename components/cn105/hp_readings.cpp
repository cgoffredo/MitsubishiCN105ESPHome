#include "cn105.h"
#include <algorithm>
#include <esphome/core/helpers.h>

using namespace esphome;


void CN105Climate::generateExtraComponents() {
    /*this->iSee_sensor = new binary_sensor::BinarySensor();
    this->iSee_sensor->set_name("iSee sensor");
    this->iSee_sensor->publish_initial_state(false);
    App.register_binary_sensor(this->iSee_sensor);*/

}

void CN105Climate::set_vertical_vane_select(
    VaneOrientationSelect* vertical_vane_select) {

    this->vertical_vane_select_ = vertical_vane_select;

    // builds option list from SwiCago vaneMap
    this->vertical_vane_select_->traits.set_options({
        VANE_MAP[0], VANE_MAP[1], VANE_MAP[2], VANE_MAP[3], VANE_MAP[4], VANE_MAP[5], VANE_MAP[6]
        });

    this->vertical_vane_select_->setCallbackFunction([this](const char* setting) {

        ESP_LOGD("EVT", "vane.control() -> Demande un chgt de rÃ©glage de la vane: %s", setting);

        this->setVaneSetting(setting);
        this->wantedSettings.hasChanged = true;
        this->wantedSettings.hasBeenSent = false;
        this->wantedSettings.lastChange = CUSTOM_MILLIS;
        });

}

void CN105Climate::set_horizontal_vane_select(
    VaneOrientationSelect* horizontal_vane_select, const std::vector<std::string>& options) {
    this->horizontal_vane_select_ = horizontal_vane_select;

    // Use provided options if not empty, and filter out any options that are not in WIDEVANE_MAP to ensure validity,
    // otherwise use all options from WIDEVANE_MAP
    if (!options.empty()) {
        this->horizontal_vane_options_strings_.clear();
        for (const auto& option : options) {
            if (std::find(std::begin(WIDEVANE_MAP), std::end(WIDEVANE_MAP), option) != std::end(WIDEVANE_MAP)) {
                this->horizontal_vane_options_strings_.push_back(option);
            }
        }
    } else {
        this->horizontal_vane_options_strings_.assign(std::begin(WIDEVANE_MAP), std::end(WIDEVANE_MAP));
    }

    // Build FixedVector of const char* for set_options
    FixedVector<const char*> fixedOptions;
    fixedOptions.init(this->horizontal_vane_options_strings_.size());
    for (const auto& str : this->horizontal_vane_options_strings_) {
        fixedOptions.push_back(str.c_str());
    }
    this->horizontal_vane_select_->traits.set_options(fixedOptions);

    this->horizontal_vane_select_->setCallbackFunction([this](const char* setting) {
        ESP_LOGD("EVT", "wideVane.control() -> Demande un chgt de rÃ©glage de la wideVane: %s", setting);

        this->setWideVaneSetting(setting);
        this->wantedSettings.hasChanged = true;
        this->wantedSettings.hasBeenSent = false;
        this->wantedSettings.lastChange = CUSTOM_MILLIS;
        });

}

void CN105Climate::set_airflow_control_select(
    VaneOrientationSelect* airflow_control_select) {
    this->airflow_control_select_ = airflow_control_select;

    this->airflow_control_select_->traits.set_options({
        AIRFLOW_CONTROL_MAP[0], AIRFLOW_CONTROL_MAP[1], AIRFLOW_CONTROL_MAP[2]
        });

    this->airflow_control_select_->setCallbackFunction([this](const char* setting) {
        if (strcmp(this->currentSettings.wideVane, lookupByteMapValue(WIDEVANE_MAP, WIDEVANE, 8, 0x80 & 0x0F)) == 0) {
            ESP_LOGD("EVT", "airFlow -> Request for change of airflow control setting: %s", setting);

            this->setAirflowControlSetting(setting);
            this->wantedRunStates.hasChanged = true;
            this->wantedRunStates.hasBeenSent = false;
            this->wantedRunStates.lastChange = CUSTOM_MILLIS;
        } else {
            this->airflow_control_select_->publish_state(this->currentRunStates.airflow_control);
        }
        });
}

void CN105Climate::set_compressor_frequency_sensor(
    sensor::Sensor* compressor_frequency_sensor) {
    this->compressor_frequency_sensor_ = compressor_frequency_sensor;
}

void CN105Climate::set_target_humidity_sensor(
    sensor::Sensor* target_humidity_sensor) {
    this->target_humidity_sensor_ = target_humidity_sensor;
}

void CN105Climate::set_input_power_sensor(
    sensor::Sensor* input_power_sensor) {
    this->input_power_sensor_ = input_power_sensor;
}

void CN105Climate::set_kwh_sensor(
    sensor::Sensor* kwh_sensor) {
    this->kwh_sensor_ = kwh_sensor;
}

void CN105Climate::set_runtime_hours_sensor(
    sensor::Sensor* runtime_hours_sensor) {
    this->runtime_hours_sensor_ = runtime_hours_sensor;
}

void CN105Climate::set_outside_air_temperature_sensor(
    sensor::Sensor* outside_air_temperature_sensor) {
    this->outside_air_temperature_sensor_ = outside_air_temperature_sensor;
}

void CN105Climate::set_isee_sensor(esphome::binary_sensor::BinarySensor* iSee_sensor) {
    this->iSee_sensor_ = iSee_sensor;
}

void CN105Climate::set_stage_sensor(esphome::text_sensor::TextSensor* stage_sensor) {
    this->stage_sensor_ = stage_sensor;
}
void CN105Climate::set_use_stage_for_operating_status(bool value) {
    this->use_stage_for_operating_status_ = value;
    ESP_LOGI(TAG, "Using stage sensor as operating fallback: %s", value ? "true" : "false");
}

void CN105Climate::set_functions_sensor(esphome::text_sensor::TextSensor* Functions_sensor) {
    this->Functions_sensor_ = Functions_sensor;
}

void CN105Climate::set_functions_get_button(FunctionsButton* Button) {
    this->Functions_get_button_ = Button;
    this->Functions_get_button_->setCallbackFunction([this]() {
        ESP_LOGI(LOG_CYCLE_TAG, "Retrieving functions");

        if (this->Functions_sensor_ != nullptr) {
            this->Functions_sensor_->publish_state("Operation pending, please wait.");
        }

        // Request function settings from the heat pump.
        this->isGetFunctions_ = true;

        // The response is handled in heatpumpFunctions.cpp
        });
}

void CN105Climate::set_functions_set_button(FunctionsButton* Button) {
    this->Functions_set_button_ = Button;
    this->Functions_set_button_->setCallbackFunction([this]() {

        if (!this->functions.isValid()) {
            if (this->Functions_sensor_ != nullptr) {
                this->Functions_sensor_->publish_state("Please get the functions first.");
            }
            return;
        }

        ESP_LOGI(LOG_CYCLE_TAG, "Setting code %i to value %i", this->functions_code_, this->functions_value_);
        this->functions.setValue(this->functions_code_, this->functions_value_);

        if (this->Functions_sensor_ != nullptr) {
            this->Functions_sensor_->publish_state("Operation pending, please wait.");
        }

        // Now send the codes.
        this->isSetFunctions_ = true;

        });
}

void CN105Climate::set_functions_set_code(FunctionsNumber* Number) {
    this->Functions_set_code_ = Number;
    this->Functions_set_code_->setCallbackFunction([this](float x) {
        // store the code
        this->functions_code_ = (int)x;
        });

}
void CN105Climate::set_functions_set_value(FunctionsNumber* Number) {
    this->Functions_set_value_ = Number;
    this->Functions_set_value_->setCallbackFunction([this](float x) {
        // store the value
        this->functions_value_ = (int)x;
        });
}

void CN105Climate::set_air_purifier_switch(HVACOptionSwitch* Switch) {
    this->air_purifier_switch_ = Switch;
    this->air_purifier_switch_->setCallbackFunction([this](bool state) {
        this->wantedRunStates.air_purifier = state;

        this->wantedRunStates.hasChanged = true;
        this->wantedRunStates.hasBeenSent = false;
        this->wantedRunStates.lastChange = CUSTOM_MILLIS;
        });
}

void CN105Climate::set_night_mode_switch(HVACOptionSwitch* Switch) {
    this->night_mode_switch_ = Switch;
    this->night_mode_switch_->setCallbackFunction([this](bool state) {
        this->wantedRunStates.night_mode = state;

        this->wantedRunStates.hasChanged = true;
        this->wantedRunStates.hasBeenSent = false;
        this->wantedRunStates.lastChange = CUSTOM_MILLIS;
        });
}

void CN105Climate::set_circulator_switch(HVACOptionSwitch* Switch) { // only in HEAT mode? Manual says so, but it is possible to set the bit. The remote will not do it.
    this->circulator_switch_ = Switch;
    this->circulator_switch_->setCallbackFunction([this](bool state) {
        this->wantedRunStates.circulator = state;

        this->wantedRunStates.hasChanged = true;
        this->wantedRunStates.hasBeenSent = false;
        this->wantedRunStates.lastChange = CUSTOM_MILLIS;
        });
}

void CN105Climate::set_sub_mode_sensor(esphome::text_sensor::TextSensor* Sub_mode_sensor) {
    this->Sub_mode_sensor_ = Sub_mode_sensor;
}

void CN105Climate::set_auto_sub_mode_sensor(esphome::text_sensor::TextSensor* Auto_sub_mode_sensor) {
    this->Auto_sub_mode_sensor_ = Auto_sub_mode_sensor;
}

void CN105Climate::set_error_code_sensor(esphome::text_sensor::TextSensor* error_code_sensor) {
    this->error_code_sensor_ = error_code_sensor;
}

void CN105Climate::set_remote_temp_source(esphome::sensor::Sensor* source) {
    this->remote_temp_source_ = source;
    // Subscribe to source sensor state changes and auto-feed remote temperature
    //
    // PATCHED 2026-09-03: this used to hand the sensor's raw Celsius value
    // (a naive linear F->C conversion done in the bridge yaml's room_temp
    // filter) straight to set_remote_temperature(), which stores it as-is
    // with no further conversion. That's inconsistent with how setpoints are
    // handled: processTemperatureChange() runs call.get_target_temperature()
    // through fahrenheitSupport_.normalizeUiTemperatureToHeatpumpTemperature()
    // first, snapping it to the exact Celsius value Mitsubishi's own firmware
    // table associates with the nearest whole Fahrenheit degree -- not a
    // naive linear conversion. Skipping that step here meant a room temp
    // like 71F (linear: 21.667C) got encoded (encode_remote_temperature's own
    // round-to-nearest-0.5C) as 21.5C -- the unit's real "70F" notch -- so
    // even a fully-adopted remote temperature would read back as 70F, a full
    // degree off from what was actually pushed. Applying the same
    // normalization here that setpoints already use makes 71F resolve to the
    // table's exact 22.0C entry, which round-trips back through
    // normalizeHeatpumpTemperatureToUiTemperature() to display exactly 71F --
    // matching what's actually supplied, the way this mechanism is meant to
    // work. Deliberately NOT applied inside set_remote_temperature() itself:
    // that function is also called directly with a literal 0 (cn105.cpp,
    // pingExternalTemperature's timeout fallback) as a "disabled/reset"
    // sentinel checked via remoteTemperature_ > 0 elsewhere -- normalizing
    // that call too would turn 0 into the table's lowest entry (~16C) and
    // break the timeout/disable logic. Scoping the fix to this one real
    // sensor-fed call site avoids that.
    //
    // PATCHED 2026-09-04: this fix made what's SENT to the unit table-snapped,
    // but the "Remote Temperature Control Active" margin check in
    // hp_readings.cpp was still comparing that same table-snapped value
    // against the unit's raw 0.5°C-grid reading -- coupling a display
    // accuracy fix to an unrelated connectivity check. Store the plain linear
    // conversion separately (remoteTemperatureLinear_) purely for that
    // comparison, so the margin check works the same way it did before this
    // fix landed, while the unit still gets the table-snapped value.
    source->add_on_state_callback([this](float value) {
        this->remoteTemperatureLinear_ = value;

        // PATCHED 2026-12-09: whole-degree-F hysteresis on the remote-temp
        // snap. normalizeUiTemperatureToHeatpumpTemperature() rounds to the
        // nearest whole-F table entry, and set_remote_temperature() re-sends
        // every incoming sample to the unit immediately (#474) -- so a
        // source hovering near an X.5F boundary flips the unit's room
        // reading by a full ~0.9F (adjacent table entries) on plain sensor
        // noise or the HA-side +/-0.1F keepalive nudge. Setpoints snap to
        // the same table, so each flip crosses the satisfy threshold: the
        // unit short-cycles full-blast/off instead of modulating. Observed
        // 2026-12-08/09: BTU/h sawtooth, and "Current Temperature (from
        // unit)" square-waving between exactly two adjacent whole-F levels.
        // Deadband: hold the previous whole-F step until the linear value
        // is at least 0.3F PAST the boundary in the new direction. Real
        // moves of ~0.8F+ still cross; noise and the nudge cannot. Static
        // local: single component instance, no header change.
        if (!(value > 0.0f)) {
            // NaN, zero, or negative: not a real temperature (NaN fails
            // every comparison, so this catches it without <cmath>).
            return;
        }
        float fahrenheit = value * 1.8f + 32.0f;      // linear F
        int want = (int)(fahrenheit + 0.5f);          // nearest whole F (temps positive)
        static float last_whole_f = -999.0f;          // -999: nothing accepted yet
        if (last_whole_f > -100.0f && want != (int)last_whole_f) {
            float boundary = (float)((int)fahrenheit) + 0.5f;
            const float deadband = 0.3f;
            float beyond = (want > (int)last_whole_f)
                           ? (fahrenheit - boundary)     // climbing past boundary
                           : (boundary - fahrenheit);    // falling past boundary
            if (beyond < deadband) {
                want = (int)last_whole_f;               // hold previous step
            }
        }
        last_whole_f = (float)want;
        // Feed normalize() the exact linear C of the chosen whole F so its
        // round-trip resolves back to that same table entry.
        float chosen_celsius = ((float)want - 32.0f) / 1.8f;
        this->set_remote_temperature(this->fahrenheitSupport_.normalizeUiTemperatureToHeatpumpTemperature(chosen_celsius));
    });
}

void CN105Climate::set_remote_temp_source_info_sensor(esphome::text_sensor::TextSensor* info_sensor) {
    this->remote_temp_source_info_sensor_ = info_sensor;
    // Publish the source sensor name on next loop
    if (this->remote_temp_source_ != nullptr) {
        info_sensor->publish_state(this->remote_temp_source_->get_name());
    }
}

void CN105Climate::set_hp_uptime_connection_sensor(cn105::HpUpTimeConnectionSensor* hp_up_connection_sensor) {
    this->hp_uptime_connection_sensor_ = hp_up_connection_sensor;
}

void CN105Climate::set_use_fahrenheit_support_mode(FahrenheitMode mode) {
    this->fahrenheitSupport_.setUseFahrenheitSupportMode(mode);
    const char* mode_name = (mode == FahrenheitMode::OFF) ? "disabled" :
                           (mode == FahrenheitMode::STANDARD) ? "standard" :
                           (mode == FahrenheitMode::ALT) ? "alt" : "msz_a24na";
    ESP_LOGI(TAG, "Fahrenheit compatibility mode: %s", mode_name);
}

void CN105Climate::set_msz_a24na_setpoint_table(bool value) {
    this->use_msz_a24na_setpoint_table_ = value;
    if (value) {
        this->traits_.set_visual_min_temperature(16.0f);
        this->traits_.set_visual_max_temperature(31.0f);
    }
    ESP_LOGI(TAG, "MSZ-A24NA setpoint table: %s", value ? "enabled" : "disabled");
}

void CN105Climate::add_hardware_setting(HardwareSettingSelect* setting) {
    this->hardware_settings_.push_back(setting);
    setting->setCallbackFunction([this, setting](const std::string& value, int int_value) {
        ESP_LOGI(LOG_FUNCTIONS_TAG, "Hardware setting change: Code %d -> %d (%s)", setting->get_code(), int_value, value.c_str());

        // Optimistic update done in component

        // Update internal structure
        this->functions.setValue(setting->get_code(), int_value);

        // Trigger write to device
        this->isSetFunctions_ = true;
        });
}
