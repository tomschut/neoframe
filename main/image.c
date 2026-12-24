#include "image.h"
#include "panel.h"
#include "esp_log.h"
#include "mbedtls/sha256.h"
#include <string.h>
#include <time.h>

static const char *TAG="neoframe-image";
static bool panel_ready;
/* Hardware SHA reads its input by DMA, and IDF 4.4 requires PSRAM DMA buffers
 * to be 16-byte aligned; a frame from heap_caps_malloc is not, and the driver
 * busy-waits without a timeout. Hash through an internal bounce buffer. */
static void digest(const uint8_t *frame, uint8_t out[32]) {
    uint8_t chunk[1024];
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx); mbedtls_sha256_starts_ret(&ctx,0);
    for (size_t i=0; i<NF_FRAME_SIZE; i+=sizeof(chunk)) {
        size_t n=NF_FRAME_SIZE-i<sizeof(chunk) ? NF_FRAME_SIZE-i : sizeof(chunk);
        memcpy(chunk,frame+i,n);
        mbedtls_sha256_update_ret(&ctx,chunk,n);
    }
    mbedtls_sha256_finish_ret(&ctx,out); mbedtls_sha256_free(&ctx);
}
nf_image_result nf_image_update(nf_image_state *s, const nf_config *c, uint8_t *frame) {
    if (strcmp(s->url,c->image_url)) {
        /* A different URL says nothing about what the panel shows. */
        memset(&s->validator,0,sizeof(s->validator));
        strcpy(s->url,c->image_url);
    }
    size_t n=0; int status=0; nf_validator received; esp_err_t e;
    /* TLS certificate dates require SNTP; HTTP can run before sync. */
    if (!strncmp(c->image_url,"https://",8) && time(NULL)<1700000000) e=ESP_ERR_INVALID_STATE;
    else e=nf_fetch(c->image_url,s->shown ? &s->validator : NULL,frame,NF_FRAME_SIZE,&n,&status,&received,60000);
    if (e==ESP_OK && status==304) { ESP_LOGI(TAG,"Image unchanged (304); render skipped"); return NF_IMAGE_UNCHANGED; }
    if (e!=ESP_OK || status!=200 || !nf_pixels_valid(frame,n)) {
        ESP_LOGW(TAG,"Image fetch rejected: %s, HTTP %d, bytes %u",esp_err_to_name(e),status,(unsigned)n);
        return NF_IMAGE_FAILED;
    }
    /* Some servers ignore conditional requests; compare the body itself. */
    uint8_t d[sizeof(s->digest)];
    digest(frame,d);
    if (s->shown && !memcmp(d,s->digest,sizeof(d))) {
        s->validator=received;
        ESP_LOGI(TAG,"Image body unchanged; render skipped");
        return NF_IMAGE_UNCHANGED;
    }
    if (!panel_ready) panel_ready=nf_panel_init()==ESP_OK;
    e=!panel_ready ? ESP_ERR_INVALID_STATE :
        s->shown && c->soft_transition ? nf_panel_render_bloom(frame) : nf_panel_render(frame);
    if (e!=ESP_OK) {
        ESP_LOGE(TAG,"Panel failed: %s; validator retained",esp_err_to_name(e));
        return NF_IMAGE_RENDER_FAILED;
    }
    memcpy(s->digest,d,sizeof(d)); s->validator=received; s->shown=true;
    ESP_LOGI(TAG,"Frame rendered successfully");
    return NF_IMAGE_RENDERED;
}
