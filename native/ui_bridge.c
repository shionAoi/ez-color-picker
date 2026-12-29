#include "ui_bridge.h"

#include <cairo.h>
#include <dlfcn.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gdk/gdk.h>
#include <gdk/gdkkeysyms.h>
#include <gdk/gdkx.h>
#include <gio/gio.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint32_t EZCP_DEFAULT_COLOR = 0x1E90FFu;

static const char *EZCP_FORMAT_LABELS[EZCP_FMT_COUNT] = {
    "HEX", "RGB", "HSL", "HSV", "CMYK", "Float"
};

static const char *EZCP_APP_CSS =
    "window.ezcp-window { background-color: #1C1E26; color: #ECEFF4; }\n"
    ".ezcp-root { background-color: #1C1E26; color: #ECEFF4; }\n"
    ".ezcp-toolbar { background-color: #232632; border-bottom: 1px solid #303446; padding: 10px 14px; }\n"
    ".ezcp-btn-primary { background-image: none; background-color: #3B82F6; color: #FFFFFF; "
    "  border: 1px solid #2563EB; border-radius: 7px; padding: 6px 12px; font-weight: 600; }\n"
    ".ezcp-btn-primary:hover { background-color: #2563EB; }\n"
    ".ezcp-btn-secondary { background-image: none; background-color: #2E3244; color: #E5E9F0; "
    "  border: 1px solid #3E445A; border-radius: 7px; padding: 6px 11px; font-weight: 500; }\n"
    ".ezcp-btn-secondary:hover { background-color: #3B4056; }\n"
    ".ezcp-btn-toggle:checked { background-color: #1D4ED8; border-color: #3B82F6; color: #FFFFFF; }\n"
    ".ezcp-bar-window { background-color: #181A22; color: #ECEFF4; }\n"
    ".ezcp-bar-inner { background-color: #232632; border: 1px solid #3E445A; border-radius: 12px; "
    "  padding: 6px 8px; }\n"
    ".ezcp-bar-status { font-size: 11px; color: #CBD5E1; font-weight: 500; }\n"
    ".ezcp-bar-dot { border: 1px solid #64748B; border-radius: 6px; }\n"
    ".ezcp-bar-close { background-image: none; background-color: transparent; color: #9BA3BF; "
    "  border: none; border-radius: 6px; padding: 2px 7px; font-weight: 700; }\n"
    ".ezcp-bar-close:hover { background-color: #EF4444; color: #FFFFFF; }\n"
    ".ezcp-toast { background-color: #10B981; color: #062118; border-radius: 999px; "
    "  padding: 3px 10px; font-size: 11px; font-weight: 700; }\n"
    ".ezcp-card { background-color: #252836; border: 1px solid #34384A; border-radius: 10px; padding: 10px; }\n"
    ".ezcp-section-label { color: #8E95B0; font-size: 10px; font-weight: 700; letter-spacing: 0.08em; }\n"
    ".ezcp-fmt-label { color: #9BA3BF; font-size: 11px; font-weight: 700; min-width: 48px; }\n"
    ".ezcp-fmt-value { font-family: monospace; font-size: 13px; color: #F1F5F9; }\n"
    ".ezcp-copy-btn { background-image: none; background-color: #303447; color: #DCE2F0; "
    "  border: 1px solid #41475E; border-radius: 6px; padding: 3px 9px; font-size: 11px; }\n"
    ".ezcp-copy-btn:hover { background-color: #3E445C; }\n"
    ".ezcp-hex-entry { background-color: #1A1C24; color: #F8FAFC; border: 1px solid #3E445A; "
    "  border-radius: 6px; padding: 5px 8px; font-family: monospace; font-size: 13px; }\n"
    ".ezcp-hex-entry:focus { border-color: #3B82F6; }\n"
    ".ezcp-swatch { border: none; border-radius: 0px; padding: 0px; margin: 0px; "
    "  background-image: none; box-shadow: none; }\n"
    ".ezcp-swatch-frame { border-radius: 10px; border: 1px solid #34384A; }\n"
    ".ezcp-history-chip { border: 1px solid #41475E; border-radius: 6px; padding: 0px; "
    "  min-width: 24px; min-height: 24px; background-image: none; box-shadow: none; }\n"
    ".ezcp-history-chip:hover { border-color: #FFFFFF; }\n"
    ".ezcp-slider-label { font-family: monospace; font-size: 12px; font-weight: 700; min-width: 16px; }\n"
    ".ezcp-slider-val { font-family: monospace; font-size: 12px; color: #CBD5E1; min-width: 28px; }\n"
    "scale trough { background-color: #171921; border-radius: 4px; min-height: 6px; }\n"
    "scale.ezcp-r highlight { background-color: #EF4444; border-radius: 4px; }\n"
    "scale.ezcp-g highlight { background-color: #22C55E; border-radius: 4px; }\n"
    "scale.ezcp-b highlight { background-color: #3B82F6; border-radius: 4px; }\n"
    "scale slider { background-color: #F8FAFC; border: 1px solid #334155; border-radius: 999px; "
    "  min-width: 14px; min-height: 14px; }\n";

static uint32_t rgb_from_doubles(double r, double g, double b) {
    if (r < 0.0) r = 0.0;
    if (r > 1.0) r = 1.0;
    if (g < 0.0) g = 0.0;
    if (g > 1.0) g = 1.0;
    if (b < 0.0) b = 0.0;
    if (b > 1.0) b = 1.0;
    uint32_t ri = (uint32_t)llround(r * 255.0);
    uint32_t gi = (uint32_t)llround(g * 255.0);
    uint32_t bi = (uint32_t)llround(b * 255.0);
    return (ri << 16) | (gi << 8) | bi;
}

static void rgb_hex_css(uint32_t packed, char *buf, size_t len) {
    snprintf(buf, len, "#%06X", packed & 0xFFFFFFu);
}

static void format_via_blood(uint32_t packed, uint32_t fmt_id, char *buf, size_t len) {
    if (len == 0) return;
    buf[0] = '\0';
    uint32_t written = ezcp_format_color(packed & 0xFFFFFFu, fmt_id, (uint8_t *)buf, len);
    if (written >= len) {
        buf[len - 1] = '\0';
    } else {
        buf[written] = '\0';
    }
}

static gboolean is_wayland_session(void) {
    const char *session = g_getenv("XDG_SESSION_TYPE");
    if (session && strcmp(session, "wayland") == 0) {
        return TRUE;
    }
    const char *wayland_display = g_getenv("WAYLAND_DISPLAY");
    return (wayland_display && wayland_display[0] != '\0');
}

/* -------------------------------------------------------------------------- */
/* XDG Desktop Portal (Wayland-native PickColor and Screenshot)               */
/* -------------------------------------------------------------------------- */

typedef struct {
    GMainLoop *loop;
    gboolean got_response;
    uint32_t response_code;
    GVariant *results;
} PortalWait;

static void on_portal_response(
    GDBusConnection *conn,
    const gchar *sender_name,
    const gchar *object_path,
    const gchar *interface_name,
    const gchar *signal_name,
    GVariant *parameters,
    gpointer user_data
) {
    (void)conn;
    (void)sender_name;
    (void)object_path;
    (void)interface_name;
    (void)signal_name;

    PortalWait *pw = (PortalWait *)user_data;
    if (pw->got_response) return;

    guint32 code = 2;
    GVariant *res = NULL;
    g_variant_get(parameters, "(u@a{sv})", &code, &res);
    pw->response_code = code;
    pw->results = res;
    pw->got_response = TRUE;
    if (pw->loop && g_main_loop_is_running(pw->loop)) {
        g_main_loop_quit(pw->loop);
    }
}

static gboolean on_portal_timeout(gpointer user_data) {
    PortalWait *pw = (PortalWait *)user_data;
    if (pw->loop && g_main_loop_is_running(pw->loop)) {
        g_main_loop_quit(pw->loop);
    }
    return G_SOURCE_REMOVE;
}

static char *sanitize_bus_name(const char *unique_name) {
    if (!unique_name) return g_strdup("unknown");
    const char *p = (unique_name[0] == ':') ? unique_name + 1 : unique_name;
    char *out = g_strdup(p);
    for (char *c = out; *c != '\0'; c++) {
        if (*c == '.') *c = '_';
    }
    return out;
}

static uint32_t portal_token_counter(void) {
    static uint32_t counter = 0;
    counter += 1;
    return counter;
}

static int portal_call_screenshot_iface(
    const char *method_name,
    GVariant *options,
    guint timeout_ms,
    uint32_t *out_code,
    GVariant **out_results
) {
    GError *err = NULL;
    GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &err);
    if (!bus) {
        if (err) g_error_free(err);
        return -1;
    }

    const char *unique_name = g_dbus_connection_get_unique_name(bus);
    char *sender = sanitize_bus_name(unique_name);
    char *token = g_strdup_printf("ezcp_%u_%u", (unsigned)getpid(), portal_token_counter());
    char *expected_path = g_strdup_printf("/org/freedesktop/portal/desktop/request/%s/%s", sender, token);

    GVariantBuilder opt_builder;
    g_variant_builder_init(&opt_builder, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&opt_builder, "{sv}", "handle_token", g_variant_new_string(token));
    if (options) {
        GVariantIter iter;
        const gchar *key = NULL;
        GVariant *val = NULL;
        g_variant_iter_init(&iter, options);
        while (g_variant_iter_next(&iter, "{&sv}", &key, &val)) {
            if (strcmp(key, "handle_token") != 0) {
                g_variant_builder_add(&opt_builder, "{sv}", key, val);
            }
            g_variant_unref(val);
        }
        g_variant_unref(options);
    }

    PortalWait pw = {0};
    pw.loop = g_main_loop_new(NULL, FALSE);
    pw.response_code = 2;

    guint sub_id = g_dbus_connection_signal_subscribe(
        bus,
        "org.freedesktop.portal.Desktop",
        "org.freedesktop.portal.Request",
        "Response",
        expected_path,
        NULL,
        G_DBUS_SIGNAL_FLAGS_NO_MATCH_RULE,
        on_portal_response,
        &pw,
        NULL
    );

    GVariant *reply = g_dbus_connection_call_sync(
        bus,
        "org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.Screenshot",
        method_name,
        g_variant_new("(sa{sv})", "", &opt_builder),
        G_VARIANT_TYPE("(o)"),
        G_DBUS_CALL_FLAGS_NONE,
        10000,
        NULL,
        &err
    );

    guint timeout_id = 0;
    int rc = -1;
    if (reply) {
        g_variant_unref(reply);
        timeout_id = g_timeout_add(timeout_ms, on_portal_timeout, &pw);
        g_main_loop_run(pw.loop);
        if (timeout_id != 0) {
            g_source_remove(timeout_id);
        }
        if (pw.got_response) {
            *out_code = pw.response_code;
            *out_results = pw.results;
            pw.results = NULL;
            rc = 0;
        }
    } else if (err) {
        g_error_free(err);
    }

    g_dbus_connection_signal_unsubscribe(bus, sub_id);
    if (pw.results) g_variant_unref(pw.results);
    g_main_loop_unref(pw.loop);
    g_free(expected_path);
    g_free(token);
    g_free(sender);
    g_object_unref(bus);
    return rc;
}

