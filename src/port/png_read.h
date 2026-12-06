/* png_read.h -- a PNG file's pixels, read without a library: OpenCol's own small pictures (the
 * action cursors, src/port/cursors/). Every colour type at 8 bits a sample or fewer (palette with
 * its tRNS, grey, grey + alpha, RGB, RGBA); no interlacing, no 16-bit samples. */
#ifndef PORT_PNG_READ_H
#define PORT_PNG_READ_H
#include <stddef.h>
#include <stdint.h>
#include <vector>

/* the picture as RGBA, 4 bytes a pixel, row after row; false (and why, in *why) when the file is
 * not a PNG this reader can read */
bool png_read_rgba(const uint8_t *data, size_t size, int *w, int *h, std::vector<uint8_t> &rgba,
                   const char **why);
#endif
