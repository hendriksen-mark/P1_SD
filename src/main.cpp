#include "log_server.h"
#include "custom_log.h"
#include "ntp_client.h"
#include "functions.h"
#include "config.h"
#include "P1.h"

void setup()
{
  Serial.begin(115200);
  REMOTE_LOG_INFO("Start ESP32");
  pinMode(PIN_REQ_OUT, INPUT);
  pinMode(PIN_REQ_IN, OUTPUT);
  pinMode(REQ_STATUS_LED, OUTPUT);
  digitalWrite(REQ_STATUS_LED, LOW); // Turn off status LED (active high)
  infoLedFadeIn(500);                // Smooth startup indication
  serialWait();
  functions_setup();
  delay(200);

  ESP_Server_setup();
  initializeLogServer();
  initializeNTP();
  ota_setup();
  P1_setup();
  REMOTE_LOG_DEBUG("Setup complete, entering main loop");
}

void loop()
{
  wifi_loop();
  P1_loop();
  handleNTPUpdate();
  yield(); // Prevent watchdog reset - allows ESP32 to handle WiFi/background tasks
}
