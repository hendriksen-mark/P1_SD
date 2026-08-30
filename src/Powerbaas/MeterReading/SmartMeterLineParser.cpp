#include "Powerbaas/MeterReading/SmartMeterLineParser.h"

String SmartMeterLineParser::parse(char *line, MeterReading &meterReading)
{

  float result;
  char tms[14];

  // belgium
  // @TEST: smartMeterLineParser_Netherlands
  // @TEST: smartMeterLineParser_Belgium
  char country[3];
  if (sscanf(line, "/%3s", &country) == 1)
  {
    if (strcmp(country, "FLU") == 0)
    {
      _isBelgium = true;
    }
    return String(country);
  }

  // 0-0:1.0.0 = Timestamp
  else if (sscanf(line, "0-0:1.0.0(%13s", &tms) == 1)
  {
    strncpy(meterReading.timestamp, tms, sizeof(meterReading.timestamp) - 1);
    meterReading.timestamp[sizeof(meterReading.timestamp) - 1] = '\0';
    return ("1.0.0");
  }

  // 1-0:1.7.0 = Huidig verbruik
  // @TEST: smartMeterLineParser_IskraME382_parseCurrentPowerDeliver
  // @TEST: smartMeterLineParser_IskraAM550_parseCurrentPowerDeliver
  else if (sscanf(line, "1-0:1.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerDeliver = result;
    meterReading.powerUsage = 0;
    auto shortage = result;
    if (shortage > 0)
    {
      meterReading.powerUsage = shortage;
    }
    return ("1.7.0");
  }

  // 1-0:2.7.0 = Huidig teruglever
  // @TEST: smartMeterLineParser_IskraME382_parseCurrentPowerReturn
  // @TEST: smartMeterLineParser_IskraAM550_parseCurrentPowerReturn
  else if (sscanf(line, "1-0:2.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerReturn = result;
    auto oversupply = result;
    if (oversupply > 0)
    {
      meterReading.powerUsage = (meterReading.powerUsage - oversupply);
    }
    return ("2.7.0");
  }

  // Amps line 1 / 3
  else if (sscanf(line, "1-0:31.7.0(%f*A", &result) == 1)
  {
    meterReading.currentL1 = result;
    return ("31.7.0");
  }
  else if (sscanf(line, "1-0:51.7.0(%f*A", &result) == 1)
  {
    meterReading.currentL2 = result;
    return ("51.7.0");
  }
  else if (sscanf(line, "1-0:71.7.0(%f*A", &result) == 1)
  {
    meterReading.currentL3 = result;
    return ("71.7.0");
  }

  // Voltages line 1 / 3
  else if (sscanf(line, "1-0:32.7.0(%f*V", &result) == 1)
  {
    meterReading.voltageL1 = result;
    return ("32.7.0");
  }
  else if (sscanf(line, "1-0:52.7.0(%f*V", &result) == 1)
  {
    meterReading.voltageL2 = result;
    return ("52.7.0");
  }
  else if (sscanf(line, "1-0:72.7.0(%f*V", &result) == 1)
  {
    meterReading.voltageL3 = result;
    return ("72.7.0");
  }

  // Power line 1 / 3
  else if (sscanf(line, "1-0:21.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerL1Deliver = result;
    auto shortageL1 = result;
    if (shortageL1 > 0)
    {
      meterReading.powerL1 = shortageL1;
    }
    return ("21.7.0");
  }
  else if (sscanf(line, "1-0:22.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerL1Return = result;
    auto oversupplyL1 = result;
    if (oversupplyL1 > 0)
    {
      meterReading.powerL1 = -oversupplyL1;
    }
    return ("22.7.0");
  }
  else if (sscanf(line, "1-0:41.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerL2Deliver = result;
    auto shortageL2 = result;
    if (shortageL2 > 0)
    {
      meterReading.powerL2 = shortageL2;
    }
    return ("41.7.0");
  }
  else if (sscanf(line, "1-0:42.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerL2Return = result;
    auto oversupplyL2 = result;
    if (oversupplyL2 > 0)
    {
      meterReading.powerL2 = -oversupplyL2;
    }
    return ("42.7.0");
  }
  else if (sscanf(line, "1-0:61.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerL3Deliver = result;
    auto shortageL3 = result;
    if (shortageL3 > 0)
    {
      meterReading.powerL3 = shortageL3;
    }
    return ("61.7.0");
  }
  else if (sscanf(line, "1-0:62.7.0(%f", &result) == 1)
  {
    meterReading.currentPowerL3Return = result;
    auto oversupplyL3 = result;
    if (oversupplyL3 > 0)
    {
      meterReading.powerL3 = -oversupplyL3;
    }
    return ("62.7.0");
  }

  // MBUS  devices
  uint8_t mbusDevice = 0;
  uint8_t mbusDeviceType = 0;
  if (sscanf(line, "0-%hhu:24.1.0(%hhu)", &mbusDevice, &mbusDeviceType) == 2)
  {
    _currentMbusDevice = mbusDevice;
    _currentMbusDeviceType = mbusDeviceType;
  }

  // 0-?:24.2.1 = MBUS Gas meter 1 tm 4 - Summer/Winter
  char gasTime[14]; // Buffer voor de 13-delige timestamp (bijv. 260802021200W YYMMDDhhmmssX)
  if (sscanf(line, "0-%hhu:24.2.1(%13s)(%f*m3)", &mbusDevice, &gasTime, &result) == 3)
  {
    if (mbusDevice == _currentMbusDevice && _currentMbusDeviceType == 3)
    {
      meterReading.gas = result;
      strncpy(meterReading.gasTimestamp, gasTime, sizeof(meterReading.gasTimestamp) - 1);
      meterReading.gasTimestamp[sizeof(meterReading.gasTimestamp) - 1] = '\0';
      _currentMbusDeviceType = 0;
    }
    return ("24.2.1");
  }

  // Fallback Gas DSMR2.2
  // @TEST: smartMeterLineParser_IskraME382_parseGas
  if (sscanf(line, "(%f)", &result) == 1)
  {
    meterReading.gas = result;
    return ("fallback");
  }

  // Fallback Gas Belgium LGF5E360
  if (sscanf(line, "0-%hhu:24.2.3(%13s)(%f*m3)", &mbusDevice, &gasTime, &result) == 3)
  {
    if (mbusDevice == _currentMbusDevice && _currentMbusDeviceType == 3)
    {
      meterReading.gas = result;
      strcpy(meterReading.gasTimestamp, gasTime);
      _currentMbusDeviceType = 0;
    }
    return ("24.2.3");
  }

  // parse country differences
  if (_isBelgium)
  {
    return (parseBelgium(line, meterReading));
  }
  else
  {
    return (parseNetherlands(line, meterReading));
  }
}

String SmartMeterLineParser::parseNetherlands(char *line, MeterReading &meterReading)
{

  float result;

  // 1-0:1.8.1 = Verbruik dal
  if (sscanf(line, "1-0:1.8.1(%f", &result) == 1)
  {
    meterReading.powerDeliverLow = result;
    return ("1.8.1");
  }

  // 1-0:1.8.2 = Verbruik piek
  else if (sscanf(line, "1-0:1.8.2(%f", &result) == 1)
  {
    meterReading.powerDeliverHigh = result;
    return ("1.8.2");
  }

  // 1-0:2.8.1 = Teruggeleverd dal
  else if (sscanf(line, "1-0:2.8.1(%f", &result) == 1)
  {
    meterReading.powerReturnLow = result;
    return ("2.8.1");
  }

  // 1-0:2.8.2 = Teruggeleverd piek
  else if (sscanf(line, "1-0:2.8.2(%f", &result) == 1)
  {
    meterReading.powerReturnHigh = result;
    return ("2.8.2");
  }

  return ("");
}

String SmartMeterLineParser::parseBelgium(char *line, MeterReading &meterReading)
{

  float result;

  // 1-0:1.8.1 = Verbruik piek
  // @TEST: smartMeterLineParser_Belgium_parseHighTariff
  if (sscanf(line, "1-0:1.8.1(%f", &result) == 1)
  {
    meterReading.powerDeliverHigh = result;
    return ("1.8.1");
  }

  // 1-0:1.8.2 = Verbruik dal
  else if (sscanf(line, "1-0:1.8.2(%f", &result) == 1)
  {
    meterReading.powerDeliverLow = result;
    return ("1.8.2");
  }

  // 1-0:2.8.1 = Injectie piek
  else if (sscanf(line, "1-0:2.8.1(%f", &result) == 1)
  {
    meterReading.powerReturnHigh = result;
    return ("2.8.1");
  }

  // 1-0:2.8.2 = Injectie dal
  else if (sscanf(line, "1-0:2.8.2(%f", &result) == 1)
  {
    meterReading.powerReturnLow = result;
    return ("2.8.2");
  }

  return ("");
}

/*
uint32_t SmartMeterLineParser::resultToInt(const double& result) {
    return uint32_t(result*1000);
}
*/
