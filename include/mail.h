#ifndef MAIL_H
#define MAIL_H

#pragma once

#include <WiFiClientSecure.h>
#include <ReadyMail.h>

#include "functions.h"
#include "config.h"
#include "file_manager.h"
#include "ntp_client.h"

void mail_setup();
void sendEmail(const char *fileName);

#endif // MAIL_H
