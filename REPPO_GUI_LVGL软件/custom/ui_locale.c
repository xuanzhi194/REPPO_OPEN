/**
 * @file ui_locale.c
 * @brief GUI Guider 模拟器桩。预览保持原来的英文字体，不链入固件汉字库。
 */
#include "ui_locale.h"
#include "gui_guider.h"

static bool s_zh;

void ui_locale_init(void)
{
}

bool ui_lang_is_zh(void)
{
    return s_zh;
}

void ui_lang_toggle(void)
{
    s_zh = !s_zh;
}

const char *ui_tr(const char *en, const char *zh)
{
    if (s_zh && zh != NULL) {
        return zh;
    }
    return en != NULL ? en : "";
}

const char *ui_weekday(int wday)
{
    static const char *const en[7] = {
        "Sunday", "Monday", "Tuesday", "Wednesday",
        "Thursday", "Friday", "Saturday",
    };
    static const char *const zh[7] = {
        "星期日", "星期一", "星期二", "星期三",
        "星期四", "星期五", "星期六",
    };
    if (wday < 0 || wday > 6) {
        wday = 0;
    }
    return s_zh ? zh[wday] : en[wday];
}

const char *ui_answer(unsigned index, const char *en_fallback)
{
    (void)index;
    return en_fallback;
}

const lv_font_t *ui_font_12(void)
{
    return &lv_font_SourceHanSansSC_Medium_12;
}

const lv_font_t *ui_font_14(void)
{
    return &lv_font_SourceHanSansSC_Medium_14;
}

const lv_font_t *ui_font_16(void)
{
    return &lv_font_SourceHanSansSC_Medium_16;
}

const lv_font_t *ui_font_chrome(void)
{
    return &lv_font_SourceHanSansSC_Medium_14;
}

void ui_font_set_chrome(lv_obj_t *obj)
{
    (void)obj;
}

void ui_font_bind(lv_obj_t *root)
{
    (void)root;
}
