#ifndef EZCP_UI_BRIDGE_H
#define EZCP_UI_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Format IDs implemented by Blood (src/bridge.blood)
#define EZCP_FMT_HEX   0u
#define EZCP_FMT_RGB   1u
#define EZCP_FMT_HSL   2u
#define EZCP_FMT_HSV   3u
#define EZCP_FMT_CMYK  4u
#define EZCP_FMT_FLOAT 5u
#define EZCP_FMT_COUNT 6u

#define EZCP_MAX_HISTORY 16u
#define EZCP_SHADE_COUNT 5u

// Start modes passed from Blood main()
#define EZCP_MODE_FLOATING_BAR 0
#define EZCP_MODE_EDITOR       1
#define EZCP_MODE_PICK_NOW     2
#define EZCP_MODE_LOUPE_NOW    3

// Exported by Blood (@export in src/bridge.blood)
uint32_t ezcp_format_color(uint32_t packed_rgb, uint32_t fmt_id, uint8_t *out_ptr, size_t out_len);
uint32_t ezcp_compute_shades(uint32_t packed_rgb, uint32_t *out_ptr, size_t out_len);
int32_t ezcp_is_light(uint32_t packed_rgb);
int32_t ezcp_parse_hex(const uint8_t *in_ptr, size_t in_len, uint32_t *out_rgb);

// Implemented in native/ui_bridge.c and called from Blood via extern service NativeUi
int32_t ezcp_native_pick_once(int32_t use_loupe, int32_t delay_secs, uint32_t *out_rgb);
int32_t ezcp_native_run(
    int32_t start_mode,
    int32_t delay_secs,
    const uint32_t *init_ptr,
    size_t init_len,
    uint32_t *out_ptr,
    size_t out_len,
    uint32_t *out_count
);

#ifdef __cplusplus
}
#endif

#endif
