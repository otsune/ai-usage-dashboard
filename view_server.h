/* Home server page for ai-usage-dashboard.
 *
 * Include AFTER view.h. Reuses view.h's helpers (label, rect, str, utc),
 * colours, `screen` and `now`. Nothing here duplicates them.
 *
 * Data: home/server/gmktec/status (schema.json). Missing values are null
 * in JSON and render as "--". Server is STALE when now - ts > 15 s
 * (publisher sends every 5 s), matching the server-monitor design.
 */
static void srv_bar(int x, int y, int width, double pct, int color)
{
    rect(screen, x, y, width, 6, 0x28374a);
    if (pct >= 0 && pct <= 100)
        rect(screen, x, y, (int)(width * pct / 100 + 0.5), 6,
             pct >= 95 ? RED : pct >= 85 ? AMBER : color);
}

static void srv_card(int x, int y, const char *name, double pct,
                     const char *sub, int color)
{
    char value[20] = "--";
    if (pct >= 0 && pct <= 100) snprintf(value, sizeof(value), "%.0f%%", pct);
    label(screen, x, y, F(14), MUTED, name);
    label(screen, x, y + 16, F(28), pct >= 95 ? RED : pct >= 85 ? AMBER : WHITE, value);
    srv_bar(x, y + 52, 200, pct, color);
    if (sub) label(screen, x, y + 64, F(14), MUTED, sub);
}

static void srv_line(int y, const char *left, const char *right, bool ok)
{
    label(screen, 22, y, F(16), WHITE, left);
    lv_obj_t *r = label(screen, 22, y, F(16), ok ? GREEN : RED, right);
    lv_obj_set_width(r, 436);
    lv_obj_set_style_text_align(r, LV_TEXT_ALIGN_RIGHT, 0);
}

