/*
 *    Copyright (C) 2017 SAMSUNG Convergence NFC
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at:
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 *
 *    Author: HyunChul Kim <hc77.kim@samsung.com>
 *
 */

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/system_properties.h>
#include <sys/time.h>
#include <time.h>
#include <fcntl.h>

#include "hal.h"
#include "osi.h"
#include "persistent_log.h"

char trace_buffer[MAX_BUFFER_SIZE + CMD_BUFFER_SIZE];
int buffer_index = 0;
int log_file_index = 1;


void persistent_log_write(char *head, int len, char *nci_cmd) {
  int cmd_size = len * 3 + 1;
  char current_time[TIME_LOG_SIZE];

  getLogTime(current_time);

  if (nci_cmd[0] == '0' || nci_cmd[0] == '1') {//only data packet
    int startPayload = 17;
    int cmd_length = cmd_size - 1;
    for (int i = startPayload; i<cmd_length-5; i++) {
      if ((nci_cmd[i]>='0' && nci_cmd[i]<='9')
          ||(nci_cmd[i]>='a' && nci_cmd[i]<='f')
          ||(nci_cmd[i]>='A' && nci_cmd[i]<='F'))
        nci_cmd[i] = 'F';
    }
  }

  sprintf(trace_buffer + buffer_index, "%s%s(%3d) %s\n", current_time, head, len, nci_cmd);
  buffer_index += cmd_size + ADDITIONAL_INFO_SIZE;

  if (buffer_index >= MAX_BUFFER_SIZE) {
    store_log(BUFFER_OVERFLOW);
  }
}

int store_log(uint8_t action) {
  FILE *fd;
  char log_index_prop[PROP_VALUE_MAX] = {0};
  char robot_test_prop[PROP_VALUE_MAX] = {0};
  char file_name[FILE_NAME_SIZE];
  char index_char[4];
  char current_time[TIME_LOG_SIZE];
  char last_line[LAST_LINE_SIZE];

  if (!(__system_property_get(NFC_PROPERTY_LOG_INDEX, log_index_prop))) {
    OSI_loge("There is no %s property!!!", NFC_PROPERTY_LOG_INDEX);
  } else {
    log_file_index = atoi(&log_index_prop[0]) + 1;
  }

  if (__system_property_get(NFC_PROPERTY_ROBOT_TEST_MODE, robot_test_prop)) {
    OSI_logd("Robot test is running!!!");
  }

  if (log_file_index > 5 && strcmp(robot_test_prop, "true"))
    log_file_index = 1;

  sprintf(file_name, "%s%d", FILENAME_NFC_LOG,log_file_index);

  fd = fopen(file_name, "w+");

  if (fd != NULL) {
    memset(current_time, 0x00 , TIME_LOG_SIZE);
    getLogTime(current_time);

    fwrite(trace_buffer, strlen(trace_buffer), 1, fd);

    sprintf(last_line, "Action : %d, Logging Time : %s\n", action, current_time);
    fwrite(last_line, strlen(last_line), 1, fd);
  } else {
    OSI_loge("open error name = %s", file_name);

    memset(trace_buffer, '\0', buffer_index);
    buffer_index = 0;

    return 0;
  }
  fclose(fd);

  sprintf(index_char, "%d", log_file_index);
  __system_property_set(NFC_PROPERTY_LOG_INDEX, index_char);

  memset(trace_buffer, '\0', buffer_index);

  buffer_index = 0;

  OSI_logd("Current file index : %d", log_file_index);
  return log_file_index;
}

void getLogTime(char *current_time) {
  struct timeval val;
  struct tm *ptm;

  gettimeofday(&val, NULL);
  ptm = localtime(&val.tv_sec);

  sprintf(current_time, "%02d-%02d %02d:%02d:%02d.%03ld  ", ptm->tm_mon + 1, ptm->tm_mday, ptm->tm_hour, ptm->tm_min, ptm->tm_sec, val.tv_usec/1000);
}

void getPersistNciLog(char* buf, int index) {
  char file_name[FILE_NAME_SIZE] = {0};
  size_t ret;
  sprintf(file_name, "%s%d", FILENAME_NFC_LOG, index);
  OSI_loge("file_name = %s", file_name);

  int fd = open(file_name, O_RDONLY);
  if (fd < 0) {
    OSI_loge("%s : fail to get FD - file_name = %s", __func__, file_name);
    return;
  }
  ret = read(fd, buf, sizeof(trace_buffer) + LAST_LINE_SIZE);
  if(ret == -1){
    OSI_loge("%s read error", __func__);
    ret = 0;
  }
  buf[ret] = 0;
  close(fd);
}
