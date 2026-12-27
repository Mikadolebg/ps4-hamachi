#ifndef HAMACHI_LOG_BACKUP_H
#define HAMACHI_LOG_BACKUP_H

/* The logs that help to find a problem, copied where they can be taken:
   the engine's and the app's, and the recorded traffic while it is on.
   None holds a password. */

#define LOGS_FOLDER "hamachi-logs"

enum log_place
{
    LOGS_ON_USB, /* in LOGS_FOLDER on the drive */
    LOGS_ON_PS4  /* in /data/LOGS_FOLDER, within reach of FTP */
};

/* Replaces the ones saved before. NULL, or what went wrong. */
const char* save_logs(enum log_place place);

/* The recording of the packets of the Hamachi network, from the next start
   of Hamachi on. */
int traffic_recorded(void);
void traffic_record(int on);

#endif
