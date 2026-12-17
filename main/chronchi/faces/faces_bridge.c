#include "faces_bridge.h"

#include "174/174.h"
#include "75_2/75_2.h"
#include "1167/1167.h"
#include "2151/2151.h"

void onFaceEvent(lv_event_t* e) {
    (void)e;
}

static void DummyFaceRegisterCb(const char* name, const lv_image_dsc_t* preview, lv_obj_t** face,
                                lv_obj_t** sec_hand) {
    (void)name;
    (void)preview;
    (void)face;
    (void)sec_hand;
}

static void ReparentScreenToContainer(lv_obj_t** screen_ptr, lv_obj_t* container) {
    if (!screen_ptr || !*screen_ptr || !container) {
        return;
    }
    lv_obj_t* src = *screen_ptr;
    while (lv_obj_get_child_count(src) > 0) {
        lv_obj_t* child = lv_obj_get_child(src, 0);
        lv_obj_set_parent(child, container);
    }
    lv_obj_delete(src);
    *screen_ptr = container;
}

lv_obj_t* MountOfficialWatchface(int face_idx, lv_obj_t* container) {
    if (!container) {
        return NULL;
    }
    switch (face_idx) {
        case 1:
            init_face_75_2(DummyFaceRegisterCb);
            ReparentScreenToContainer(&face_75_2, container);
            break;
        case 2:
            init_face_1167(DummyFaceRegisterCb);
            ReparentScreenToContainer(&face_1167, container);
            break;
        case 3:
            init_face_2151(DummyFaceRegisterCb);
            ReparentScreenToContainer(&face_2151, container);
            break;
        case 0:
        default:
            init_face_174(DummyFaceRegisterCb);
            ReparentScreenToContainer(&face_174, container);
            break;
    }
    return container;
}

void UnmountOfficialWatchface(int face_idx) {
    switch (face_idx) {
        case 1: face_75_2 = NULL; break;
        case 2: face_1167 = NULL; break;
        case 3: face_2151 = NULL; break;
        case 0:
        default: face_174 = NULL; break;
    }
}

void UpdateOfficialWatchface(int face_idx, lv_obj_t* container, int second, int minute, int hour,
                             bool mode24, bool am, int day, int month, int year, int weekday,
                             int temp, int icon, int battery, bool connection, int steps,
                             int distance, int kcal, int bpm, int oxygen) {
    if (!container) {
        return;
    }
    if (temp < 0) temp = 0;
    if (icon < 0) icon = 0;
    if (battery < 0) battery = 0;
    if (steps < 0) steps = 0;
    if (distance < 0) distance = 0;
    if (kcal < 0) kcal = 0;
    if (bpm < 0) bpm = 0;
    if (oxygen < 0) oxygen = 0;
    switch (face_idx) {
        case 1:
            update_check_75_2(container, second, minute, hour, mode24, am, day, month, year,
                              weekday, temp, icon, battery, connection, steps, distance, kcal, bpm,
                              oxygen);
            break;
        case 2:
            update_check_1167(container, second, minute, hour, mode24, am, day, month, year,
                              weekday, temp, icon, battery, connection, steps, distance, kcal, bpm,
                              oxygen);
            break;
        case 3:
            update_check_2151(container, second, minute, hour, mode24, am, day, month, year,
                              weekday, temp, icon, battery, connection, steps, distance, kcal, bpm,
                              oxygen);
            break;
        case 0:
        default:
            update_check_174(container, second, minute, hour, mode24, am, day, month, year,
                             weekday, temp, icon, battery, connection, steps, distance, kcal, bpm,
                             oxygen);
            break;
    }
}

const lv_image_dsc_t* GetOfficialWatchfacePreview(int face_idx) {
    switch (face_idx) {
        case 1: return &face_75_2_dial_img_preview_0;
        case 2: return &face_1167_dial_img_preview_0;
        case 3: return &face_2151_dial_img_preview_0;
        case 0:
        default: return &face_174_dial_img_preview_0;
    }
}

const char* GetOfficialWatchfaceName(int face_idx) {
    switch (face_idx) {
        case 1: return "ANALOG 75_2";
        case 2: return "FACE 1167";
        case 3: return "FACE 2151";
        case 0:
        default: return "FACE 174";
    }
}
