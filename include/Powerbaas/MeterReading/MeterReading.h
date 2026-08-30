#ifndef __METER_READING_H__
#define __METER_READING_H__

#pragma once

#include <stdint.h>
#include <functional>
#include <WString.h>

struct MeterReading
{

  char timestamp[14];

  // this is the amount of power currently used, negative if you return to the net, positive if you use from the net
  float currentPowerDeliver;
  float currentPowerReturn;
  float powerUsage; // net usage, positive if you use from the net, negative if you return to the net

  // the amount of power used from the net, low and high rates (some smart meters use 2 rates)
  float powerDeliverHigh;
  float powerDeliverLow;

  // the amount of power returned to the net, low and high rates (some smart meters use 2 rates)
  float powerReturnHigh;
  float powerReturnLow;

  // the amount of gas used from the net
  float gas;
  char gasTimestamp[14];

  // voltage per phase
  float voltageL1;
  float voltageL2;
  float voltageL3;

  // current per phase
  float currentL1;
  float currentL2;
  float currentL3;

  // power per phase
  float powerL1;
  float currentPowerL1Deliver;
  float currentPowerL1Return;
  float powerL2;
  float currentPowerL2Deliver;
  float currentPowerL2Return;
  float powerL3;
  float currentPowerL3Deliver;
  float currentPowerL3Return;
};

typedef std::function<void(const MeterReading &, const String &)> MeterReadingCallback;

#endif
