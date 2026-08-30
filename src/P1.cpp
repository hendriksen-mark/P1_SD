#include "P1.h"

HTTPUpdateServer httpUpdateServer;

WebServer server_P1(BASE_PORT);

Powerbaas powerbaas;

String currentFileName = "";
String currentDate = "";
String previousDate = "";
String currentTimeStamp = "";

unsigned long lastRequestTime = 0;
bool requestInProgress = false;
bool saveRequested = false;      // false for external-port-only reads that should not be saved
bool firstSaveCompleted = false; // becomes true after the first successful CSV write
unsigned long lastDailyEmailTime = 0;
unsigned long lastExternalPortRequestTime = 0;

const unsigned long requestIntervalMs = SAVE_INTERVAL_MINUTES * 60UL * 1000UL;
const unsigned long SCHEDULED_EMAIL_HOUR = 23;   // Send email at 23:00 (11 PM)
const unsigned long SCHEDULED_EMAIL_MINUTE = 59; // At 59 minutes

String P1header = "timestamp;"
                  "powerDeliverHigh(kWh);"
                  "powerDeliverLow(kWh);"
                  "powerReturnHigh(kWh);"
                  "powerReturnLow(kWh);"
                  "gas(m3);"
                  "gasTimestamp;\n";

String requiredLines[] = {
    "1.0.0",  // Timestamp
    "1.8.1",  // Verbruik dal
    "1.8.2",  // Verbruik piek
    "2.8.1",  // Teruggeleverd dal
    "2.8.2",  // Teruggeleverd piek
    "24.2.1", // Gas verbruik
};

bool logRequiredSmartMeterLines(const String &receivedStrings)
{
    bool allRequiredLinesPresent = true;

    for (size_t i = 0; i < sizeof(requiredLines) / sizeof(requiredLines[0]); i++)
    {
        if (receivedStrings.indexOf(requiredLines[i]) >= 0)
        {
            REMOTE_LOG_DEBUG("Received required Smart Meter line:", requiredLines[i]);
            continue;
        }

        allRequiredLinesPresent = false;
        REMOTE_LOG_ERROR("Missing required Smart Meter line:", requiredLines[i]);
    }

    if (allRequiredLinesPresent)
    {
        REMOTE_LOG_INFO("All required Smart Meter lines received for telegram");
    }
    return allRequiredLinesPresent;
}

void applySmartMeterRequestPin(bool outputRequestsData)
{
    digitalWrite(PIN_REQ_IN, (requestInProgress || outputRequestsData) ? HIGH : LOW);
}

void updateSmartMeterRequestPin()
{
    applySmartMeterRequestPin(digitalRead(PIN_REQ_OUT) == LOW);
}

void startSmartMeterRequest(bool shouldSave = true)
{
    if (requestInProgress)
    {
        return;
    }

    requestInProgress = true;
    saveRequested = shouldSave;
    updateSmartMeterRequestPin();
    REMOTE_LOG_INFO("Smart Meter request started", shouldSave ? "(scheduled save)" : "(read-only)");
}

void finishSmartMeterRequest()
{
    requestInProgress = false;
    lastRequestTime = millis();
    updateSmartMeterRequestPin();
    REMOTE_LOG_INFO("Smart Meter request finished");
}

bool prepareCurrentP1File(const String &date)
{
    if (date.isEmpty())
    {
        REMOTE_LOG_ERROR("Cannot prepare P1 file for empty date");
        return false;
    }

    currentFileName = determine_p1_file_name(date);

    if (!initializeCSVFile(currentFileName.c_str(), P1header.c_str()))
    {
        return false;
    }

    if (date == previousDate)
    {
        return true;
    }

    if (!previousDate.isEmpty())
    {
        String previousFileName = determine_p1_file_name(previousDate);
        sendEmail(previousFileName.c_str());
    }

    previousDate = date;
    removeOldFiles();
    return true;
}

String determine_p1_file_name(String input)
{
    return "/" + String(input) + P1_FILE_EXTENSION;
}

String formatDate(const char *input)
{
    if (input == nullptr || strlen(input) < 6)
    {
        REMOTE_LOG_ERROR("Invalid timestamp input:", input);
        return "";
    }

    // Validate that date parts are digits
    for (int i = 0; i < 6; i++)
    {
        if (!isdigit(input[i]))
        {
            REMOTE_LOG_ERROR("Invalid timestamp - non-digit character at position", i, ":", input);
            return "";
        }
    }

    // Validate date ranges (YYMMDD format)
    int month = (input[2] - '0') * 10 + (input[3] - '0');
    int day = (input[4] - '0') * 10 + (input[5] - '0');

    if (month < 1 || month > 12 || day < 1 || day > 31)
    {
        REMOTE_LOG_ERROR("Invalid date values - month:", month, "day:", day);
        return "";
    }

    char buffer[11]; // YYYY-MM-DD requires 10 characters + null terminator
    snprintf(buffer, sizeof(buffer), P1_DATE_REGEX, input, input + 2, input + 4);
    return String(buffer);
}