static int portal_pick_color(uint32_t *out_rgb) {
    uint32_t code = 2;
    GVariant *results = NULL;
    if (portal_call_screenshot_iface("PickColor", NULL, 120000, &code, &results) != 0) {
        return -1; // Portal unavailable
    }

    int rc = 1; // Cancelled
    if (code == 0 && results) {
        GVariant *color_var = g_variant_lookup_value(results, "color", G_VARIANT_TYPE("(ddd)"));
        if (color_var) {
            double r = 0.0, g = 0.0, b = 0.0;
            g_variant_get(color_var, "(ddd)", &r, &g, &b);
            *out_rgb = rgb_from_doubles(r, g, b);
            g_variant_unref(color_var);
            rc = 0;
        }
    }
    if (results) g_variant_unref(results);
    return rc;
}

static GdkPixbuf *capture_screen_x11(void) {
    GdkDisplay *display = gdk_display_get_default();
    if (!display || !GDK_IS_X11_DISPLAY(display)) {
        return NULL;
    }
    GdkWindow *root = gdk_get_default_root_window();
    if (!root) return NULL;
    int width = gdk_window_get_width(root);
    int height = gdk_window_get_height(root);
    if (width <= 0 || height <= 0) return NULL;
    return gdk_pixbuf_get_from_window(root, 0, 0, width, height);
}

static GdkPixbuf *capture_screen_portal(void) {
    for (int attempt = 0; attempt < 2; attempt++) {
        GVariantBuilder opts;
        g_variant_builder_init(&opts, G_VARIANT_TYPE_VARDICT);
        g_variant_builder_add(&opts, "{sv}", "interactive", g_variant_new_boolean(attempt == 1));
        GVariant *opt_var = g_variant_builder_end(&opts);

        uint32_t code = 2;
        GVariant *results = NULL;
        if (portal_call_screenshot_iface("Screenshot", opt_var, 60000, &code, &results) != 0) {
            return NULL;
        }
        if (code == 0 && results) {
            const char *uri = NULL;
            if (g_variant_lookup(results, "uri", "&s", &uri) && uri) {
                GError *err = NULL;
                char *filename = g_filename_from_uri(uri, NULL, &err);
                if (err) g_error_free(err);
                if (filename) {
                    GdkPixbuf *pix = gdk_pixbuf_new_from_file(filename, &err);
                    if (err) g_error_free(err);
                    // Only delete temporary files created under /tmp or XDG_RUNTIME_DIR.
                    const char *runtime_dir = g_get_user_runtime_dir();
                    if (g_str_has_prefix(filename, "/tmp/") ||
                        (runtime_dir && g_str_has_prefix(filename, runtime_dir))) {
                        g_unlink(filename);
                    }
                    g_free(filename);
                    g_variant_unref(results);
                    if (pix) return pix;
                }
            }
            g_variant_unref(results);
            break;
        }
        if (results) g_variant_unref(results);
        if (attempt == 0 && code == 1) {
            continue;
        }
        break;
    }
    return NULL;
}

/* -------------------------------------------------------------------------- */
/* Interactive Magnifier Loupe Overlay (PowerToys-style pixel grid)           */
/* -------------------------------------------------------------------------- */

typedef struct {
    GtkWidget *window;
    GtkWidget *area;
    GdkPixbuf *shot;
    GMainLoop *loop;
    int px_width;
    int px_height;
    int n_channels;
    int rowstride;
    const guchar *pixels;
    double cursor_x;
    double cursor_y;
    int grid_radius; // 3..10 -> 7x7 .. 21x21 zoomed pixels
    gboolean confirmed;
    uint32_t picked_rgb;
} LoupeState;

static uint32_t loupe_sample_pixel(const LoupeState *ls, int x, int y) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x >= ls->px_width) x = ls->px_width - 1;
    if (y >= ls->px_height) y = ls->px_height - 1;
    const guchar *p = ls->pixels + (size_t)y * (size_t)ls->rowstride + (size_t)x * (size_t)ls->n_channels;
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
}

static void loupe_cursor_to_pixel(const LoupeState *ls, GtkWidget *widget, int *out_x, int *out_y) {
    int alloc_w = gtk_widget_get_allocated_width(widget);
    int alloc_h = gtk_widget_get_allocated_height(widget);
    if (alloc_w <= 0) alloc_w = ls->px_width;
    if (alloc_h <= 0) alloc_h = ls->px_height;
    int px = (int)(ls->cursor_x * (double)ls->px_width / (double)alloc_w);
    int py = (int)(ls->cursor_y * (double)ls->px_height / (double)alloc_h);
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px >= ls->px_width) px = ls->px_width - 1;
    if (py >= ls->px_height) py = ls->px_height - 1;
    *out_x = px;
    *out_y = py;
}

static void draw_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    double pi = 3.14159265358979323846;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -pi / 2.0, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, pi / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, pi / 2.0, pi);
    cairo_arc(cr, x + r, y + r, r, pi, 3.0 * pi / 2.0);
    cairo_close_path(cr);
}

static gboolean on_loupe_draw(GtkWidget *widget, cairo_t *cr, gpointer user_data) {
    LoupeState *ls = (LoupeState *)user_data;
    int alloc_w = gtk_widget_get_allocated_width(widget);
    int alloc_h = gtk_widget_get_allocated_height(widget);
    if (alloc_w <= 0 || alloc_h <= 0) return FALSE;

    cairo_save(cr);
    double sx = (double)alloc_w / (double)ls->px_width;
    double sy = (double)alloc_h / (double)ls->px_height;
    cairo_scale(cr, sx, sy);
    gdk_cairo_set_source_pixbuf(cr, ls->shot, 0, 0);
    cairo_paint(cr);
    cairo_restore(cr);

    int cx_px = 0, cy_px = 0;
    loupe_cursor_to_pixel(ls, widget, &cx_px, &cy_px);
    uint32_t center_rgb = loupe_sample_pixel(ls, cx_px, cy_px);

    int grid_count = ls->grid_radius * 2 + 1;
    double loupe_size = 168.0;
    double cell_size = loupe_size / (double)grid_count;
    double hud_h = 54.0;
    double margin = 22.0;

    double lx = ls->cursor_x + margin;
    double ly = ls->cursor_y + margin;
    if (lx + loupe_size + 10.0 > alloc_w) {
        lx = ls->cursor_x - loupe_size - margin;
    }
    if (ly + loupe_size + hud_h + 14.0 > alloc_h) {
        ly = ls->cursor_y - loupe_size - hud_h - margin;
    }
    if (lx < 8.0) lx = 8.0;
    if (ly < 8.0) ly = 8.0;

    // Crosshair at cursor
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.85);
    cairo_move_to(cr, ls->cursor_x - 10.0, ls->cursor_y);
    cairo_line_to(cr, ls->cursor_x + 10.0, ls->cursor_y);
    cairo_move_to(cr, ls->cursor_x, ls->cursor_y - 10.0);
    cairo_line_to(cr, ls->cursor_x, ls->cursor_y + 10.0);
    cairo_stroke(cr);

    // Shadow behind loupe card
    draw_rounded_rect(cr, lx + 3.0, ly + 4.0, loupe_size, loupe_size, 14.0);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
    cairo_fill(cr);

    // Clipped zoomed pixel grid
    cairo_save(cr);
    draw_rounded_rect(cr, lx, ly, loupe_size, loupe_size, 14.0);
    cairo_clip(cr);

    for (int gy = -ls->grid_radius; gy <= ls->grid_radius; gy++) {
        for (int gx = -ls->grid_radius; gx <= ls->grid_radius; gx++) {
            uint32_t rgb = loupe_sample_pixel(ls, cx_px + gx, cy_px + gy);
            double r = (double)((rgb >> 16) & 0xFFu) / 255.0;
            double g = (double)((rgb >> 8) & 0xFFu) / 255.0;
            double b = (double)(rgb & 0xFFu) / 255.0;
            double dx = lx + (double)(gx + ls->grid_radius) * cell_size;
            double dy = ly + (double)(gy + ls->grid_radius) * cell_size;
            cairo_set_source_rgb(cr, r, g, b);
            cairo_rectangle(cr, dx, dy, cell_size + 0.5, cell_size + 0.5);
            cairo_fill(cr);
        }
    }

    // Subtle gridlines
    cairo_set_line_width(cr, 0.6);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.25);
    for (int i = 1; i < grid_count; i++) {
        double p = (double)i * cell_size;
        cairo_move_to(cr, lx + p, ly);
        cairo_line_to(cr, lx + p, ly + loupe_size);
        cairo_move_to(cr, lx, ly + p);
        cairo_line_to(cr, lx + loupe_size, ly + p);
    }
    cairo_stroke(cr);

    // Contrasting center pixel reticle
    double rx = lx + (double)ls->grid_radius * cell_size;
    double ry = ly + (double)ls->grid_radius * cell_size;
    int light = ezcp_is_light(center_rgb);
    cairo_set_line_width(cr, 2.0);
    if (light) {
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.92);
    } else {
        cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.95);
    }
    cairo_rectangle(cr, rx + 1.0, ry + 1.0, cell_size - 2.0, cell_size - 2.0);
    cairo_stroke(cr);
    cairo_restore(cr);

    // Outer border around loupe card
    draw_rounded_rect(cr, lx, ly, loupe_size, loupe_size, 14.0);
    cairo_set_line_width(cr, 2.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.85);
    cairo_stroke(cr);

    // Dark HUD pill below loupe showing live HEX + RGB formatted by Blood
    double hy = ly + loupe_size + 8.0;
    draw_rounded_rect(cr, lx, hy, loupe_size, hud_h, 10.0);
    cairo_set_source_rgba(cr, 0.11, 0.12, 0.16, 0.94);
    cairo_fill_preserve(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 0.30, 0.34, 0.46, 0.9);
    cairo_stroke(cr);

    // Color dot
    double cr_r = (double)((center_rgb >> 16) & 0xFFu) / 255.0;
    double cr_g = (double)((center_rgb >> 8) & 0xFFu) / 255.0;
    double cr_b = (double)(center_rgb & 0xFFu) / 255.0;
    draw_rounded_rect(cr, lx + 10.0, hy + 13.0, 26.0, 26.0, 6.0);
    cairo_set_source_rgb(cr, cr_r, cr_g, cr_b);
    cairo_fill_preserve(cr);
    cairo_set_line_width(cr, 1.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.5);
    cairo_stroke(cr);

    char hex_buf[32];
    char rgb_buf[48];
    format_via_blood(center_rgb, EZCP_FMT_HEX, hex_buf, sizeof(hex_buf));
    format_via_blood(center_rgb, EZCP_FMT_RGB, rgb_buf, sizeof(rgb_buf));

    cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 13.0);
    cairo_set_source_rgb(cr, 0.96, 0.97, 0.99);
    cairo_move_to(cr, lx + 44.0, hy + 23.0);
    cairo_show_text(cr, hex_buf);

    cairo_select_font_face(cr, "monospace", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.0);
    cairo_set_source_rgb(cr, 0.68, 0.72, 0.84);
    cairo_move_to(cr, lx + 44.0, hy + 40.0);
    cairo_show_text(cr, rgb_buf);

    return FALSE;
}

