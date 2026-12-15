/* Page navigation for ai-usage-dashboard.
 *
 * Pages are an index, not a special case per screen, so a third page
 * (or a fourth) is one new entry in `page_names` and one new branch in
 * render_page() in dashboard.c. Nothing else changes.
 *
 * Navigation, in order of preference:
 *   1. Swipe left / right on the screen (LVGL gesture).
 *   2. Tap a page dot at the bottom.
 *   3. Tap the left / right edge of the screen (fallback if the
 *      gesture does not fire on this indev).
 * Wrap-around: last page -> first page, first page -> last page.
 *
 * Include AFTER view.h / view_server.h. `render_page()` is implemented
 * in dashboard.c: it does lv_obj_clean(screen), draws the current
 * page, then calls page_dots().
 */
enum { PAGE_USAGE = 0, PAGE_SERVER = 1, PAGE_RESERVED = 2, PAGE_COUNT = 3 };
static const char *page_names[PAGE_COUNT] = {
    "AI usage", "Home server", "Page 3",
};
static int current_page;

void render_page(void); /* dashboard.c */

static void page_set(int page)
{
    current_page = ((page % PAGE_COUNT) + PAGE_COUNT) % PAGE_COUNT;
    render_page();
}

static void page_next(void) { page_set(current_page + 1); }
static void page_prev(void) { page_set(current_page - 1); }

static void page_dot_cb(lv_event_t *e)
{
    page_set((int)(intptr_t)lv_event_get_user_data(e));
}

static void page_dots(void)
{
    int i;
    char name[24];
    for (i = 0; i < PAGE_COUNT; i++) {
        lv_obj_t *dot = lv_obj_create(screen);
        lv_obj_remove_style_all(dot);
        lv_obj_set_pos(dot, 216 + i * 24, 768);
        lv_obj_set_size(dot, 12, 12);
        lv_obj_set_style_radius(dot, 6, 0);
        lv_obj_set_style_bg_color(dot,
            lv_color_hex(i == current_page ? 0xf0f5fb : 0x3a4a63), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(dot, page_dot_cb, LV_EVENT_CLICKED,
                            (void *)(intptr_t)i);
    }
    snprintf(name, sizeof(name), "%s", page_names[current_page]);
    lv_obj_t *t = label(screen, 0, 742, F(14), MUTED, name);
    lv_obj_set_width(t, 480);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
}

static void page_gesture_cb(lv_event_t *e)
{
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_event_get_indev(e));
    if (dir == LV_DIR_LEFT) page_next();
    else if (dir == LV_DIR_RIGHT) page_prev();
}

static void page_tap_cb(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_get_point(lv_event_get_indev(e), &p);
    if (p.x < 80) page_prev();
    else if (p.x > 400) page_next();
}

static void page_init(void)
{
    lv_obj_add_event_cb(screen, page_gesture_cb, LV_EVENT_GESTURE, NULL);
    lv_obj_add_event_cb(screen, page_tap_cb, LV_EVENT_CLICKED, NULL);
}