String formatTime(const char *input)
{
    if (input == nullptr || strlen(input) < 12)
    {
        REMOTE_LOG_ERROR("Invalid timestamp input:", input);
        return "";
    }

    // Validate that time parts are digits
    for (int i = 6; i < 12; i++)
    {
        if (!isdigit(input[i]))
        {
            REMOTE_LOG_ERROR("Invalid timestamp - non-digit character at position", i, ":", input);
            return "";
        }
    }

    // Validate time ranges (HHmmss format at positions 6-12)
    int hour = (input[6] - '0') * 10 + (input[7] - '0');
    int minute = (input[8] - '0') * 10 + (input[9] - '0');
    int second = (input[10] - '0') * 10 + (input[11] - '0');

    if (hour > 23 || minute > 59 || second > 59)
    {
        REMOTE_LOG_ERROR("Invalid time values - hour:", hour, "min:", minute, "sec:", second);
        return "";
    }

    char buffer[9]; // HH:MM:SS requires 8 characters + null terminator
    snprintf(buffer, sizeof(buffer), P1_TIME_REGEX, input + 6, input + 8, input + 10);

    return String(buffer);
}

String formatDateTime(const char *input)
{
    if (input == nullptr || strlen(input) < 12)
    {
        REMOTE_LOG_ERROR("Invalid timestamp input:", input);
        return "";
    }
    return formatDate(input) + " " + formatTime(input);
}

void removeOldFiles()
{
    // Delete ALL files older than MAX_FILE_AGE_DAYS (not just one)
    time_t cutoffTime = getLocalEpoch() - (MAX_FILE_AGE_DAYS * 24 * 60 * 60);
    struct tm *cutoffTm = localtime(&cutoffTime);

    // Try to delete files for all dates older than MAX_FILE_AGE_DAYS
    // We'll try deleting files going back 60 days to be thorough
    for (int daysBack = MAX_FILE_AGE_DAYS; daysBack <= 60; daysBack++)
    {
        time_t checkTime = getLocalEpoch() - (daysBack * 24 * 60 * 60);
        struct tm *checkTm = localtime(&checkTime);
        char checkDate[11];
        snprintf(checkDate, sizeof(checkDate), "%04d-%02d-%02d", checkTm->tm_year + 1900, checkTm->tm_mon + 1, checkTm->tm_mday);
        String checkFileName = determine_p1_file_name(checkDate);

        if (fs_exists(checkFileName.c_str()))
        {
            if (fs_remove(checkFileName.c_str()))
            {
                REMOTE_LOG_INFO("Removed old file:", checkFileName);
            }
            else
            {
                REMOTE_LOG_ERROR("Failed to remove file:", checkFileName);
            }
        }
    }
}

void handleNotFound_P1()
{ // default webserver response for unknow requests
    String message;
    message.reserve(200); // Pre-allocate to reduce memory fragmentation
    message = "File Not Found\n\n";
    message += "URI: ";
    message += server_P1.uri();
    message += "\nMethod: ";
    message += (server_P1.method() == HTTP_GET) ? "GET" : "POST";
    message += "\nArguments: ";
    message += server_P1.args();
    message += "\n";
    for (uint8_t i = 0; i < server_P1.args(); i++)
    {
        message += " " + server_P1.argName(i) + ": " + server_P1.arg(i) + "\n";
    }
    REMOTE_LOG_DEBUG("from:", server_P1.client().remoteIP().toString(), "not found:", server_P1.uri(), "args:", server_P1.args());
    server_P1.send(404, "text/plain", message);
}