static void loupe_finish(LoupeState *ls, gboolean confirmed) {
    if (confirmed) {
        int px = 0, py = 0;
        loupe_cursor_to_pixel(ls, ls->area, &px, &py);
        ls->picked_rgb = loupe_sample_pixel(ls, px, py);
        ls->confirmed = TRUE;
    } else {
        ls->confirmed = FALSE;
    }
    if (ls->loop && g_main_loop_is_running(ls->loop)) {
        g_main_loop_quit(ls->loop);
    }
}

static gboolean on_loupe_motion(GtkWidget *widget, GdkEventMotion *ev, gpointer user_data) {
    LoupeState *ls = (LoupeState *)user_data;
    ls->cursor_x = ev->x;
    ls->cursor_y = ev->y;
    gtk_widget_queue_draw(widget);
    return TRUE;
}

static gboolean on_loupe_button(GtkWidget *widget, GdkEventButton *ev, gpointer user_data) {
    (void)widget;
    LoupeState *ls = (LoupeState *)user_data;
    ls->cursor_x = ev->x;
    ls->cursor_y = ev->y;
    if (ev->button == GDK_BUTTON_PRIMARY) {
        loupe_finish(ls, TRUE);
        return TRUE;
    }
    if (ev->button == GDK_BUTTON_SECONDARY) {
        loupe_finish(ls, FALSE);
        return TRUE;
    }
    return FALSE;
}

static gboolean on_loupe_scroll(GtkWidget *widget, GdkEventScroll *ev, gpointer user_data) {
    LoupeState *ls = (LoupeState *)user_data;
    if (ev->direction == GDK_SCROLL_UP) {
        if (ls->grid_radius > 3) ls->grid_radius -= 1;
    } else if (ev->direction == GDK_SCROLL_DOWN) {
        if (ls->grid_radius < 10) ls->grid_radius += 1;
    } else if (ev->direction == GDK_SCROLL_SMOOTH) {
        if (ev->delta_y < 0 && ls->grid_radius > 3) ls->grid_radius -= 1;
        if (ev->delta_y > 0 && ls->grid_radius < 10) ls->grid_radius += 1;
    }
    gtk_widget_queue_draw(widget);
    return TRUE;
}

static gboolean on_loupe_key(GtkWidget *widget, GdkEventKey *ev, gpointer user_data) {
    LoupeState *ls = (LoupeState *)user_data;
    switch (ev->keyval) {
        case GDK_KEY_Escape:
            loupe_finish(ls, FALSE);
            return TRUE;
        case GDK_KEY_Return:
        case GDK_KEY_KP_Enter:
        case GDK_KEY_space:
            loupe_finish(ls, TRUE);
            return TRUE;
        case GDK_KEY_Left:
            ls->cursor_x -= 1.0;
            gtk_widget_queue_draw(widget);
            return TRUE;
        case GDK_KEY_Right:
            ls->cursor_x += 1.0;
            gtk_widget_queue_draw(widget);
            return TRUE;
        case GDK_KEY_Up:
            ls->cursor_y -= 1.0;
            gtk_widget_queue_draw(widget);
            return TRUE;
        case GDK_KEY_Down:
            ls->cursor_y += 1.0;
            gtk_widget_queue_draw(widget);
            return TRUE;
        default:
            return FALSE;
    }
}

static gboolean on_loupe_delete(GtkWidget *widget, GdkEvent *ev, gpointer user_data) {
    (void)widget;
    (void)ev;
    LoupeState *ls = (LoupeState *)user_data;
    loupe_finish(ls, FALSE);
    return TRUE;
}

static int loupe_pick_color(uint32_t *out_rgb) {
    GdkPixbuf *shot = NULL;
    if (!is_wayland_session()) {
        shot = capture_screen_x11();
    }
    if (!shot) {
        shot = capture_screen_portal();
    }
    if (!shot) {
        return -1;
    }

    LoupeState ls = {0};
    ls.shot = shot;
    ls.px_width = gdk_pixbuf_get_width(shot);
    ls.px_height = gdk_pixbuf_get_height(shot);
    ls.n_channels = gdk_pixbuf_get_n_channels(shot);
    ls.rowstride = gdk_pixbuf_get_rowstride(shot);
    ls.pixels = gdk_pixbuf_get_pixels(shot);
    ls.cursor_x = (double)ls.px_width / 2.0;
    ls.cursor_y = (double)ls.px_height / 2.0;
    ls.grid_radius = 5; // 11x11 pixel grid by default
    ls.loop = g_main_loop_new(NULL, FALSE);

    ls.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(ls.window), "EZ Color Picker Loupe");
    gtk_window_set_decorated(GTK_WINDOW(ls.window), FALSE);
    gtk_window_set_keep_above(GTK_WINDOW(ls.window), TRUE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(ls.window), TRUE);
    gtk_window_fullscreen(GTK_WINDOW(ls.window));
    gtk_widget_set_app_paintable(ls.window, TRUE);

    ls.area = gtk_drawing_area_new();
    gtk_widget_set_can_focus(ls.area, TRUE);
    gtk_widget_add_events(
        ls.area,
        GDK_POINTER_MOTION_MASK | GDK_BUTTON_PRESS_MASK | GDK_SCROLL_MASK |
            GDK_SMOOTH_SCROLL_MASK | GDK_KEY_PRESS_MASK
    );
    gtk_container_add(GTK_CONTAINER(ls.window), ls.area);

    g_signal_connect(ls.area, "draw", G_CALLBACK(on_loupe_draw), &ls);
    g_signal_connect(ls.area, "motion-notify-event", G_CALLBACK(on_loupe_motion), &ls);
    g_signal_connect(ls.area, "button-press-event", G_CALLBACK(on_loupe_button), &ls);
    g_signal_connect(ls.area, "scroll-event", G_CALLBACK(on_loupe_scroll), &ls);
    g_signal_connect(ls.window, "key-press-event", G_CALLBACK(on_loupe_key), &ls);
    g_signal_connect(ls.window, "delete-event", G_CALLBACK(on_loupe_delete), &ls);

    gtk_widget_show_all(ls.window);
    GdkWindow *gdk_win = gtk_widget_get_window(ls.window);
    if (gdk_win) {
        GdkDisplay *disp = gdk_window_get_display(gdk_win);
        GdkCursor *cur = gdk_cursor_new_for_display(disp, GDK_CROSSHAIR);
        gdk_window_set_cursor(gdk_win, cur);
        g_object_unref(cur);
    }
    gtk_widget_grab_focus(ls.area);
    g_main_loop_run(ls.loop);

    int rc = ls.confirmed ? 0 : 1;
    if (ls.confirmed) {
        *out_rgb = ls.picked_rgb;
    }

    gtk_widget_destroy(ls.window);
    g_main_loop_unref(ls.loop);
    g_object_unref(shot);
    return rc;
}

static int pick_color_smart(gboolean force_loupe, uint32_t *out_rgb) {
    if (force_loupe) {
        int rc = loupe_pick_color(out_rgb);
        if (rc >= 0) return rc;
        return portal_pick_color(out_rgb);
    }
    if (is_wayland_session()) {
        int rc = portal_pick_color(out_rgb);
        if (rc >= 0) return rc;
        return loupe_pick_color(out_rgb);
    }
    int rc = loupe_pick_color(out_rgb);
    if (rc >= 0) return rc;
    return portal_pick_color(out_rgb);
}

/* -------------------------------------------------------------------------- */
/* Optional Top-Bar Tray Indicator via dlopen(libayatana-appindicator3.so.1)  */
/* -------------------------------------------------------------------------- */

enum {
    EZCP_AI_CATEGORY_APPLICATION_STATUS = 0,
    EZCP_AI_STATUS_ACTIVE = 1
};

typedef void *(*ezcp_ai_new_fn)(const char *id, const char *icon_name, int category);
typedef void (*ezcp_ai_set_status_fn)(void *self, int status);
typedef void (*ezcp_ai_set_menu_fn)(void *self, GtkMenu *menu);
typedef void (*ezcp_ai_set_label_fn)(void *self, const char *label, const char *guide);
typedef void (*ezcp_ai_set_title_fn)(void *self, const char *title);

typedef struct {
    void *dl_handle;
    void *indicator;
    GtkWidget *menu;
    GtkWidget *copy_last_item;
    ezcp_ai_set_label_fn set_label;
} TrayHandle;

static void *dl_sym_ptr(void *handle, const char *name) {
    return dlsym(handle, name);
}

static const char *choose_tray_icon(void) {
    GtkIconTheme *theme = gtk_icon_theme_get_default();
    if (theme) {
        if (gtk_icon_theme_has_icon(theme, "ez-color-picker")) {
            return "ez-color-picker";
        }
        if (gtk_icon_theme_has_icon(theme, "color-select-symbolic")) {
            return "color-select-symbolic";
        }
    }
    return "applications-graphics";
}

/* -------------------------------------------------------------------------- */
/* Application State: Editor + Non-blocking Floating Pick Bar + Tray          */
/* -------------------------------------------------------------------------- */

typedef struct {
    GtkWidget *window;
    GtkWidget *toast_label;
    guint toast_timer_id;

    GtkWidget *shade_buttons[EZCP_SHADE_COUNT];
    GtkWidget *shade_labels[EZCP_SHADE_COUNT];
    GtkCssProvider *shade_providers[EZCP_SHADE_COUNT];
    uint32_t shade_colors[EZCP_SHADE_COUNT];

    GtkWidget *fmt_value_labels[EZCP_FMT_COUNT];
    char fmt_values[EZCP_FMT_COUNT][96];

    GtkWidget *hex_entry;
    GtkWidget *scale_r;
    GtkWidget *scale_g;
    GtkWidget *scale_b;
    GtkWidget *val_r;
    GtkWidget *val_g;
    GtkWidget *val_b;
    gboolean updating_controls;

    GtkWidget *history_box;
    uint32_t history[EZCP_MAX_HISTORY];
    uint32_t history_count;
    uint32_t current_rgb;

    // Floating Pick Bar (non-blocking cross-app picker)
    GtkWidget *bar_window;
    GtkWidget *bar_dot;
    GtkCssProvider *bar_dot_provider;
    GtkWidget *bar_status_label;
    GtkWidget *bar_delay_btn;
    GtkWidget *bar_multi_btn;
    int delay_secs;
    gboolean multi_pick;
    gboolean has_picked_any;

    // Async countdown / pick state
    gboolean is_picking;
    gboolean pending_force_loupe;
    gboolean pending_return_to_bar;
    int countdown_remaining;
    guint countdown_timer_id;
    guint settle_timer_id;

    // Optional system tray indicator
    TrayHandle tray;
} EditorState;

static void tray_set_label(EditorState *es, const char *label) {
    if (es->tray.indicator && es->tray.set_label) {
        es->tray.set_label(es->tray.indicator, label ? label : "", "99s");
    }
}

static void tray_update_last_color(EditorState *es, uint32_t rgb) {
    if (!es->tray.copy_last_item) return;
    char hex[16];
    rgb_hex_css(rgb, hex, sizeof(hex));
    char label[64];
    snprintf(label, sizeof(label), "Copy Last (%s)", hex);
    gtk_menu_item_set_label(GTK_MENU_ITEM(es->tray.copy_last_item), label);
    gtk_widget_set_sensitive(es->tray.copy_last_item, TRUE);
}

