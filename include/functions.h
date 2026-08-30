#ifndef FUNCTIONS_H
#define FUNCTIONS_H

#pragma once

#include "fs_wrapper.h"
#include <ArduinoJson.h>

#include "config.h"
#include "custom_log.h"

void serialWait();
void functions_setup();
void setInfoLedBrightness(float brightness);
void infoLedOff();
void infoLedFadeIn(uint16_t duration = 500);
void infoLedFadeOut(uint16_t duration = 500);
void infoLedPulse(uint8_t pulses = 1, uint16_t pulseDuration = 1000);
void infoLedIdle();
void infoLedBusy();
void infoLedSuccess();
void infoLedError();
void blinkLed(uint8_t count, uint16_t interval = 200);
void factoryReset();
void resetESP();
bool readJsonFile(const char *path, JsonDocument &doc);
bool writeJsonFile(const char *path, JsonDocument &doc);
bool initializeCSVFile(const char *path, const char *header);
bool writeCSVFile(const char *path, const String &content);

#endif // FUNCTIONS_H
