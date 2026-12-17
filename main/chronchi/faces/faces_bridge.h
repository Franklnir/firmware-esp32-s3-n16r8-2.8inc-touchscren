#pragma once

#include <stdbool.h>
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t* MountOfficialWatchface(int face_idx, lv_obj_t* container);
void UnmountOfficialWatchface(int face_idx);
void UpdateOfficialWatchface(int face_idx, lv_obj_t* container, int second, int minute, int hour,
                             bool mode24, bool am, int day, int month, int year, int weekday,
                             int temp, int icon, int battery, bool connection, int steps,
                             int distance, int kcal, int bpm, int oxygen);
const lv_image_dsc_t* GetOfficialWatchfacePreview(int face_idx);
const char* GetOfficialWatchfaceName(int face_idx);

#ifdef __cplusplus
}
#endif