static void bar_update_dot(EditorState *es, uint32_t rgb) {
    if (!es->bar_dot_provider) return;
    char hex[16];
    rgb_hex_css(rgb, hex, sizeof(hex));
    char css[128];
    snprintf(css, sizeof(css), "box { background-color: %s; border-radius: 6px; border: 1px solid #64748B; }", hex);
    gtk_css_provider_load_from_data(es->bar_dot_provider, css, -1, NULL);
}

static void bar_update_delay_button(EditorState *es) {
    if (!es->bar_delay_btn) return;
    char buf[24];
    snprintf(buf, sizeof(buf), "Delay: %ds", es->delay_secs);
    gtk_button_set_label(GTK_BUTTON(es->bar_delay_btn), buf);
}

static void cancel_pending_pick_timers(EditorState *es) {
    if (es->countdown_timer_id != 0) {
        g_source_remove(es->countdown_timer_id);
        es->countdown_timer_id = 0;
    }
    if (es->settle_timer_id != 0) {
        g_source_remove(es->settle_timer_id);
        es->settle_timer_id = 0;
    }
    es->countdown_remaining = 0;
    es->is_picking = FALSE;
    tray_set_label(es, "");
}

static void editor_push_history(EditorState *es, uint32_t rgb) {
    rgb &= 0xFFFFFFu;
    uint32_t next[EZCP_MAX_HISTORY];
    uint32_t n = 0;
    next[n++] = rgb;
    for (uint32_t i = 0; i < es->history_count && n < EZCP_MAX_HISTORY; i++) {
        if ((es->history[i] & 0xFFFFFFu) != rgb) {
            next[n++] = es->history[i] & 0xFFFFFFu;
        }
    }
    memcpy(es->history, next, sizeof(next));
    es->history_count = n;
}

static gboolean on_toast_clear(gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    gtk_widget_hide(es->toast_label);
    es->toast_timer_id = 0;
    return G_SOURCE_REMOVE;
}

static void editor_show_toast(EditorState *es, const char *msg) {
    gtk_label_set_text(GTK_LABEL(es->toast_label), msg);
    gtk_widget_show(es->toast_label);
    if (es->toast_timer_id != 0) {
        g_source_remove(es->toast_timer_id);
    }
    es->toast_timer_id = g_timeout_add(1600, on_toast_clear, es);
}

static void editor_copy_text(EditorState *es, const char *text) {
    GtkClipboard *cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(cb, text, -1);
    gtk_clipboard_store(cb);
    char toast[128];
    snprintf(toast, sizeof(toast), "Copied %s", text);
    editor_show_toast(es, toast);
}

static void editor_set_color(EditorState *es, uint32_t rgb, gboolean update_entry);

static void show_floating_bar(EditorState *es, const char *status_msg) {
    if (es->window) {
        gtk_widget_hide(es->window);
    }
    if (status_msg && es->bar_status_label) {
        gtk_label_set_text(GTK_LABEL(es->bar_status_label), status_msg);
    }
    bar_update_dot(es, es->current_rgb);
    bar_update_delay_button(es);
    if (es->bar_window) {
        gtk_widget_show_all(es->bar_window);
        gtk_window_set_keep_above(GTK_WINDOW(es->bar_window), TRUE);
        gtk_window_stick(GTK_WINDOW(es->bar_window));
        gtk_window_present(GTK_WINDOW(es->bar_window));
    }
}

static void show_editor_window(EditorState *es) {
    if (es->bar_window) {
        gtk_widget_hide(es->bar_window);
    }
    if (es->window) {
        gtk_widget_show_all(es->window);
        gtk_widget_hide(es->toast_label);
        gtk_window_present(GTK_WINDOW(es->window));
    }
}

static void on_history_chip_clicked(GtkButton *btn, gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    uint32_t rgb = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "ezcp-rgb"));
    editor_set_color(es, rgb, TRUE);
    char hex_buf[32];
    format_via_blood(rgb, EZCP_FMT_HEX, hex_buf, sizeof(hex_buf));
    editor_copy_text(es, hex_buf);
}

static void editor_rebuild_history(EditorState *es) {
    GList *children = gtk_container_get_children(GTK_CONTAINER(es->history_box));
    for (GList *it = children; it != NULL; it = it->next) {
        gtk_widget_destroy(GTK_WIDGET(it->data));
    }
    g_list_free(children);

    if (es->history_count == 0) {
        GtkWidget *empty = gtk_label_new("Picked colors will appear here.");
        gtk_widget_set_halign(empty, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(empty), "ezcp-section-label");
        gtk_container_add(GTK_CONTAINER(es->history_box), empty);
        gtk_widget_show_all(es->history_box);
        return;
    }

    for (uint32_t i = 0; i < es->history_count; i++) {
        uint32_t rgb = es->history[i] & 0xFFFFFFu;
        GtkWidget *chip = gtk_button_new();
        gtk_widget_set_size_request(chip, 26, 26);
        gtk_style_context_add_class(gtk_widget_get_style_context(chip), "ezcp-history-chip");

        char hex[16];
        rgb_hex_css(rgb, hex, sizeof(hex));
        gtk_widget_set_tooltip_text(chip, hex);

        char css[128];
        snprintf(css, sizeof(css), "button { background-color: %s; background-image: none; }", hex);
        GtkCssProvider *prov = gtk_css_provider_new();
        gtk_css_provider_load_from_data(prov, css, -1, NULL);
        gtk_style_context_add_provider(
            gtk_widget_get_style_context(chip),
            GTK_STYLE_PROVIDER(prov),
            GTK_STYLE_PROVIDER_PRIORITY_USER
        );
        g_object_unref(prov);

        g_object_set_data(G_OBJECT(chip), "ezcp-rgb", GUINT_TO_POINTER(rgb));
        g_signal_connect(chip, "clicked", G_CALLBACK(on_history_chip_clicked), es);
        gtk_flow_box_insert(GTK_FLOW_BOX(es->history_box), chip, -1);
    }
    gtk_widget_show_all(es->history_box);
}

static void editor_set_color(EditorState *es, uint32_t rgb, gboolean update_entry) {
    rgb &= 0xFFFFFFu;
    es->current_rgb = rgb;

    // 5-shade strip computed by Blood
    uint32_t shades[EZCP_SHADE_COUNT] = {rgb, rgb, rgb, rgb, rgb};
    uint32_t count = ezcp_compute_shades(rgb, shades, EZCP_SHADE_COUNT);
    if (count > EZCP_SHADE_COUNT) count = EZCP_SHADE_COUNT;
    for (uint32_t i = 0; i < EZCP_SHADE_COUNT; i++) {
        uint32_t s = (i < count) ? (shades[i] & 0xFFFFFFu) : rgb;
        es->shade_colors[i] = s;
        char hex[16];
        rgb_hex_css(s, hex, sizeof(hex));
        int light = ezcp_is_light(s);
        const char *fg = light ? "#111827" : "#F8FAFC";
        char css[192];
        snprintf(
            css,
            sizeof(css),
            "button { background-color: %s; background-image: none; color: %s; "
            "  border-radius: %s; border: none; }",
            hex,
            fg,
            (i == 0) ? "9px 0 0 9px" : (i == EZCP_SHADE_COUNT - 1) ? "0 9px 9px 0" : "0px"
        );
        gtk_css_provider_load_from_data(es->shade_providers[i], css, -1, NULL);
        gtk_widget_set_tooltip_text(es->shade_buttons[i], hex);
        if (i == 2) {
            gtk_label_set_text(GTK_LABEL(es->shade_labels[i]), hex);
        } else {
            gtk_label_set_text(GTK_LABEL(es->shade_labels[i]), "");
        }
    }

    // All 6 format rows formatted by Blood
    for (uint32_t f = 0; f < EZCP_FMT_COUNT; f++) {
        format_via_blood(rgb, f, es->fmt_values[f], sizeof(es->fmt_values[f]));
        gtk_label_set_text(GTK_LABEL(es->fmt_value_labels[f]), es->fmt_values[f]);
    }

    es->updating_controls = TRUE;
    int r = (int)((rgb >> 16) & 0xFFu);
    int g = (int)((rgb >> 8) & 0xFFu);
    int b = (int)(rgb & 0xFFu);
    gtk_range_set_value(GTK_RANGE(es->scale_r), r);
    gtk_range_set_value(GTK_RANGE(es->scale_g), g);
    gtk_range_set_value(GTK_RANGE(es->scale_b), b);

    char num_buf[8];
    snprintf(num_buf, sizeof(num_buf), "%d", r);
    gtk_label_set_text(GTK_LABEL(es->val_r), num_buf);
    snprintf(num_buf, sizeof(num_buf), "%d", g);
    gtk_label_set_text(GTK_LABEL(es->val_g), num_buf);
    snprintf(num_buf, sizeof(num_buf), "%d", b);
    gtk_label_set_text(GTK_LABEL(es->val_b), num_buf);

    if (update_entry) {
        gtk_entry_set_text(GTK_ENTRY(es->hex_entry), es->fmt_values[EZCP_FMT_HEX]);
    }
    es->updating_controls = FALSE;

    bar_update_dot(es, rgb);
    if (es->has_picked_any || es->history_count > 0) {
        tray_update_last_color(es, rgb);
    }
}

static void on_shade_clicked(GtkButton *btn, gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    uint32_t idx = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "ezcp-shade-idx"));
    if (idx < EZCP_SHADE_COUNT) {
        uint32_t chosen = es->shade_colors[idx];
        es->has_picked_any = TRUE;
        editor_push_history(es, chosen);
        editor_set_color(es, chosen, TRUE);
        editor_rebuild_history(es);
        editor_copy_text(es, es->fmt_values[EZCP_FMT_HEX]);
    }
}

static void on_copy_row_clicked(GtkButton *btn, gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    uint32_t fmt_id = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(btn), "ezcp-fmt-id"));
    if (fmt_id < EZCP_FMT_COUNT) {
        editor_copy_text(es, es->fmt_values[fmt_id]);
    }
}

static void on_rgb_slider_changed(GtkRange *range, gpointer user_data) {
    (void)range;
    EditorState *es = (EditorState *)user_data;
    if (es->updating_controls) return;
    uint32_t r = (uint32_t)llround(gtk_range_get_value(GTK_RANGE(es->scale_r)));
    uint32_t g = (uint32_t)llround(gtk_range_get_value(GTK_RANGE(es->scale_g)));
    uint32_t b = (uint32_t)llround(gtk_range_get_value(GTK_RANGE(es->scale_b)));
    editor_set_color(es, (r << 16) | (g << 8) | b, TRUE);
}

static void editor_apply_hex_entry(EditorState *es) {
    const char *text = gtk_entry_get_text(GTK_ENTRY(es->hex_entry));
    if (!text) return;
    uint32_t parsed = 0;
    if (ezcp_parse_hex((const uint8_t *)text, strlen(text), &parsed) != 0) {
        es->has_picked_any = TRUE;
        editor_push_history(es, parsed);
        editor_set_color(es, parsed, TRUE);
        editor_rebuild_history(es);
        editor_show_toast(es, "Applied HEX");
    } else {
        editor_show_toast(es, "Invalid HEX");
    }
}

static void on_hex_entry_activate(GtkEntry *entry, gpointer user_data) {
    (void)entry;
    editor_apply_hex_entry((EditorState *)user_data);
}

