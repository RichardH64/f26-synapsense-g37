#include <Arduino.h>
#include <ArduinoBLE.h>

#include "Synapse/Synapse.hpp"

using namespace synapse;

// ---------------- LEDs (XIAO nRF52840 RGB LED is active LOW: 0 = ON, 1 = OFF) ----------------
static DigitalOut led_red  (P0_26, 1);
static DigitalOut led_green(P0_30, 1);
static DigitalOut led_blue (P0_6,  1);

// ---------------- Timers ----------------
static mbed::Ticker  blink_ticker;    // blinks red while a seizure is suspected
static mbed::Timeout alarm_timeout;   // auto-clears the alarm after ALARM_HOLD
static volatile bool alarm_latched = false;
static bool          blinking      = false;
constexpr auto       ALARM_HOLD    = 60s;

static void Blink_Red()     { led_red = !led_red; }      // runs in interrupt context
static void Alarm_Expired() { alarm_latched = false; }   // runs in interrupt context

// ---------------- BLE: Nordic UART Service (nRF Connect shows it as "Nordic UART Service") ----------------
static BLEService              uart_service("6E400001-B5A3-F393-E0A9-E50E24DCCA9E");
static BLEStringCharacteristic tx_char("6E400003-B5A3-F393-E0A9-E50E24DCCA9E", BLERead | BLENotify, 64);   // watch -> phone
static BLEStringCharacteristic rx_char("6E400002-B5A3-F393-E0A9-E50E24DCCA9E", BLEWrite | BLEWriteWithoutResponse, 20); // phone -> watch
static bool ble_ok = false;

static uint8_t       init_status = INIT_OK;
static DetectorState last_state  = STATE_IDLE;

static void Ble_Send(const char *msg) {
   if (ble_ok) tx_char.writeValue(msg);
   #ifdef DEBUG
      Serial.print("BLE> ");
      Serial.println(msg);
   #endif
}

static const char *State_Name(DetectorState s) {
   switch (s) {
      case STATE_CANDIDATE: return "STATE:CHECKING";
      case STATE_SEIZURE:   return "STATE:SEIZURE";
      default:              return "STATE:NORMAL";
   }
}

static void Update_Leds() {
   // Red blink = suspected (candidate), solid red = seizure alarm
   bool want_blink = (last_state == STATE_CANDIDATE) && !alarm_latched;

   if (want_blink && !blinking) {
      blink_ticker.attach(&Blink_Red, 250ms);
      blinking = true;
   } else if (!want_blink && blinking) {
      blink_ticker.detach();
      blinking = false;
   }

   if (!blinking) {
      led_red = (alarm_latched || last_state == STATE_SEIZURE) ? 0 : 1;
   }

   // Blue = phone connected
   led_blue = (ble_ok && BLE.connected()) ? 0 : 1;
}

static void Setup_Ble() {
   if (!BLE.begin()) return;

   BLE.setLocalName("SynapSense");
   BLE.setDeviceName("SynapSense");
   BLE.setAdvertisedService(uart_service);
   uart_service.addCharacteristic(tx_char);
   uart_service.addCharacteristic(rx_char);
   BLE.addService(uart_service);
   tx_char.writeValue("STATE:NORMAL");
   BLE.advertise();
   ble_ok = true;
}

void setup() {
   #ifdef DEBUG
      Serial.begin(115200);
      while (!Serial) {}
   #endif

   init_status = Init_Synapse();
   Setup_Ble();

   #ifdef DEBUG
      Serial.print("Init status: ");
      Serial.println(init_status);   // 0 = OK, 1 = IMU fail, 2 = thread fail
      Serial.print("BLE: ");
      Serial.println(ble_ok ? "OK" : "FAIL");
      Serial.println("t_ms,acc_mg,gyro_dps,freq_x10,ratio_x100,pos,hits,state");
   #endif

   if (init_status != INIT_OK) {
      led_green = 0;   // green + red = device fault (separate from seizure alarm)
      led_red   = 0;
   }
}

void loop() {
   if (ble_ok) {
      BLE.poll();

      // Anything written from the phone = "I'm OK": clear the alarm
      if (rx_char.written()) {
         alarm_timeout.detach();
         alarm_latched = false;
         Ble_Send("ACK:ALARM CLEARED");
      }
   }

   // Device fault: report it separately and stop here
   if (init_status != INIT_OK) {
      static uint32_t last_fault_ms = 0;
      if (millis() - last_fault_ms > 5000) {
         last_fault_ms = millis();
         Ble_Send("FAULT:IMU");
      }
      ThisThread::sleep_for(20ms);
      return;
   }

   Decision d;
   bool alert = false;
   if (Take_Decision(d, alert)) {
      #ifdef DEBUG
         char line[96];
         snprintf(line, sizeof(line), "%lu,%d,%d,%d,%d,%d,%u,%u",
                  (unsigned long)d.timestamp_ms,
                  (int)(d.f.acc_rms_g * 1000),
                  (int)d.f.gyro_rms_dps,
                  (int)(d.f.dom_freq_hz * 10),
                  (int)(d.f.band_ratio * 100),
                  d.f.positive ? 1 : 0,
                  (unsigned)d.hits,
                  (unsigned)d.state);
         Serial.println(line);
      #endif

      if (alert) {
         alarm_latched = true;
         alarm_timeout.attach(&Alarm_Expired, ALARM_HOLD);

         char msg[64];
         snprintf(msg, sizeof(msg), "SEIZURE! conf=%u%% t=%lus",
                  (unsigned)d.confidence, (unsigned long)(d.timestamp_ms / 1000));
         Ble_Send(msg);
      }

      if (d.state != last_state) {
         last_state = d.state;
         Ble_Send(State_Name(d.state));
      }
   }

   Update_Leds();
   ThisThread::sleep_for(20ms);
}
