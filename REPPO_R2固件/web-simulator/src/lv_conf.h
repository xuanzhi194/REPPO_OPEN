/* Keep the board's pixel format and widget configuration, override host services. */
#include "../../components/lvgl/src/lv_conf.h"
#undef LV_MEM_CUSTOM
#define LV_MEM_CUSTOM 1
#undef LV_USE_LOG
#define LV_USE_LOG 1
#undef LV_LOG_LEVEL
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#undef LV_LOG_PRINTF
#define LV_LOG_PRINTF 0
#undef LV_USE_ASSERT_OBJ
#define LV_USE_ASSERT_OBJ 1
#undef LV_ASSERT_HANDLER
#define LV_ASSERT_HANDLER abort();
#define LV_USE_GUIDER_SIMULATOR 1
#define LV_USE_FREEMASTER 0
