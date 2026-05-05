/*
 *    Copyright (C) 2013 SAMSUNG S.LSI
 *
 *   Licensed under the Apache License, Version 2.0 (the "License");
 *   you may not use this file except in compliance with the License.
 *   You may obtain a copy of the License at:
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 *   Unless required by applicable law or agreed to in writing, software
 *   distributed under the License is distributed on an "AS IS" BASIS,
 *   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *   See the License for the specific language governing permissions and
 *   limitations under the License.
 *
 *   Author:
 *
 */
#ifndef __NFC_SEC_HAL_SELECT_COMMON__
#define __NFC_SEC_HAL_SELECT_COMMON__

#include <cutils/properties.h>
#include <errno.h>
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "hal.h"
#include "osi.h"
#include "util.h"

typedef unsigned int tIMAGE_TYPE;

typedef struct {
  tIMAGE_TYPE type;
  const char *code;
  uint8_t *binary;
  unsigned int binary_length;
  uint8_t option;
} tIMAGE;

#define VERSION_MAX 5
typedef struct {
  int length;
  uint8_t version[VERSION_MAX];
} tVERSION;

#endif