static void on_hex_apply_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    editor_apply_hex_entry((EditorState *)user_data);
}

static gboolean on_execute_pick_after_hide(gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    es->settle_timer_id = 0;

    uint32_t picked = es->current_rgb;
    int rc = pick_color_smart(es->pending_force_loupe, &picked);
    es->is_picking = FALSE;
    tray_set_label(es, "");

    if (rc == 0) {
        es->has_picked_any = TRUE;
        editor_push_history(es, picked);
        editor_set_color(es, picked, TRUE);
        editor_rebuild_history(es);

        GtkClipboard *cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
        gtk_clipboard_set_text(cb, es->fmt_values[EZCP_FMT_HEX], -1);
        gtk_clipboard_store(cb);

        if (es->pending_return_to_bar && es->multi_pick) {
            char msg[64];
            snprintf(msg, sizeof(msg), "Picked %s (copied)", es->fmt_values[EZCP_FMT_HEX]);
            show_floating_bar(es, msg);
        } else {
            show_editor_window(es);
            char toast[128];
            snprintf(toast, sizeof(toast), "Copied %s", es->fmt_values[EZCP_FMT_HEX]);
            editor_show_toast(es, toast);
        }
    } else if (rc == 1) {
        if (es->pending_return_to_bar) {
            show_floating_bar(es, "Cancelled. Switch apps, then Pick");
        } else {
            show_editor_window(es);
        }
    } else {
        if (es->pending_return_to_bar) {
            show_floating_bar(es, "Picker unavailable");
        } else {
            show_editor_window(es);
            editor_show_toast(es, "Picker unavailable");
        }
    }
    return G_SOURCE_REMOVE;
}

static void start_hide_and_pick(EditorState *es) {
    if (es->window) gtk_widget_hide(es->window);
    if (es->bar_window) gtk_widget_hide(es->bar_window);
    while (gtk_events_pending()) {
        gtk_main_iteration();
    }
    // Give the compositor 120ms to unmap our windows before capturing/picking.
    es->settle_timer_id = g_timeout_add(120, on_execute_pick_after_hide, es);
}

static gboolean on_countdown_tick(gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    es->countdown_remaining -= 1;
    if (es->countdown_remaining <= 0) {
        es->countdown_timer_id = 0;
        tray_set_label(es, "");
        start_hide_and_pick(es);
        return G_SOURCE_REMOVE;
    }
    char tray_buf[16];
    snprintf(tray_buf, sizeof(tray_buf), "%ds", es->countdown_remaining);
    tray_set_label(es, tray_buf);
    if (es->bar_status_label) {
        char status_buf[64];
        snprintf(status_buf, sizeof(status_buf), "Switch to target app... picking in %ds", es->countdown_remaining);
        gtk_label_set_text(GTK_LABEL(es->bar_status_label), status_buf);
    }
    return G_SOURCE_CONTINUE;
}

static void schedule_pick(EditorState *es, gboolean force_loupe, int delay_secs, gboolean return_to_bar) {
    if (es->is_picking) {
        // Clicking again during a countdown cancels it cleanly.
        if (es->countdown_timer_id != 0) {
            cancel_pending_pick_timers(es);
            if (es->bar_window && gtk_widget_get_visible(es->bar_window)) {
                gtk_label_set_text(GTK_LABEL(es->bar_status_label), "Countdown cancelled");
            }
        }
        return;
    }
    es->is_picking = TRUE;
    es->pending_force_loupe = force_loupe;
    es->pending_return_to_bar = return_to_bar;

    if (delay_secs > 0) {
        es->countdown_remaining = delay_secs;
        char tray_buf[16];
        snprintf(tray_buf, sizeof(tray_buf), "%ds", delay_secs);
        tray_set_label(es, tray_buf);
        if (es->bar_status_label) {
            char status_buf[64];
            snprintf(status_buf, sizeof(status_buf), "Switch to target app... picking in %ds", delay_secs);
            gtk_label_set_text(GTK_LABEL(es->bar_status_label), status_buf);
        }
        es->countdown_timer_id = g_timeout_add_seconds(1, on_countdown_tick, es);
    } else {
        start_hide_and_pick(es);
    }
}

static void on_editor_pick_any_app_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    EditorState *es = (EditorState *)user_data;
    show_floating_bar(es, "Switch to any app, then Pick");
}

static void on_editor_loupe_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    EditorState *es = (EditorState *)user_data;
    schedule_pick(es, TRUE, 0, FALSE);
}

static void on_editor_pin_toggled(GtkToggleButton *btn, gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    gboolean pinned = gtk_toggle_button_get_active(btn);
    gtk_window_set_keep_above(GTK_WINDOW(es->window), pinned);
    if (pinned) {
        gtk_window_stick(GTK_WINDOW(es->window));
    } else {
        gtk_window_unstick(GTK_WINDOW(es->window));
    }
}

static gboolean on_editor_key_press(GtkWidget *widget, GdkEventKey *ev, gpointer user_data) {
    (void)widget;
    EditorState *es = (EditorState *)user_data;
    gboolean ctrl = (ev->state & GDK_CONTROL_MASK) != 0;
    GtkWidget *focused = gtk_window_get_focus(GTK_WINDOW(es->window));
    gboolean in_entry = (focused == es->hex_entry);

    if (ctrl && (ev->keyval == GDK_KEY_p || ev->keyval == GDK_KEY_P)) {
        show_floating_bar(es, "Switch to any app, then Pick");
        return TRUE;
    }
    if (ctrl && (ev->keyval == GDK_KEY_l || ev->keyval == GDK_KEY_L)) {
        schedule_pick(es, TRUE, 0, FALSE);
        return TRUE;
    }
    if (ctrl && (ev->keyval == GDK_KEY_c || ev->keyval == GDK_KEY_C) && !in_entry) {
        editor_copy_text(es, es->fmt_values[EZCP_FMT_HEX]);
        return TRUE;
    }
    if (!in_entry && ev->keyval == GDK_KEY_space) {
        show_floating_bar(es, "Switch to any app, then Pick");
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Escape) {
        if (in_entry) {
            gtk_window_set_focus(GTK_WINDOW(es->window), NULL);
            return TRUE;
        }
        gtk_main_quit();
        return TRUE;
    }
    return FALSE;
}

/* -------------------------------------------------------------------------- */
/* Floating Pick Bar (non-blocking window to switch freely between apps)      */
/* -------------------------------------------------------------------------- */

static gboolean on_bar_button_press(GtkWidget *widget, GdkEventButton *ev, gpointer user_data) {
    (void)user_data;
    if (ev->type == GDK_BUTTON_PRESS && ev->button == GDK_BUTTON_PRIMARY) {
        gtk_window_begin_move_drag(
            GTK_WINDOW(widget),
            (gint)ev->button,
            (gint)ev->x_root,
            (gint)ev->y_root,
            ev->time
        );
        return TRUE;
    }
    return FALSE;
}

static void on_bar_pick_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    EditorState *es = (EditorState *)user_data;
    schedule_pick(es, FALSE, es->delay_secs, TRUE);
}

static void on_bar_loupe_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    EditorState *es = (EditorState *)user_data;
    schedule_pick(es, TRUE, es->delay_secs, TRUE);
}

static void on_bar_delay_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    EditorState *es = (EditorState *)user_data;
    if (es->delay_secs == 0) {
        es->delay_secs = 3;
    } else if (es->delay_secs == 3) {
        es->delay_secs = 5;
    } else {
        es->delay_secs = 0;
    }
    bar_update_delay_button(es);
}

static void on_bar_multi_toggled(GtkToggleButton *btn, gpointer user_data) {
    EditorState *es = (EditorState *)user_data;
    es->multi_pick = gtk_toggle_button_get_active(btn);
}

static void on_bar_editor_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    EditorState *es = (EditorState *)user_data;
    if (es->countdown_timer_id != 0) {
        cancel_pending_pick_timers(es);
    }
    show_editor_window(es);
}

static void on_bar_close_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    (void)user_data;
    gtk_main_quit();
}

static gboolean on_bar_key_press(GtkWidget *widget, GdkEventKey *ev, gpointer user_data) {
    (void)widget;
    EditorState *es = (EditorState *)user_data;
    if (ev->keyval == GDK_KEY_Escape) {
        if (es->countdown_timer_id != 0) {
            cancel_pending_pick_timers(es);
            gtk_label_set_text(GTK_LABEL(es->bar_status_label), "Countdown cancelled");
            return TRUE;
        }
        gtk_main_quit();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Return || ev->keyval == GDK_KEY_KP_Enter || ev->keyval == GDK_KEY_space) {
        schedule_pick(es, FALSE, es->delay_secs, TRUE);
        return TRUE;
    }
    if ((ev->state & GDK_CONTROL_MASK) && (ev->keyval == GDK_KEY_l || ev->keyval == GDK_KEY_L)) {
        schedule_pick(es, TRUE, es->delay_secs, TRUE);
        return TRUE;
    }
    return FALSE;
}

