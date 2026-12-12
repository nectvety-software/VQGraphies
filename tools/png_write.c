/**
 * @file png_write.c
 * @brief Minimal PNG writer: RGB888 in, PNG out, zlib-compressed IDAT.
 */

#include "png_write.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

/*============================================================================
 * CRC-32 (PNG chunk checksum)
 *===========================================================================*/

static uint32_t crc_table[256];
static bool     crc_ready;

static void crc_init(void)
{
    if(crc_ready) return;
    for(uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for(int k = 0; k < 8; k++) {
            c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
        crc_table[n] = c;
    }
    crc_ready = true;
}

static uint32_t crc_update(uint32_t crc, const uint8_t * buf, size_t len)
{
    crc_init();
    uint32_t c = crc ^ 0xFFFFFFFFu;
    for(size_t i = 0; i < len; i++) {
        c = crc_table[(c ^ buf[i]) & 0xFF] ^ (c >> 8);
    }
    return c ^ 0xFFFFFFFFu;
}

/*============================================================================
 * BIG-ENDIAN HELPERS
 *===========================================================================*/

static void put32(uint8_t * p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}

static bool write_chunk(FILE * f, const char * type, const uint8_t * data, uint32_t len)
{
    uint8_t hdr[8];
    put32(hdr, len);
    memcpy(hdr + 4, type, 4);

    if(fwrite(hdr, 1, 8, f) != 8) return false;

    if(len && data) {
        if(fwrite(data, 1, len, f) != len) return false;
    }

    uint8_t crcbuf[4];
    uint32_t crc = crc_update(0, (const uint8_t *)type, 4);
    if(len && data) crc = crc_update(crc, data, len);
    put32(crcbuf, crc);

    return fwrite(crcbuf, 1, 4, f) == 4;
}

/*============================================================================
 * PUBLIC
 *===========================================================================*/

bool png_write_rgb(const char * path, const uint8_t * rgb, int w, int h)
{
    if(!path || !rgb || w <= 0 || h <= 0) return false;

    FILE * f = fopen(path, "wb");
    if(!f) return false;

    /* Signature */
    static const uint8_t sig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    if(fwrite(sig, 1, 8, f) != 8) { fclose(f); return false; }

    /* IHDR: 8-bit, colour type 2 (truecolour) */
    uint8_t ihdr[13];
    put32(ihdr + 0, (uint32_t)w);
    put32(ihdr + 4, (uint32_t)h);
    ihdr[8]  = 8;   /* bit depth  */
    ihdr[9]  = 2;   /* colour type: RGB */
    ihdr[10] = 0;   /* compression: deflate */
    ihdr[11] = 0;   /* filter: adaptive */
    ihdr[12] = 0;   /* interlace: none */

    if(!write_chunk(f, "IHDR", ihdr, 13)) { fclose(f); return false; }

    /* Raw scanlines with filter byte 0 (None). */
    size_t stride  = (size_t)w * 3;
    size_t raw_len = (stride + 1) * (size_t)h;

    uint8_t * raw = (uint8_t *)malloc(raw_len);
    if(!raw) { fclose(f); return false; }

    for(int y = 0; y < h; y++) {
        uint8_t * row = raw + (stride + 1) * (size_t)y;
        row[0] = 0;
        memcpy(row + 1, rgb + stride * (size_t)y, stride);
    }

    /* Compress. */
    uLongf comp_len = compressBound((uLong)raw_len);
    uint8_t * comp  = (uint8_t *)malloc(comp_len);
    if(!comp) { free(raw); fclose(f); return false; }

    if(compress2(comp, &comp_len, raw, (uLong)raw_len, 6) != Z_OK) {
        free(raw);
        free(comp);
        fclose(f);
        return false;
    }

    bool ok = write_chunk(f, "IDAT", comp, (uint32_t)comp_len);
    if(ok) ok = write_chunk(f, "IEND", NULL, 0);

    free(raw);
    free(comp);

    if(fclose(f) != 0) ok = false;

    return ok;
}