void P1_setup()
{
    updateSmartMeterRequestPin();

    server_P1.onNotFound(handleNotFound_P1);
    server_P1.on("/", []()
                 {
        server_P1.sendHeader("Location", "/files", true);
        server_P1.send(302, "text/plain", ""); });
    setup_file(&server_P1);
    server_P1.begin();
    httpUpdateServer.setup(&server_P1);
    mail_setup();

    powerbaas.onMeterReading([](const MeterReading &meterReading, const String &receivedStrings)
                             {
        infoLedPulse(1, 50); // Quick flash: telegram received from meter

        if (!requestInProgress)
        {
            return;
        }

        // External port requests only need the data relayed, not saved
        if (!saveRequested)
        {
            REMOTE_LOG_DEBUG("External port read-only request - data not saved");
            finishSmartMeterRequest();
            return;
        }

        // Validate NTP time is synchronized before saving
        if (!isNTPTimeValid())
        {
            REMOTE_LOG_ERROR("Cannot save data - NTP time not synchronized");
            finishSmartMeterRequest();
            return;
        }

        if(logRequiredSmartMeterLines(receivedStrings))
        {
            currentDate = formatDate(meterReading.timestamp);
            if (currentDate.isEmpty())
            {
                REMOTE_LOG_ERROR("Failed to format date from timestamp:", meterReading.timestamp);
                finishSmartMeterRequest();
                return;
            }

            currentTimeStamp = meterReading.timestamp;

            if (!prepareCurrentP1File(currentDate))
            {
                finishSmartMeterRequest();
                return;
            }

            String message = formatDateTime(meterReading.timestamp) + ";";
            message.reserve(150); // avoid repeated reallocations while appending fields
            if (message.indexOf("0000-00-00") != -1) {
                REMOTE_LOG_ERROR("Skipping data save - invalid timestamp in formatted message");
                finishSmartMeterRequest();
                return;
            }
            message += String(meterReading.powerDeliverHigh, 3) + ";";
            message += String(meterReading.powerDeliverLow, 3) + ";";
            message += String(meterReading.powerReturnHigh, 3) + ";";
            message += String(meterReading.powerReturnLow, 3) + ";";
            message += String(meterReading.gas, 3) + ";";
            message += String(formatDateTime(meterReading.gasTimestamp)) + ";\n";
            if (writeCSVFile(currentFileName.c_str(), message))
            {
                firstSaveCompleted = true;
                infoLedSuccess(); // Double pulse: data saved to SD
                finishSmartMeterRequest();
            }
    } });

    // powerbaas.setup() needs the request pin active to receive data while it
    // probes serial modes, so start requesting regardless of NTP status here;
    // the callback itself guards against saving data with an invalid timestamp
    if (!isNTPTimeValid())
    {
        REMOTE_LOG_WARN("NTP time not yet synchronized - readings will be received but not saved until it is");
    }
    startSmartMeterRequest();

    powerbaas.setup();
}

void checkAndSendDailyEmail()
{
    // getLocalEpoch()/localtime() involve DST math - throttle to once a second
    // instead of running them on every fast P1_loop() pass
    static unsigned long lastEmailCheckMillis = 0;
    if (millis() - lastEmailCheckMillis < 1000)
    {
        return;
    }
    lastEmailCheckMillis = millis();

    // Send email once per day at scheduled time (SCHEDULED_EMAIL_HOUR:SCHEDULED_EMAIL_MINUTE)
    // Only if time is synchronized
    if (!isNTPTimeValid())
    {
        return;
    }

    unsigned long now = getLocalEpoch();
    struct tm *localTm = localtime((time_t *)&now);

    // Check if it's the scheduled email time and we haven't sent today
    if (localTm->tm_hour == SCHEDULED_EMAIL_HOUR && localTm->tm_min == SCHEDULED_EMAIL_MINUTE)
    {
        // Check if we already sent email in the last 60 minutes
        if (millis() - lastDailyEmailTime > 60000)
        {
            if (!previousDate.isEmpty())
            {
                String previousFileName = determine_p1_file_name(previousDate);
                REMOTE_LOG_INFO("Sending scheduled daily email for:", previousDate);
                sendEmail(previousFileName.c_str());
                lastDailyEmailTime = millis();
            }
        }
    }
}

void P1_loop()
{
    server_P1.handleClient();
    // Single read of PIN_REQ_OUT, reused below instead of reading it again
    bool externalDataRequested = (digitalRead(PIN_REQ_OUT) == LOW);
    applySmartMeterRequestPin(externalDataRequested);
    powerbaas.receive();

    // Check for scheduled daily email
    checkAndSendDailyEmail();

    // Handle 5-minute interval data collection
    // Retry immediately once NTP becomes valid until the first save succeeds,
    // instead of waiting out the full interval after the setup-phase request
    if (!requestInProgress && isNTPTimeValid() && (!firstSaveCompleted || millis() - lastRequestTime >= requestIntervalMs))
    {
        startSmartMeterRequest();
    }

    // Handle external port data request (PIN_REQ_OUT)
    // If external device requests data via PIN_REQ_OUT (LOW), trigger immediate read
    // but still only save every 5 minutes
    if (externalDataRequested && !requestInProgress)
    {
        // Debounce: only trigger if request pin was LOW for at least 100ms
        if (millis() - lastExternalPortRequestTime > 500)
        {
            startSmartMeterRequest(false); // read-only: relay data without saving
            lastExternalPortRequestTime = millis();
            REMOTE_LOG_INFO("External data request detected on PIN_REQ_OUT");
        }
    }
}
