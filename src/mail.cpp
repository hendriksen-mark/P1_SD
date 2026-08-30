#include "mail.h"
WiFiClientSecure ssl_client;
SMTPClient smtp(ssl_client);
File myFile;

void statusCallback(SMTPStatus status)
{
    REMOTE_LOG_INFO(F("SMTP Status:"), status.text);
}

void mail_setup()
{
    ssl_client.setInsecure();
}

void fileCb(File &file, const char *filename, readymail_file_operating_mode mode)
{
    switch (mode)
    {
    case readymail_file_mode_open_read:
        myFile = fs_open(filename, FILE_OPEN_MODE_READ);
        break;
    case readymail_file_mode_open_write:
        myFile = fs_open(filename, FILE_OPEN_MODE_WRITE);
        break;
    case readymail_file_mode_open_append:
        myFile = fs_open(filename, FILE_OPEN_MODE_APPEND);
        break;
    case readymail_file_mode_remove:
        fs_remove(filename);
        break;
    default:
        break;
    }

    // This is required by library to get the file object
    // that uses in its read/write processes.
    file = myFile;
}

void sendEmail(const char *fileName)
{
    if (!fs_exists(fileName))
    {
        REMOTE_LOG_ERROR("File does not exist:", fileName);
        return;
    }

    for (int attempt = 0; attempt < MAX_EMAIL_RETRIES; attempt++)
    {
        if (attempt > 0)
        {
            unsigned long delayTime = RETRY_DELAY_MS * (1 << (attempt - 1)); // Exponential backoff: 2s, 4s, 8s
            REMOTE_LOG_INFO("Email send retry attempt:", attempt, "- waiting", delayTime, "ms");
            delay(delayTime);
        }

        SMTPMessage message;
        message.headers.add(rfc822_subject, "P1 Data Export van Gisteren");
        message.headers.add(rfc822_from, "P1 Data Export <" + String(AUTHOR_EMAIL) + ">");
        message.headers.add(rfc822_to, "User <" + String(RECIPIENT_EMAIL) + ">");

        message.text.body("In de bijlage vindt u het CSV-bestand met de P1-meterstanden van gisteren.\n");

        message.timestamp = getLocalEpoch();

        Attachment attachment;
        attachment.filename = fileName + 1; // Remove the '/' from the name for the mail
        attachment.mime = "text/csv";
        attachment.name = fileName + 1; // Remove the '/' from the name for the mail
        attachment.content_id = "";
        attachment.attach_file.callback = fileCb;
        attachment.attach_file.path = String(fileName);
        // Specify only when content is already encoded.
        // attachment.content_encoding = "base64";
        message.attachments.add(attachment, attach_type_attachment);

        // Set connection timeout
        smtp.connect(SMTP_HOST, SMTP_PORT, statusCallback);
        if (!smtp.isConnected())
        {
            REMOTE_LOG_ERROR("SMTP Connection failed on attempt", attempt + 1);
            if (attempt < MAX_EMAIL_RETRIES - 1)
                continue; // Retry
            else
            {
                REMOTE_LOG_ERROR("Email send failed after", MAX_EMAIL_RETRIES, "attempts - giving up");
                return;
            }
        }

        smtp.authenticate(AUTHOR_USER, AUTHOR_PASSWORD, readymail_auth_password);
        if (!smtp.isAuthenticated())
        {
            REMOTE_LOG_ERROR("SMTP Authentication failed on attempt", attempt + 1);
            if (attempt < MAX_EMAIL_RETRIES - 1)
                continue; // Retry
            else
            {
                REMOTE_LOG_ERROR("Email authentication failed after", MAX_EMAIL_RETRIES, "attempts");
                return;
            }
        }

        if (!smtp.send(message))
        {
            REMOTE_LOG_ERROR("Email send failed on attempt", attempt + 1);
            if (attempt < MAX_EMAIL_RETRIES - 1)
                continue; // Retry
            else
            {
                REMOTE_LOG_ERROR("Email send failed after", MAX_EMAIL_RETRIES, "attempts");
                return;
            }
        }
        else
        {
            REMOTE_LOG_INFO("Email successfully sent on attempt", attempt + 1, "!");
            return; // Success!
        }
    }
}
