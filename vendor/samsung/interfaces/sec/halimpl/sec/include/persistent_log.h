/*
 *   Copyright (C) 2016 SAMSUNG Convergence NFC
 *
 *   Licensed under the Samsung proprietary License(the "License")
 *   Author: HyunChul Kim <hc77.kim@samsung.com>
 *
 */

#include "hal_msg.h"

#define ADDITIONAL_INFO_SIZE 32
#define MAX_BUFFER_SIZE 51200
#define CMD_BUFFER_SIZE (NCI_CTRL_SIZE * 3 + 3 + ADDITIONAL_INFO_SIZE)
#define FILE_NAME_SIZE 31
#define TIME_LOG_SIZE 21
#define MAX_LOG_FILE 5
#define LAST_LINE_SIZE 50
#define BUFFER_OVERFLOW 1

#define FILENAME_NFC_LOG "/data/vendor/nfc/nci_log"

void persistent_log_write(char *head, int len, char *trace_buffer);
int store_log(uint8_t action);
void getLogTime(char *current_time);
void getPersistNciLog(char* buf, int index);

