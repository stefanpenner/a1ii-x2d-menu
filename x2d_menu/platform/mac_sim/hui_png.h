#ifndef HUI_PNG_H
#define HUI_PNG_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

static void hui_png_put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8)  & 0xFFu);
    p[3] = (uint8_t)( v        & 0xFFu);
}

static bool hui_png_write_chunk(FILE *fp, const char type[4], const uint8_t *data, uint32_t len) {
    uint8_t hdr[8];
    hui_png_put_be32(hdr, len);
    hdr[4] = (uint8_t)type[0];
    hdr[5] = (uint8_t)type[1];
    hdr[6] = (uint8_t)type[2];
    hdr[7] = (uint8_t)type[3];

    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, hdr + 4, 4);
    if (len > 0 && data) {
        crc = crc32(crc, data, len);
    }

    uint8_t crc_be[4];
    hui_png_put_be32(crc_be, (uint32_t)crc);

    if (fwrite(hdr, 1, 8, fp) != 8) return false;
    if (len > 0 && data && fwrite(data, 1, len, fp) != len) return false;
    if (fwrite(crc_be, 1, 4, fp) != 4) return false;
    return true;
}

/* Write an ARGB8888 (0xAARRGGBB) framebuffer as a crisp 24-bit RGB PNG */
static bool hui_write_png_argb8888(const char *path, const uint32_t *fb, int w, int h) {
    if (!path || !fb || w <= 0 || h <= 0) return false;

    size_t row_bytes = 1 + (size_t)w * 3;
    size_t raw_size = row_bytes * (size_t)h;
    uint8_t *raw = (uint8_t *)malloc(raw_size);
    if (!raw) return false;

    for (int y = 0; y < h; ++y) {
        uint8_t *dst = raw + (size_t)y * row_bytes;
        dst[0] = 0; /* Filter type 0 (None) */
        const uint32_t *src = fb + (size_t)y * (size_t)w;
        for (int x = 0; x < w; ++x) {
            uint32_t px = src[x];
            dst[1 + x * 3 + 0] = (uint8_t)((px >> 16) & 0xFFu); /* R */
            dst[1 + x * 3 + 1] = (uint8_t)((px >> 8)  & 0xFFu); /* G */
            dst[1 + x * 3 + 2] = (uint8_t)( px        & 0xFFu); /* B */
        }
    }

    uLongf comp_cap = compressBound((uLong)raw_size);
    uint8_t *comp = (uint8_t *)malloc(comp_cap);
    if (!comp) {
        free(raw);
        return false;
    }

    int zrc = compress2(comp, &comp_cap, raw, (uLong)raw_size, Z_BEST_SPEED);
    free(raw);
    if (zrc != Z_OK) {
        free(comp);
        return false;
    }

    FILE *fp = fopen(path, "wb");
    if (!fp) {
        free(comp);
        return false;
    }

    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    bool ok = (fwrite(sig, 1, 8, fp) == 8);

    uint8_t ihdr[13];
    hui_png_put_be32(ihdr + 0, (uint32_t)w);
    hui_png_put_be32(ihdr + 4, (uint32_t)h);
    ihdr[8]  = 8; /* bit depth */
    ihdr[9]  = 2; /* RGB */
    ihdr[10] = 0; /* deflate */
    ihdr[11] = 0; /* filter */
    ihdr[12] = 0; /* interlace */

    if (ok) ok = hui_png_write_chunk(fp, "IHDR", ihdr, 13);
    if (ok) ok = hui_png_write_chunk(fp, "IDAT", comp, (uint32_t)comp_cap);
    if (ok) ok = hui_png_write_chunk(fp, "IEND", NULL, 0);

    fclose(fp);
    free(comp);
    return ok;
}

#endif /* HUI_PNG_H */
