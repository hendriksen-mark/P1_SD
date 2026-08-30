#include "functions.h"

float info_led_brightness = 0.3; // Default brightness (30% to avoid being too bright)

void serialWait()
{
	// Give user time to open serial monitor: print a heartbeat during the 10s wait
	const int waitMs = 10000;
	const int intervalMs = 500;
	int loops = waitMs / intervalMs;
	for (int i = 0; i < loops; ++i)
	{
		REMOTE_LOG_INFO("Waiting for serial monitor...", (waitMs - i * intervalMs) / 1000, "seconds remaining");
		infoLedPulse(1, intervalMs); // Pulse white while waiting for serial monitor
	}
}

void functions_setup()
{
	// Initialize filesystem (tries preferred if set, falls back)
	if (!fs_begin())
	{
		REMOTE_LOG_ERROR("Failed to initialize any filesystem");
		infoLedError();
		delay(500);
		fs_format();
		infoLedBusy();
		REMOTE_LOG_INFO("Filesystem formatted");
		delay(300);
	}
	else
	{
		REMOTE_LOG_INFO("Filesystem mounted:", fs_get_name());
		log_file();
	}
}

void setInfoLedBrightness(float brightness)
{
	info_led_brightness = constrain(brightness, 0.0, 1.0);
}

void blinkLed(uint8_t count, uint16_t interval)
{
	for (uint8_t i = 0; i < count; i++)
	{
		digitalWrite(REQ_STATUS_LED, LOW);
		delay(interval);
		analogWrite(REQ_STATUS_LED, (int)(info_led_brightness * 255));
		delay(interval);
	}
}

void infoLedOff()
{
	digitalWrite(REQ_STATUS_LED, LOW);
}

void infoLedFadeIn(uint16_t duration)
{
	uint8_t steps = 50;
	uint16_t stepDelay = duration / steps;

	for (uint8_t i = 0; i <= steps; i++)
	{
		float progress = (float)i / steps;
		analogWrite(REQ_STATUS_LED, (int)(progress * info_led_brightness * 255));
		delay(stepDelay);
	}
}

void infoLedFadeOut(uint16_t duration)
{
	uint8_t steps = 50;
	uint16_t stepDelay = duration / steps;

	for (uint8_t i = steps; i > 0; i--)
	{
		float progress = (float)i / steps;
		analogWrite(REQ_STATUS_LED, (int)(progress * info_led_brightness * 255));
		delay(stepDelay);
	}
	analogWrite(REQ_STATUS_LED, 0);
}

void infoLedPulse(uint8_t pulses, uint16_t pulseDuration)
{
	for (uint8_t p = 0; p < pulses; p++)
	{
		infoLedFadeIn(pulseDuration / 2);
		infoLedFadeOut(pulseDuration / 2);
		if (p < pulses - 1)
		{
			delay(pulseDuration / 4); // Short pause between pulses
		}
	}
}

// Status indication helpers
void infoLedIdle()
{
	analogWrite(REQ_STATUS_LED, (int)(info_led_brightness * 255)); // Dim blue for idle
}

void infoLedBusy()
{
	infoLedPulse(1, 1000); // Orange pulse
}

void infoLedSuccess()
{
	infoLedPulse(2, 400); // Two quick green pulses
}

void infoLedError()
{
	blinkLed(3, 100); // Three fast blinks
	delay(200);		  // Brief pause before returning to idle
	infoLedIdle();	  // Return to idle state (dim blue)
}

void factoryReset()
{
	blinkLed(8, 100); // 8 fast blinks
	delay(300);
	infoLedBusy(); // Show formatting in progress
	// Emulate factory reset by removing all files from active FS
	fs_format();
	// WiFi.disconnect(false, true);
	infoLedPulse(2, 400); // Magenta pulses before restart
	ESP.restart();
}

void resetESP()
{
	blinkLed(3, 200);
	delay(500);
	infoLedFadeOut(500); // Smooth fade out before restart
	delay(500);
	ESP.restart();
}

