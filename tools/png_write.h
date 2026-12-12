/**
 * @file png_write.h
 * @brief Minimal PNG writer (RGB888) used by the headless demo harness.
 */

#ifndef PNG_WRITE_H
#define PNG_WRITE_H

#include <stdint.h>
#include <stdbool.h>

/**
 * Write an RGB888 image to a PNG file.
 * @param path    destination path
 * @param rgb     pixel data, rows top-to-bottom, 3 bytes per pixel
 * @param w       width in pixels
 * @param h       height in pixels
 * @return true on success
 */
bool png_write_rgb(const char * path, const uint8_t * rgb, int w, int h);

#endif /* PNG_WRITE_H */
