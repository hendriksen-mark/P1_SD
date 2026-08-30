#ifndef P1_H
#define P1_H

#pragma once

#include <Powerbaas/Powerbaas.h>
#include <WebServer.h>
#include <HTTPUpdateServer.h>
#include <WiFiClientSecure.h>
#include <ReadyMail.h>

#include "functions.h"
#include "config.h"
#include "file_manager.h"
#include "mail.h"

void P1_setup();
void P1_loop();
void handleNotFound_P1();
String determine_p1_file_name(String input);
String formatDate(const char *input);
String formatTime(const char *input);
String formatDateTime(const char *input);
void sendEmail(const char *fileName);
void removeOldFiles();

#endif // P1_H