// Generic JSON file helpers
bool readJsonFile(const char *path, JsonDocument &doc)
{
	if (!fs_exists(path))
	{
		REMOTE_LOG_ERROR("readJsonFile: file not found", path);
		return false;
	}
	File file = fs_open(path, "r");
	if (!file)
	{
		REMOTE_LOG_ERROR("readJsonFile: failed to open", path);
		return false;
	}
	size_t size = file.size();
	if (size == 0)
	{
		REMOTE_LOG_ERROR("readJsonFile: empty file", path);
		file.close();
		return false;
	}
	// Read into string to avoid streaming issues
	String content = file.readString();
	file.close();
	DeserializationError err = deserializeJson(doc, content);
	if (err)
	{
		REMOTE_LOG_ERROR("readJsonFile: failed to parse", path);
		return false;
	}

	// Validate that JSON document is not empty
	if (doc.isNull() || (doc.is<JsonObject>() && doc.as<JsonObject>().size() == 0))
	{
		REMOTE_LOG_ERROR("readJsonFile: JSON document is empty", path);
		return false;
	}

	return true;
}

bool writeJsonFile(const char *path, JsonDocument &doc)
{
	File file = fs_open(path, "w");
	if (!file)
	{
		REMOTE_LOG_ERROR("failed to open for write", path);
		return false;
	}
	if (serializeJson(doc, file) == 0)
	{
		REMOTE_LOG_ERROR("failed to write json", path);
		file.close();
		return false;
	}
	file.close();
	return true;
}

bool initializeCSVFile(const char *path, const char *header)
{
	if (fs_exists(path))
	{
		// Verify existing file has the header
		File file = fs_open(path, "r");
		if (!file)
		{
			REMOTE_LOG_ERROR("initializeCSVFile: failed to open existing file", path);
			return false;
		}

		// Check if file is empty (needs header)
		if (file.size() == 0)
		{
			file.close();
			REMOTE_LOG_WARN("CSV file exists but is empty - reinitializing header:", path);
			File writeFile = fs_open(path, "w");
			if (!writeFile)
			{
				REMOTE_LOG_ERROR("failed to open for write", path);
				return false;
			}
			if (writeFile.print(header) == 0)
			{
				REMOTE_LOG_ERROR("failed to write csv header", path);
				writeFile.close();
				return false;
			}
			writeFile.close();
			return true;
		}

		file.close();
		REMOTE_LOG_DEBUG("CSV file already exists:", path);
		return true; // File already exists with content
	}

	File file = fs_open(path, FILE_WRITE);
	if (!file)
	{
		REMOTE_LOG_ERROR("failed to open for write", path);
		return false;
	}
	if (file.print(header) == 0)
	{
		REMOTE_LOG_ERROR("failed to write csv header", path);
		file.close();
		return false;
	}
	file.close();
	REMOTE_LOG_INFO("CSV file initialized:", path);
	return true;
}

bool writeCSVFile(const char *path, const String &content)
{
	File file = fs_open(path, FILE_APPEND);
	if (!file)
	{
		REMOTE_LOG_ERROR("failed to open for write", path);
		return false;
	}

	// Write the content
	size_t bytesWritten = file.print(content);

	// Check if write was successful
	if (bytesWritten == 0)
	{
		REMOTE_LOG_ERROR("failed to write csv - zero bytes written", path);
		file.close();
		return false;
	}

	// Check for write errors
	if (file.getWriteError())
	{
		REMOTE_LOG_ERROR("CSV write error detected - disk may be full", path);
		file.close();
		return false;
	}

	// Verify bytes written match content length
	if (bytesWritten != content.length())
	{
		REMOTE_LOG_ERROR("Partial write detected - wrote", bytesWritten, "of", content.length(), "bytes to", path);
		file.close();
		return false;
	}

	// Flush to ensure data is written
	file.flush();

	// Check for errors after flush
	if (file.getWriteError())
	{
		REMOTE_LOG_ERROR("Write error after flush", path);
		file.close();
		return false;
	}

	file.close();
	REMOTE_LOG_DEBUG("CSV file updated:", path);
	return true;
}