static void build_pick_bar_window(EditorState *es) {
    es->bar_window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(es->bar_window), "EZ Color Picker");
    gtk_window_set_decorated(GTK_WINDOW(es->bar_window), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(es->bar_window), FALSE);
    gtk_window_set_keep_above(GTK_WINDOW(es->bar_window), TRUE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(es->bar_window), FALSE);
    gtk_window_stick(GTK_WINDOW(es->bar_window));
    gtk_window_set_position(GTK_WINDOW(es->bar_window), GTK_WIN_POS_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(es->bar_window), "ezcp-bar-window");
    gtk_widget_add_events(es->bar_window, GDK_BUTTON_PRESS_MASK);

    g_signal_connect(es->bar_window, "button-press-event", G_CALLBACK(on_bar_button_press), es);
    g_signal_connect(es->bar_window, "key-press-event", G_CALLBACK(on_bar_key_press), es);
    g_signal_connect(es->bar_window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(inner), "ezcp-bar-inner");
    gtk_container_add(GTK_CONTAINER(es->bar_window), inner);

    // Top row: color dot + status text + close button
    GtkWidget *top_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    es->bar_dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_size_request(es->bar_dot, 18, 18);
    gtk_style_context_add_class(gtk_widget_get_style_context(es->bar_dot), "ezcp-bar-dot");
    es->bar_dot_provider = gtk_css_provider_new();
    gtk_style_context_add_provider(
        gtk_widget_get_style_context(es->bar_dot),
        GTK_STYLE_PROVIDER(es->bar_dot_provider),
        GTK_STYLE_PROVIDER_PRIORITY_USER
    );

    es->bar_status_label = gtk_label_new("Switch to any app, then Pick");
    gtk_label_set_xalign(GTK_LABEL(es->bar_status_label), 0.0f);
    gtk_widget_set_hexpand(es->bar_status_label, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(es->bar_status_label), "ezcp-bar-status");

    GtkWidget *close_btn = gtk_button_new_with_label("×");
    gtk_style_context_add_class(gtk_widget_get_style_context(close_btn), "ezcp-bar-close");
    gtk_widget_set_tooltip_text(close_btn, "Quit (Esc)");
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_bar_close_clicked), es);

    gtk_box_pack_start(GTK_BOX(top_row), es->bar_dot, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top_row), es->bar_status_label, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(top_row), close_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(inner), top_row, FALSE, FALSE, 0);

    // Controls row: Pick Now | Loupe | Delay | Multi | Editor
    GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

    GtkWidget *pick_btn = gtk_button_new_with_label("Pick Now");
    gtk_style_context_add_class(gtk_widget_get_style_context(pick_btn), "ezcp-btn-primary");
    gtk_widget_set_tooltip_text(pick_btn, "Pick a color from the screen (Enter / Space)");
    g_signal_connect(pick_btn, "clicked", G_CALLBACK(on_bar_pick_clicked), es);

    GtkWidget *loupe_btn = gtk_button_new_with_label("Loupe");
    gtk_style_context_add_class(gtk_widget_get_style_context(loupe_btn), "ezcp-btn-secondary");
    gtk_widget_set_tooltip_text(loupe_btn, "Pick with zoomed pixel grid (Ctrl+L)");
    g_signal_connect(loupe_btn, "clicked", G_CALLBACK(on_bar_loupe_clicked), es);

    es->bar_delay_btn = gtk_button_new_with_label("Delay: 0s");
    gtk_style_context_add_class(gtk_widget_get_style_context(es->bar_delay_btn), "ezcp-btn-secondary");
    gtk_widget_set_tooltip_text(es->bar_delay_btn, "Cycle countdown delay (0s / 3s / 5s) for switching apps or hover states");
    g_signal_connect(es->bar_delay_btn, "clicked", G_CALLBACK(on_bar_delay_clicked), es);

    es->bar_multi_btn = gtk_toggle_button_new_with_label("Multi");
    gtk_style_context_add_class(gtk_widget_get_style_context(es->bar_multi_btn), "ezcp-btn-secondary");
    gtk_style_context_add_class(gtk_widget_get_style_context(es->bar_multi_btn), "ezcp-btn-toggle");
    gtk_widget_set_tooltip_text(es->bar_multi_btn, "Keep Floating Pick Bar open after each pick to sample multiple apps");
    g_signal_connect(es->bar_multi_btn, "toggled", G_CALLBACK(on_bar_multi_toggled), es);

    GtkWidget *editor_btn = gtk_button_new_with_label("Editor");
    gtk_style_context_add_class(gtk_widget_get_style_context(editor_btn), "ezcp-btn-secondary");
    gtk_widget_set_tooltip_text(editor_btn, "Open Color Editor");
    g_signal_connect(editor_btn, "clicked", G_CALLBACK(on_bar_editor_clicked), es);

    gtk_box_pack_start(GTK_BOX(btn_row), pick_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btn_row), loupe_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btn_row), es->bar_delay_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btn_row), es->bar_multi_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btn_row), editor_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(inner), btn_row, FALSE, FALSE, 0);
}

/* -------------------------------------------------------------------------- */
/* Top-Bar System Tray Indicator Callbacks                                    */
/* -------------------------------------------------------------------------- */

static void on_tray_pick(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    schedule_pick((EditorState *)user_data, FALSE, 0, FALSE);
}

static void on_tray_loupe(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    schedule_pick((EditorState *)user_data, TRUE, 0, FALSE);
}

static void on_tray_pick_delay(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    schedule_pick((EditorState *)user_data, FALSE, 3, FALSE);
}

static void on_tray_show_bar(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    show_floating_bar((EditorState *)user_data, "Switch to any app, then Pick");
}

static void on_tray_open_editor(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    show_editor_window((EditorState *)user_data);
}

static void on_tray_copy_last(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    EditorState *es = (EditorState *)user_data;
    char hex_buf[32];
    format_via_blood(es->current_rgb, EZCP_FMT_HEX, hex_buf, sizeof(hex_buf));
    GtkClipboard *cb = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(cb, hex_buf, -1);
    gtk_clipboard_store(cb);
    if (es->window && gtk_widget_get_visible(es->window)) {
        editor_show_toast(es, "Copied last HEX");
    }
}

static void on_tray_quit(GtkMenuItem *item, gpointer user_data) {
    (void)item;
    (void)user_data;
    gtk_main_quit();
}

static void init_tray_indicator(EditorState *es) {
    const char *candidates[] = {
        "libayatana-appindicator3.so.1",
        "libappindicator3.so.1",
        NULL
    };
    void *dl = NULL;
    for (int i = 0; candidates[i] != NULL; i++) {
        dl = dlopen(candidates[i], RTLD_LAZY);
        if (dl) break;
    }
    if (!dl) return;

    ezcp_ai_new_fn fn_new = NULL;
    ezcp_ai_set_status_fn fn_set_status = NULL;
    ezcp_ai_set_menu_fn fn_set_menu = NULL;
    ezcp_ai_set_label_fn fn_set_label = NULL;
    ezcp_ai_set_title_fn fn_set_title = NULL;

    void *p_new = dl_sym_ptr(dl, "app_indicator_new");
    void *p_status = dl_sym_ptr(dl, "app_indicator_set_status");
    void *p_menu = dl_sym_ptr(dl, "app_indicator_set_menu");
    void *p_label = dl_sym_ptr(dl, "app_indicator_set_label");
    void *p_title = dl_sym_ptr(dl, "app_indicator_set_title");

    memcpy(&fn_new, &p_new, sizeof(fn_new));
    memcpy(&fn_set_status, &p_status, sizeof(fn_set_status));
    memcpy(&fn_set_menu, &p_menu, sizeof(fn_set_menu));
    memcpy(&fn_set_label, &p_label, sizeof(fn_set_label));
    memcpy(&fn_set_title, &p_title, sizeof(fn_set_title));

    if (!fn_new || !fn_set_status || !fn_set_menu) {
        dlclose(dl);
        return;
    }

    void *ind = fn_new("ez-color-picker", choose_tray_icon(), EZCP_AI_CATEGORY_APPLICATION_STATUS);
    if (!ind) {
        dlclose(dl);
        return;
    }

    GtkWidget *menu = gtk_menu_new();
    GtkWidget *item_pick = gtk_menu_item_new_with_label("Pick Color");
    GtkWidget *item_loupe = gtk_menu_item_new_with_label("Pick with Loupe");
    GtkWidget *item_delay = gtk_menu_item_new_with_label("Pick in 3 Seconds...");
    GtkWidget *sep1 = gtk_separator_menu_item_new();
    GtkWidget *item_bar = gtk_menu_item_new_with_label("Show Floating Pick Bar");
    GtkWidget *item_editor = gtk_menu_item_new_with_label("Open Color Editor");
    GtkWidget *item_copy = gtk_menu_item_new_with_label("Copy Last (none)");
    gtk_widget_set_sensitive(item_copy, FALSE);
    GtkWidget *sep2 = gtk_separator_menu_item_new();
    GtkWidget *item_quit = gtk_menu_item_new_with_label("Quit");

    g_signal_connect(item_pick, "activate", G_CALLBACK(on_tray_pick), es);
    g_signal_connect(item_loupe, "activate", G_CALLBACK(on_tray_loupe), es);
    g_signal_connect(item_delay, "activate", G_CALLBACK(on_tray_pick_delay), es);
    g_signal_connect(item_bar, "activate", G_CALLBACK(on_tray_show_bar), es);
    g_signal_connect(item_editor, "activate", G_CALLBACK(on_tray_open_editor), es);
    g_signal_connect(item_copy, "activate", G_CALLBACK(on_tray_copy_last), es);
    g_signal_connect(item_quit, "activate", G_CALLBACK(on_tray_quit), es);

    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_pick);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_loupe);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_delay);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep1);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_bar);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_editor);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_copy);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), sep2);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item_quit);
    gtk_widget_show_all(menu);

    if (fn_set_title) {
        fn_set_title(ind, "EZ Color Picker");
    }
    fn_set_menu(ind, GTK_MENU(menu));
    fn_set_status(ind, EZCP_AI_STATUS_ACTIVE);

    es->tray.dl_handle = dl;
    es->tray.indicator = ind;
    es->tray.menu = menu;
    es->tray.copy_last_item = item_copy;
    es->tray.set_label = fn_set_label;
}

static void teardown_tray_indicator(EditorState *es) {
    if (es->tray.indicator) {
        g_object_unref(es->tray.indicator);
        es->tray.indicator = NULL;
    }
    if (es->tray.menu) {
        gtk_widget_destroy(es->tray.menu);
        es->tray.menu = NULL;
    }
    es->tray.copy_last_item = NULL;
    es->tray.set_label = NULL;
    if (es->tray.dl_handle) {
        dlclose(es->tray.dl_handle);
        es->tray.dl_handle = NULL;
    }
}

static GtkWidget *make_slider_row(
    const char *label_text,
    const char *css_class,
    GtkWidget **out_scale,
    GtkWidget **out_val,
    EditorState *es
) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *lbl = gtk_label_new(label_text);
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "ezcp-slider-label");

    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 255.0, 1.0);
    gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
    gtk_widget_set_hexpand(scale, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(scale), css_class);
    g_signal_connect(scale, "value-changed", G_CALLBACK(on_rgb_slider_changed), es);

    GtkWidget *val = gtk_label_new("0");
    gtk_label_set_xalign(GTK_LABEL(val), 1.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(val), "ezcp-slider-val");

    gtk_box_pack_start(GTK_BOX(row), lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), scale, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(row), val, FALSE, FALSE, 0);

    *out_scale = scale;
    *out_val = val;
    return row;
}

