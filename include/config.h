#ifndef CONFIG_H
#define CONFIG_H

#pragma once

// ============================================
// General Configuration
// ============================================
#ifndef BASE_PORT
#define BASE_PORT 80
#endif

// P1 IN
#define PIN_DATA_IN 1
#define PIN_REQ_IN 2
#define RX PIN_DATA_IN

// P1 OUT
#define PIN_REQ_OUT 41
#define PIN_DATA_OUT 42
#define TX PIN_DATA_OUT

// Status LED
#define REQ_STATUS_LED 9

#ifndef DEVICE_NAME
#define DEVICE_NAME "P1_SD"
#endif

#define P1_FILE_EXTENSION ".csv"
#define P1_DATE_REGEX "20%.2s-%.2s-%.2s" // Format: YYYY-MM-DD
#define P1_TIME_REGEX "%.2s:%.2s:%.2s"   // Format: HH:MM:SS
#define SAVE_INTERVAL_MINUTES 5          // Minutes between writes to SD card
#define MAX_FILE_AGE_DAYS 31             // Maximum age of files in days before deletion

#define LOG_FILE_NAME "/log.txt"

// ============================================
// LOG Server Configuration
// ============================================
#define LOG_SERVER_PORT 2001
#define MAX_LOG_CONNECTIONS 1      // Log clients (reduced to fit socket limit)
#define LOG_CLIENT_TIMEOUT 60000   // 60 seconds in milliseconds (longer for log clients)
#define MAX_LOG_MESSAGE_LENGTH 512 // Maximum length of log message to prevent memory exhaustion

// ============================================
// Mail Configuration (use private_settings.ini for sensitive info)
// ============================================
#define MAX_EMAIL_RETRIES 3
#define RETRY_DELAY_MS 2000 // Start with 2 second delay

// ============================================
// NTP Time Configuration
// ============================================
#define NTP_ENABLED true            // Enable NTP time synchronization
#define NTP_SERVER "pool.ntp.org"   // NTP server to use
#define NTP_UPDATE_INTERVAL 3600000 // Update every hour (3600 seconds)
#define NTP_TIMEZONE_OFFSET 1       // UTC+1 for Netherlands (CET)
#define NTP_DST_OFFSET 1            // Additional hour for DST (CEST)
#define NTP_TIMEOUT 10000           // 10 second timeout for NTP requests

#endif // CONFIG_H
