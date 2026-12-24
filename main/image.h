#pragma once
#include "config.h"
#include "http.h"
/* What every power profile remembers about the frame on the panel. low_power
 * keeps this in RTC RAM so it survives timer deep sleep; a zeroed state means
 * the panel contents are unknown. */
typedef struct {
    char url[512];
    nf_validator validator;
    uint8_t digest[32];
    bool shown;
} nf_image_state;
typedef enum {
    NF_IMAGE_FAILED,        /* fetch failed or body rejected; nothing drawn */
    NF_IMAGE_UNCHANGED,     /* 304, or a 200 whose body matches the panel */
    NF_IMAGE_RENDERED,
    NF_IMAGE_RENDER_FAILED, /* panel was driven but the render failed */
} nf_image_result;
/* Fetches c->image_url into frame (NF_FRAME_SIZE bytes, any memory) and renders
 * it only when it differs from the frame already shown, using the soft
 * transition when enabled and the previous frame is known. */
nf_image_result nf_image_update(nf_image_state *s, const nf_config *c, uint8_t *frame);