static void draw_server(cJSON *data)
{
    char text[96];
    double cpu = cJSON_GetNumberValue(get(data, "cpu_pct"));
    double mem = cJSON_GetNumberValue(get(data, "mem_pct"));
    double disk = cJSON_GetNumberValue(get(data, "disk_pct"));
    double temp = cJSON_GetNumberValue(get(data, "temp_c"));
    time_t ts = (time_t)cJSON_GetNumberValue(get(data, "ts"));
    bool stale = !data || !ts || now - ts > 15;
    cJSON *docker = get(data, "docker");
    cJSON *router = get(data, "router");
    cJSON *openwrt = get(data, "openwrt");

    label(screen, 20, 14, F(36), WHITE, "Home server");
    label(screen, 22, 54, F(14), MUTED, "GMKTEC   /   5S UPDATE");
    lv_obj_t *st = label(screen, 240, 27, F(16), stale ? AMBER : GREEN,
                         data ? (stale ? "STALE" : "LIVE") : "SYNCING");
    lv_obj_set_width(st, 218);
    lv_obj_set_style_text_align(st, LV_TEXT_ALIGN_RIGHT, 0);

    snprintf(text, sizeof(text), "uptime %dd %dh",
             (int)(cJSON_GetNumberValue(get(data, "uptime_s")) / 86400),
             (int)(cJSON_GetNumberValue(get(data, "uptime_s")) / 3600) % 24);
    srv_card(22, 86, "CPU", cpu, text, 0x5bdfbf);
    snprintf(text, sizeof(text), "%.1f / %.1f GB",
             cJSON_GetNumberValue(get(data, "mem_used_gb")),
             cJSON_GetNumberValue(get(data, "mem_total_gb")));
    srv_card(258, 86, "MEMORY", mem, text, 0x94adff);
    snprintf(text, sizeof(text), "%.0f / %.0f GB",
             cJSON_GetNumberValue(get(data, "disk_used_gb")),
             cJSON_GetNumberValue(get(data, "disk_total_gb")));
    srv_card(22, 196, "DISK /", disk, text, 0xe2acff);
    if (cJSON_IsNull(get(data, "temp_c")))
        srv_card(258, 196, "TEMP", -1, "no sensor", 0xffcf72);
    else {
        snprintf(text, sizeof(text), "%.0f C  warn 75 / crit 85", temp);
        srv_card(258, 196, "TEMP", temp, text, 0xffcf72);
    }

    int y = 320;
    label(screen, 22, y, F(14), MUTED, "SERVICES");
    y += 26;
    cJSON *services = get(data, "services");
    cJSON *s;
    int n = 0;
    cJSON_ArrayForEach(s, services) {
        if (n >= 4) break;
        snprintf(text, sizeof(text), "%s", str(s, "name"));
        srv_line(y, text, cJSON_IsTrue(get(s, "ok")) ? "OK" : "DOWN",
                 cJSON_IsTrue(get(s, "ok")));
        y += 28;
        n++;
    }
    if (!n) label(screen, 22, y, F(16), MUTED, "No reading"), y += 28;

    y += 8;
    label(screen, 22, y, F(14), MUTED, "NETWORK");
    y += 26;
    snprintf(text, sizeof(text), "LAN %.0f / %.0f kbps",
             cJSON_GetNumberValue(get(data, "net_rx_kbps")),
             cJSON_GetNumberValue(get(data, "net_tx_kbps")));
    srv_line(y, "GMKtec", text, true);
    y += 28;
    snprintf(text, sizeof(text), "%d / %d running",
             (int)cJSON_GetNumberValue(get(docker, "running")),
             (int)cJSON_GetNumberValue(get(docker, "total")));
    srv_line(y, "Docker", text,
             cJSON_GetNumberValue(get(docker, "running")) ==
             cJSON_GetNumberValue(get(docker, "total")));
    y += 28;
    snprintf(text, sizeof(text), "%s",
             str(router, "model")[0] ? str(router, "model") : "ELECOM");
    srv_line(y, "Router 192.168.2.1", text,
             cJSON_IsTrue(get(router, "reachable")));
    y += 28;
    if (openwrt && !cJSON_IsNull(openwrt)) {
        snprintf(text, sizeof(text), "%s", str(openwrt, "model"));
        srv_line(y, "OpenWrt 192.168.2.2", text,
                 cJSON_IsTrue(get(openwrt, "reachable")));
    } else {
        srv_line(y, "OpenWrt 192.168.2.2", "--", false);
    }
    y += 36;

    /* Ubuntu self-diagnostics. `warnings` is derived by the publisher
     * (crit first, max 4), so the board only renders level + text. */
    label(screen, 22, y, F(14), MUTED, "UBUNTU");
    y += 26;
    cJSON *warnings = get(data, "warnings");
    int w = 0;
    cJSON *warn;
    cJSON_ArrayForEach(warn, warnings) {
        if (w >= 3) break;
        const char *level = str(warn, "level");
        int color = !strcmp(level, "crit") ? RED :
                    !strcmp(level, "warn") ? AMBER : GREEN;
        snprintf(text, sizeof(text), "%s", str(warn, "text"));
        lv_obj_t *dot = label(screen, 22, y + 2, F(16), color, "!");
        (void)dot;
        label(screen, 44, y, F(16), WHITE, text);
        y += 26;
        w++;
    }
    if (!w) label(screen, 22, y, F(16), GREEN, "No warnings");
}

/* Page 3 placeholder. Replace draw_reserved() with the real page when
 * the third page is built; pages.h needs no change. */
static void draw_reserved(void)
{
    label(screen, 20, 14, F(36), WHITE, "Page 3");
    label(screen, 22, 54, F(14), MUTED, "RESERVED FOR A FUTURE PAGE");
    label(screen, 22, 200, F(20), MUTED, "Coming soon.");
    label(screen, 22, 240, F(16), MUTED,
           "Swipe left or tap the dots to go back.");
}
