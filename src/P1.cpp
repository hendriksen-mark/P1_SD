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

const unsigned long requestIntervalMs = SAVE_INTERVAL_MINUTES * 60UL * 1000UL;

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

void updateSmartMeterRequestPin()
{
    bool outputRequestsData = digitalRead(PIN_REQ_OUT) == LOW;
    digitalWrite(PIN_REQ_IN, (requestInProgress || outputRequestsData) ? HIGH : LOW);
}

void startSmartMeterRequest()
{
    if (requestInProgress)
    {
        return;
    }

    requestInProgress = true;
    updateSmartMeterRequestPin();
    REMOTE_LOG_INFO("Smart Meter request started");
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
    time_t removeTime = getLocalEpoch() - (MAX_FILE_AGE_DAYS * 24 * 60 * 60); // Calculate the epoch time for the cutoff date
    struct tm *removeTm = localtime(&removeTime);
    char removeDate[11]; // YYYY-MM-DD requires 10 characters + null terminator
    snprintf(removeDate, sizeof(removeDate), "%04d-%02d-%02d", removeTm->tm_year + 1900, removeTm->tm_mon + 1, removeTm->tm_mday);
    String removeDateStr = String(removeDate);
    String removeFileName = determine_p1_file_name(removeDateStr);
    if (fs_exists(removeFileName.c_str()))
    {
        fs_remove(removeFileName.c_str());
        REMOTE_LOG_INFO("Removed old file:", removeFileName);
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
        if (!requestInProgress)
        {
            return;
        }

        if(logRequiredSmartMeterLines(receivedStrings))
        {
            currentDate = formatDate(meterReading.timestamp);
            if (currentDate.isEmpty())
            {
                return;
            }

            currentTimeStamp = meterReading.timestamp;

            if (!prepareCurrentP1File(currentDate))
            {
                return;
            }

            String message = formatDateTime(meterReading.timestamp) + ";";
            message += String(meterReading.powerDeliverHigh, 3) + ";";
            message += String(meterReading.powerDeliverLow, 3) + ";";
            message += String(meterReading.powerReturnHigh, 3) + ";";
            message += String(meterReading.powerReturnLow, 3) + ";";
            message += String(meterReading.gas, 3) + ";";
            message += String(formatDateTime(meterReading.gasTimestamp)) + ";\n";
            if (writeCSVFile(currentFileName.c_str(), message))
            {
                infoLedPulse(1, 100);
                finishSmartMeterRequest();
            }
    } });

    startSmartMeterRequest();
    powerbaas.setup();
}

void P1_loop()
{
    server_P1.handleClient();
    updateSmartMeterRequestPin();
    powerbaas.receive();

    if (!requestInProgress && millis() - lastRequestTime >= requestIntervalMs)
    {
        startSmartMeterRequest();
    }
}
