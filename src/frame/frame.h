#pragma once
#include <stdint.h>

#define FRAME_MAX_DATA 48

// Builds AA, id, len, data... into out. Returns the frame length,
// or -1 if the code is empty or longer than FRAME_MAX_DATA (out is left untouched).
int frameEncodeBarcode(uint8_t *out, const uint8_t *data, uint8_t len);
