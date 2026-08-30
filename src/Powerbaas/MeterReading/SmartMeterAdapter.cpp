#include "Powerbaas/MeterReading/SmartMeterAdapter.h"

// called from Powerbaas every 15seconds
void SmartMeterAdapter::setupSerialAndBaudrate(uint8_t serialMode)
{
  if (_state == SmartMeterState::receiving)
  {
    return;
  }

  _state = SmartMeterState::settingUpSerial;
  _serialMode = serialMode;

  _smartMeter.end();
  delay(100);

  // default 256, need more for longer lines!
  _smartMeter.setRxBufferSize(1024);

  if (_serialMode == 0)
  {
    REMOTE_LOG_DEBUG(" > setting up serial mode 1: 115200, SERIAL_8N1, RX pin", RX, "TX pin", TX, "non_inverted");
    _smartMeter.begin(115200, SERIAL_8N1, RX, TX, false);
  }
  else if (_serialMode == 1)
  {
    REMOTE_LOG_DEBUG(" > setting up serial mode 2: 115200, SERIAL_8N1, RX pin", RX, "TX pin", TX, "inverted");
    _smartMeter.begin(115200, SERIAL_8N1, RX, TX, true);
  }
  else if (_serialMode == 2)
  {
    REMOTE_LOG_DEBUG(" > setting up serial mode 3: 9600, SERIAL_7E1, RX pin", RX, "TX pin", TX, "non_inverted");
    _smartMeter.begin(9600, SERIAL_7E1, RX, TX, false);
  }
  else if (_serialMode == 3)
  {
    REMOTE_LOG_DEBUG(" > setting up serial mode 4: 9600, SERIAL_7E1, RX pin", RX, "TX pin", TX, "inverted");
    _smartMeter.begin(9600, SERIAL_7E1, RX, TX, true);
  }
  else if (_serialMode == 4)
  {
    REMOTE_LOG_DEBUG(" > setting up serial mode 5: 115200, SERIAL_7E1, RX pin", RX, "TX pin", TX, "non_inverted");
    _smartMeter.begin(115200, SERIAL_7E1, RX, TX, false);
  }
  else if (_serialMode == 5)
  {
    REMOTE_LOG_DEBUG(" > setting up serial mode 6: 115200, SERIAL_7E1, RX pin", RX, "TX pin", TX, "inverted");
    _smartMeter.begin(115200, SERIAL_7E1, RX, TX, true);
  }

  _state = SmartMeterState::idle;
}

void SmartMeterAdapter::receive(const MeterReadingCallback &onMeterReading)
{

  if (_state == SmartMeterState::settingUpSerial)
  {
    return;
  }

  while (_smartMeter.available() > 0)
  {

    _lastTelegramCharacter = _smartMeter.read();

    Serial.print(_lastTelegramCharacter);
    _smartMeter.write(_lastTelegramCharacter);

    // Fill buffer up to and including a new line (\n)
    // Check bounds BEFORE writing to prevent buffer overflow
    if (_telegramIndex < TELEGRAM_LINE_SIZE)
    {
      _telegramLine[_telegramIndex] = _lastTelegramCharacter & 127;
      _telegramIndex++;
    }
    else
    {
      _telegramIndex = 0; // Buffer overflow - reset
      REMOTE_LOG_ERROR("SmartMeterAdapter: Buffer overflow detected, resetting");
    }

    // do nothing until we get a \n
    if (_lastTelegramCharacter == '\n')
    {
      // Parse telegram line
      _receivedStrings += _smartMeterLineParser.parse(_telegramLine, _meterReading) + "\n";

      // Message ends with !
      if (_telegramLine[0] == '!')
      {
        // Data readable!
        _state = SmartMeterState::receiving;

        if (onMeterReading)
        {
          onMeterReading(_meterReading, _receivedStrings);
        }
        _receivedStrings = "";
      }

      // Empty buffer again (whole array)
      for (size_t i = 0; i < TELEGRAM_LINE_SIZE; i++)
      {
        _telegramLine[i] = 0;
      }
      _telegramIndex = 0;
    }
  }
}