static void build_editor_window(EditorState *es) {
    GtkCssProvider *app_css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(app_css, EZCP_APP_CSS, -1, NULL);
    GdkScreen *screen = gdk_screen_get_default();
    if (screen) {
        gtk_style_context_add_provider_for_screen(
            screen,
            GTK_STYLE_PROVIDER(app_css),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
        );
    }
    g_object_unref(app_css);

    es->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(es->window), "EZ Color Picker");
    gtk_window_set_default_size(GTK_WINDOW(es->window), 420, -1);
    gtk_window_set_resizable(GTK_WINDOW(es->window), FALSE);
    gtk_window_set_position(GTK_WINDOW(es->window), GTK_WIN_POS_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(es->window), "ezcp-window");
    g_signal_connect(es->window, "destroy", G_CALLBACK(gtk_main_quit), NULL);
    g_signal_connect(es->window, "key-press-event", G_CALLBACK(on_editor_key_press), es);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(root), "ezcp-root");
    gtk_container_add(GTK_CONTAINER(es->window), root);

    // Header toolbar
    GtkWidget *toolbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(toolbar), "ezcp-toolbar");

    GtkWidget *pick_btn = gtk_button_new_with_label("Pick (Any App)");
    gtk_style_context_add_class(gtk_widget_get_style_context(pick_btn), "ezcp-btn-primary");
    gtk_widget_set_tooltip_text(pick_btn, "Open Floating Pick Bar to switch to any app before picking (Ctrl+P / Space)");
    g_signal_connect(pick_btn, "clicked", G_CALLBACK(on_editor_pick_any_app_clicked), es);

    GtkWidget *loupe_btn = gtk_button_new_with_label("Loupe");
    gtk_style_context_add_class(gtk_widget_get_style_context(loupe_btn), "ezcp-btn-secondary");
    gtk_widget_set_tooltip_text(loupe_btn, "Open zoomed pixel magnifier right now (Ctrl+L)");
    g_signal_connect(loupe_btn, "clicked", G_CALLBACK(on_editor_loupe_clicked), es);

    GtkWidget *pin_btn = gtk_toggle_button_new_with_label("Pin");
    gtk_style_context_add_class(gtk_widget_get_style_context(pin_btn), "ezcp-btn-secondary");
    gtk_style_context_add_class(gtk_widget_get_style_context(pin_btn), "ezcp-btn-toggle");
    gtk_widget_set_tooltip_text(pin_btn, "Keep Color Editor on top while switching apps");
    g_signal_connect(pin_btn, "toggled", G_CALLBACK(on_editor_pin_toggled), es);

    es->toast_label = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(es->toast_label), "ezcp-toast");
    gtk_widget_set_no_show_all(es->toast_label, TRUE);

    gtk_box_pack_start(GTK_BOX(toolbar), pick_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), loupe_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(toolbar), pin_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(toolbar), es->toast_label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), toolbar, FALSE, FALSE, 0);

    // Main body
    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(body), 14);
    gtk_box_pack_start(GTK_BOX(root), body, TRUE, TRUE, 0);

    // 5-shade swatch bar (Windows PowerToys style)
    GtkWidget *swatch_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(swatch_box), "ezcp-swatch-frame");
    gtk_widget_set_size_request(swatch_box, -1, 76);

    for (uint32_t i = 0; i < EZCP_SHADE_COUNT; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "ezcp-swatch");
        gtk_widget_set_hexpand(btn, TRUE);
        int width_req = (i == 2) ? 132 : 62;
        gtk_widget_set_size_request(btn, width_req, 76);

        GtkWidget *lbl = gtk_label_new("");
        if (i == 2) {
            PangoAttrList *attrs = pango_attr_list_new();
            pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
            pango_attr_list_insert(attrs, pango_attr_family_new("monospace"));
            gtk_label_set_attributes(GTK_LABEL(lbl), attrs);
            pango_attr_list_unref(attrs);
        }
        gtk_container_add(GTK_CONTAINER(btn), lbl);

        GtkCssProvider *prov = gtk_css_provider_new();
        gtk_style_context_add_provider(
            gtk_widget_get_style_context(btn),
            GTK_STYLE_PROVIDER(prov),
            GTK_STYLE_PROVIDER_PRIORITY_USER
        );

        g_object_set_data(G_OBJECT(btn), "ezcp-shade-idx", GUINT_TO_POINTER(i));
        g_signal_connect(btn, "clicked", G_CALLBACK(on_shade_clicked), es);

        es->shade_buttons[i] = btn;
        es->shade_labels[i] = lbl;
        es->shade_providers[i] = prov;
        gtk_box_pack_start(GTK_BOX(swatch_box), btn, (i == 2), TRUE, 0);
    }
    gtk_box_pack_start(GTK_BOX(body), swatch_box, FALSE, FALSE, 0);

    // Format rows card
    GtkWidget *fmt_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(fmt_card), "ezcp-card");

    for (uint32_t f = 0; f < EZCP_FMT_COUNT; f++) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *lbl = gtk_label_new(EZCP_FORMAT_LABELS[f]);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "ezcp-fmt-label");

        GtkWidget *val = gtk_label_new("");
        gtk_label_set_xalign(GTK_LABEL(val), 0.0f);
        gtk_label_set_selectable(GTK_LABEL(val), TRUE);
        gtk_widget_set_hexpand(val, TRUE);
        gtk_style_context_add_class(gtk_widget_get_style_context(val), "ezcp-fmt-value");

        GtkWidget *copy_btn = gtk_button_new_with_label("Copy");
        gtk_style_context_add_class(gtk_widget_get_style_context(copy_btn), "ezcp-copy-btn");
        g_object_set_data(G_OBJECT(copy_btn), "ezcp-fmt-id", GUINT_TO_POINTER(f));
        g_signal_connect(copy_btn, "clicked", G_CALLBACK(on_copy_row_clicked), es);

        gtk_box_pack_start(GTK_BOX(row), lbl, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), val, TRUE, TRUE, 0);
        gtk_box_pack_start(GTK_BOX(row), copy_btn, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(fmt_card), row, FALSE, FALSE, 0);
        es->fmt_value_labels[f] = val;
    }
    gtk_box_pack_start(GTK_BOX(body), fmt_card, FALSE, FALSE, 0);

    // Fine-tune card (HEX input + RGB sliders)
    GtkWidget *tune_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(tune_card), "ezcp-card");

    GtkWidget *tune_title = gtk_label_new("FINE-TUNE");
    gtk_widget_set_halign(tune_title, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(tune_title), "ezcp-section-label");
    gtk_box_pack_start(GTK_BOX(tune_card), tune_title, FALSE, FALSE, 0);

    GtkWidget *hex_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    es->hex_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(es->hex_entry), "#1E90FF");
    gtk_widget_set_hexpand(es->hex_entry, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(es->hex_entry), "ezcp-hex-entry");
    g_signal_connect(es->hex_entry, "activate", G_CALLBACK(on_hex_entry_activate), es);

    GtkWidget *apply_btn = gtk_button_new_with_label("Apply");
    gtk_style_context_add_class(gtk_widget_get_style_context(apply_btn), "ezcp-copy-btn");
    g_signal_connect(apply_btn, "clicked", G_CALLBACK(on_hex_apply_clicked), es);

    gtk_box_pack_start(GTK_BOX(hex_row), es->hex_entry, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(hex_row), apply_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(tune_card), hex_row, FALSE, FALSE, 0);

    gtk_box_pack_start(
        GTK_BOX(tune_card),
        make_slider_row("R", "ezcp-r", &es->scale_r, &es->val_r, es),
        FALSE,
        FALSE,
        0
    );
    gtk_box_pack_start(
        GTK_BOX(tune_card),
        make_slider_row("G", "ezcp-g", &es->scale_g, &es->val_g, es),
        FALSE,
        FALSE,
        0
    );
    gtk_box_pack_start(
        GTK_BOX(tune_card),
        make_slider_row("B", "ezcp-b", &es->scale_b, &es->val_b, es),
        FALSE,
        FALSE,
        0
    );
    gtk_box_pack_start(GTK_BOX(body), tune_card, FALSE, FALSE, 0);

    // Recent colors history strip
    GtkWidget *hist_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(hist_card), "ezcp-card");

    GtkWidget *hist_title = gtk_label_new("RECENT COLORS");
    gtk_widget_set_halign(hist_title, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(hist_title), "ezcp-section-label");
    gtk_box_pack_start(GTK_BOX(hist_card), hist_title, FALSE, FALSE, 0);

    es->history_box = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(es->history_box), GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(es->history_box), 8);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(es->history_box), 8);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(es->history_box), 6);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(es->history_box), 6);
    gtk_box_pack_start(GTK_BOX(hist_card), es->history_box, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(body), hist_card, FALSE, FALSE, 0);
}

/* -------------------------------------------------------------------------- */
/* Default Window Icon + Headless 2x Product Screenshot Capture               */
/* -------------------------------------------------------------------------- */

static void configure_default_icon(void) {
    gtk_window_set_default_icon_name("ez-color-picker");
    GtkIconTheme *theme = gtk_icon_theme_get_default();
    if (!theme || !gtk_icon_theme_has_icon(theme, "ez-color-picker")) {
        const char *fallback_paths[] = {
            "assets/prism-picker.svg",
            "../assets/prism-picker.svg",
            NULL
        };
        for (int i = 0; fallback_paths[i] != NULL; i++) {
            if (g_file_test(fallback_paths[i], G_FILE_TEST_EXISTS)) {
                GError *err = NULL;
                GdkPixbuf *icon = gdk_pixbuf_new_from_file_at_scale(fallback_paths[i], 256, 256, TRUE, &err);
                if (icon) {
                    gtk_window_set_default_icon(icon);
                    g_object_unref(icon);
                }
                if (err) g_error_free(err);
                break;
            }
        }
    }
}

static void pump_gtk_events(void) {
    for (int i = 0; i < 4; i++) {
        while (gtk_events_pending()) {
            gtk_main_iteration();
        }
    }
}

static int save_widget_png_2x(GtkWidget *window, const char *path) {
    GtkWidget *child = gtk_bin_get_child(GTK_BIN(window));
    if (!child) return -1;

    GtkWidget *offscreen = gtk_offscreen_window_new();
    gtk_widget_set_name(offscreen, gtk_widget_get_name(window));
    GtkStyleContext *src_ctx = gtk_widget_get_style_context(window);
    GtkStyleContext *dst_ctx = gtk_widget_get_style_context(offscreen);
    if (gtk_style_context_has_class(src_ctx, "ezcp-window")) {
        gtk_style_context_add_class(dst_ctx, "ezcp-window");
    }
    if (gtk_style_context_has_class(src_ctx, "ezcp-bar-window")) {
        gtk_style_context_add_class(dst_ctx, "ezcp-bar-window");
    }

    g_object_ref(child);
    gtk_container_remove(GTK_CONTAINER(window), child);
    gtk_container_add(GTK_CONTAINER(offscreen), child);
    gtk_widget_show_all(offscreen);
    pump_gtk_events();

    int w = gtk_widget_get_allocated_width(offscreen);
    int h = gtk_widget_get_allocated_height(offscreen);
    if (w < 10) w = 420;
    if (h < 10) h = 200;

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w * 2, h * 2);
    cairo_surface_set_device_scale(surf, 2.0, 2.0);
    cairo_t *cr = cairo_create(surf);
    if (gtk_style_context_has_class(src_ctx, "ezcp-window")) {
        cairo_set_source_rgb(cr, 0x1C / 255.0, 0x1E / 255.0, 0x26 / 255.0);
        cairo_paint(cr);
    } else if (gtk_style_context_has_class(src_ctx, "ezcp-bar-window")) {
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
        cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
        cairo_paint(cr);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    }
    gtk_widget_draw(child, cr);
    cairo_destroy(cr);

    cairo_status_t st = cairo_surface_write_to_png(surf, path);
    cairo_surface_destroy(surf);

    gtk_container_remove(GTK_CONTAINER(offscreen), child);
    gtk_container_add(GTK_CONTAINER(window), child);
    g_object_unref(child);
    gtk_widget_destroy(offscreen);

    return (st == CAIRO_STATUS_SUCCESS) ? 0 : -1;
}

static GdkPixbuf *make_demo_desktop_pixbuf(int width, int height) {
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height);
    cairo_t *cr = cairo_create(surf);

    // Subtle dark wallpaper backdrop
    cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, width, height);
    cairo_pattern_add_color_stop_rgb(bg, 0.0, 0.09, 0.11, 0.17);
    cairo_pattern_add_color_stop_rgb(bg, 0.55, 0.12, 0.10, 0.20);
    cairo_pattern_add_color_stop_rgb(bg, 1.0, 0.07, 0.14, 0.19);
    cairo_set_source(cr, bg);
    cairo_paint(cr);
    cairo_pattern_destroy(bg);

    // Mock app window card on desktop
    double wx = 44.0, wy = 36.0, ww = width - 88.0, wh = height - 72.0;
    draw_rounded_rect(cr, wx, wy, ww, wh, 14.0);
    cairo_set_source_rgb(cr, 0.13, 0.15, 0.21);
    cairo_fill_preserve(cr);
    cairo_set_line_width(cr, 1.5);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.10);
    cairo_stroke(cr);

    // Mock window title bar
    cairo_set_source_rgb(cr, 0.16, 0.18, 0.25);
    draw_rounded_rect(cr, wx, wy, ww, 38.0, 14.0);
    cairo_fill(cr);
    cairo_rectangle(cr, wx, wy + 24.0, ww, 14.0);
    cairo_fill(cr);

    // Traffic light dots
    const double dot_rgb[3][3] = {{0.94, 0.27, 0.27}, {0.96, 0.62, 0.04}, {0.13, 0.77, 0.37}};
    for (int i = 0; i < 3; i++) {
        cairo_set_source_rgb(cr, dot_rgb[i][0], dot_rgb[i][1], dot_rgb[i][2]);
        cairo_arc(cr, wx + 22.0 + i * 18.0, wy + 19.0, 5.5, 0.0, 6.2831853);
        cairo_fill(cr);
    }
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12.0);
    cairo_set_source_rgb(cr, 0.72, 0.77, 0.88);
    cairo_move_to(cr, wx + 86.0, wy + 23.0);
    cairo_show_text(cr, "Design System Palette");

    // Color swatch tiles for the loupe to sample across
    const double tiles[6][3] = {
        {0.23, 0.51, 0.96}, // #3B82F6
        {0.93, 0.28, 0.60}, // #EC4899
        {0.06, 0.73, 0.51}, // #10B981
        {0.96, 0.62, 0.04}, // #F59E0B
        {0.55, 0.36, 0.96}, // #8B5CF6
        {0.02, 0.71, 0.83}, // #06B6D4
    };
    double pad = 28.0;
    double gap = 16.0;
    double tile_w = (ww - pad * 2.0 - gap * 2.0) / 3.0;
    double tile_h = 112.0;
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 3; col++) {
            int idx = row * 3 + col;
            double tx = wx + pad + col * (tile_w + gap);
            double ty = wy + 68.0 + row * (tile_h + gap);
            draw_rounded_rect(cr, tx, ty, tile_w, tile_h, 12.0);
            cairo_set_source_rgb(cr, tiles[idx][0], tiles[idx][1], tiles[idx][2]);
            cairo_fill(cr);
            // Lighter inner diagonal band so the zoomed pixel grid shows crisp edge transitions
            cairo_save(cr);
            draw_rounded_rect(cr, tx, ty, tile_w, tile_h, 12.0);
            cairo_clip(cr);
            cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.16);
            cairo_move_to(cr, tx, ty + tile_h * 0.65);
            cairo_line_to(cr, tx + tile_w, ty + tile_h * 0.18);
            cairo_line_to(cr, tx + tile_w, ty);
            cairo_line_to(cr, tx, ty);
            cairo_close_path(cr);
            cairo_fill(cr);
            cairo_restore(cr);
        }
    }

    // Bottom accent bar
    draw_rounded_rect(cr, wx + pad, wy + 324.0, ww - pad * 2.0, 62.0, 12.0);
    cairo_pattern_t *bar = cairo_pattern_create_linear(wx + pad, 0, wx + ww - pad, 0);
    cairo_pattern_add_color_stop_rgb(bar, 0.0, 0.23, 0.51, 0.96);
    cairo_pattern_add_color_stop_rgb(bar, 0.5, 0.55, 0.36, 0.96);
    cairo_pattern_add_color_stop_rgb(bar, 1.0, 0.93, 0.28, 0.60);
    cairo_set_source(cr, bar);
    cairo_fill(cr);
    cairo_pattern_destroy(bar);

    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 13.0);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.92);
    cairo_move_to(cr, wx + pad + 18.0, wy + 360.0);
    cairo_show_text(cr, "Scroll to zoom  •  Arrows nudge 1px  •  Click to pick");

    cairo_surface_flush(surf);
    GdkPixbuf *pix = gdk_pixbuf_get_from_surface(surf, 0, 0, width, height);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    return pix;
}

static int save_loupe_capture_2x(const char *path) {
    const int width = 800;
    const int height = 500;
    GdkPixbuf *demo = make_demo_desktop_pixbuf(width, height);
    if (!demo) return -1;

    GtkWidget *offscreen = gtk_offscreen_window_new();
    GtkWidget *area = gtk_drawing_area_new();
    gtk_widget_set_size_request(area, width, height);
    gtk_container_add(GTK_CONTAINER(offscreen), area);
    gtk_widget_show_all(offscreen);
    pump_gtk_events();

    LoupeState ls = {0};
    ls.shot = demo;
    ls.px_width = gdk_pixbuf_get_width(demo);
    ls.px_height = gdk_pixbuf_get_height(demo);
    ls.n_channels = gdk_pixbuf_get_n_channels(demo);
    ls.rowstride = gdk_pixbuf_get_rowstride(demo);
    ls.pixels = gdk_pixbuf_get_pixels(demo);
    // Aim right on the crisp diagonal transition inside the pink swatch
    ls.cursor_x = 398.0;
    ls.cursor_y = 148.0;
    ls.grid_radius = 5;

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width * 2, height * 2);
    cairo_surface_set_device_scale(surf, 2.0, 2.0);
    cairo_t *cr = cairo_create(surf);
    on_loupe_draw(area, cr, &ls);
    cairo_destroy(cr);

    cairo_status_t st = cairo_surface_write_to_png(surf, path);
    cairo_surface_destroy(surf);
    gtk_widget_destroy(offscreen);
    g_object_unref(demo);
    return (st == CAIRO_STATUS_SUCCESS) ? 0 : -1;
}

static int capture_product_screenshots(EditorState *es, const char *dir) {
    g_mkdir_with_parents(dir, 0755);

    const uint32_t demo_hist[8] = {
        0x3B82F6u, 0xEC4899u, 0x10B981u, 0xF59E0Bu,
        0x8B5CF6u, 0xEF4444u, 0x06B6D4u, 0x1E293Bu
    };
    es->history_count = 8;
    memcpy(es->history, demo_hist, sizeof(demo_hist));
    es->has_picked_any = TRUE;
    es->current_rgb = 0x3B82F6u;
    es->delay_secs = 3;

    editor_set_color(es, es->current_rgb, TRUE);
    editor_rebuild_history(es);
    bar_update_dot(es, es->current_rgb);
    bar_update_delay_button(es);
    gtk_label_set_text(GTK_LABEL(es->bar_status_label), "Switch to any app, then Pick");

    char *p_editor = g_build_filename(dir, "color-editor.png", NULL);
    char *p_bar = g_build_filename(dir, "floating-pick-bar.png", NULL);
    char *p_loupe = g_build_filename(dir, "magnifier-loupe.png", NULL);

    int rc = 0;
    rc |= save_widget_png_2x(es->window, p_editor);
    rc |= save_widget_png_2x(es->bar_window, p_bar);
    rc |= save_loupe_capture_2x(p_loupe);

    g_free(p_editor);
    g_free(p_bar);
    g_free(p_loupe);
    return rc;
}

/* -------------------------------------------------------------------------- */
/* Public C Entry Points called by Blood                                      */
/* -------------------------------------------------------------------------- */

int32_t ezcp_native_pick_once(int32_t use_loupe, int32_t delay_secs, uint32_t *out_rgb) {
    if (!out_rgb) return -1;
    if (delay_secs > 0) {
        if (delay_secs > 30) delay_secs = 30;
        g_usleep((gulong)delay_secs * G_USEC_PER_SEC);
    }
    int argc = 0;
    char **argv = NULL;
    if (!gtk_init_check(&argc, &argv)) {
        // Wayland portal pick can still run without a GTK display when not forcing loupe.
        if (!use_loupe && portal_pick_color(out_rgb) == 0) {
            return 0;
        }
        return -1;
    }
    return pick_color_smart(use_loupe != 0, out_rgb);
}

int32_t ezcp_native_run(
    int32_t start_mode,
    int32_t delay_secs,
    const uint32_t *init_ptr,
    size_t init_len,
    uint32_t *out_ptr,
    size_t out_len,
    uint32_t *out_count
) {
    int argc = 0;
    char **argv = NULL;
    if (!gtk_init_check(&argc, &argv)) {
        fprintf(stderr, "ez-color-picker: failed to initialize GTK display\n");
        return -1;
    }

    configure_default_icon();

    EditorState es;
    memset(&es, 0, sizeof(es));
    es.current_rgb = EZCP_DEFAULT_COLOR;
    es.delay_secs = (delay_secs >= 0 && delay_secs <= 30) ? delay_secs : 0;

    if (init_ptr && init_len > 0) {
        size_t copy_n = init_len < EZCP_MAX_HISTORY ? init_len : EZCP_MAX_HISTORY;
        for (size_t i = 0; i < copy_n; i++) {
            es.history[i] = init_ptr[i] & 0xFFFFFFu;
        }
        es.history_count = (uint32_t)copy_n;
        es.current_rgb = es.history[0];
    }

    build_editor_window(&es);
    build_pick_bar_window(&es);

    const char *capture_dir = g_getenv("EZCP_CAPTURE_DIR");
    if (capture_dir && capture_dir[0] != '\0') {
        int cap_rc = capture_product_screenshots(&es, capture_dir);
        if (es.bar_dot_provider) g_object_unref(es.bar_dot_provider);
        for (uint32_t i = 0; i < EZCP_SHADE_COUNT; i++) {
            if (es.shade_providers[i]) g_object_unref(es.shade_providers[i]);
        }
        return (cap_rc == 0) ? 0 : -1;
    }

    init_tray_indicator(&es);
    editor_set_color(&es, es.current_rgb, TRUE);
    editor_rebuild_history(&es);

    if (start_mode == EZCP_MODE_FLOATING_BAR) {
        show_floating_bar(&es, "Switch to any app, then Pick");
    } else if (start_mode == EZCP_MODE_EDITOR) {
        show_editor_window(&es);
    } else if (start_mode == EZCP_MODE_PICK_NOW || start_mode == EZCP_MODE_LOUPE_NOW) {
        gboolean force_loupe = (start_mode == EZCP_MODE_LOUPE_NOW);
        if (es.delay_secs > 0) {
            show_floating_bar(&es, "Switch to target app...");
            schedule_pick(&es, force_loupe, es.delay_secs, FALSE);
        } else {
            schedule_pick(&es, force_loupe, 0, FALSE);
        }
    } else {
        show_floating_bar(&es, "Switch to any app, then Pick");
    }

    gtk_main();

    cancel_pending_pick_timers(&es);
    if (es.toast_timer_id != 0) {
        g_source_remove(es.toast_timer_id);
        es.toast_timer_id = 0;
    }
    teardown_tray_indicator(&es);
    if (es.bar_dot_provider) {
        g_object_unref(es.bar_dot_provider);
        es.bar_dot_provider = NULL;
    }
    for (uint32_t i = 0; i < EZCP_SHADE_COUNT; i++) {
        if (es.shade_providers[i]) {
            g_object_unref(es.shade_providers[i]);
            es.shade_providers[i] = NULL;
        }
    }

    if (out_ptr && out_count) {
        size_t n = es.history_count < out_len ? es.history_count : out_len;
        for (size_t i = 0; i < n; i++) out_ptr[i] = es.history[i];
        *out_count = (uint32_t)n;
    }
    return 0;
}
