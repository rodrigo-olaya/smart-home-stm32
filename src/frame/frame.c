#include "frame.h"
#include "../scanner/scanner.h"

int frameEncodeBarcode(uint8_t *out, const uint8_t *data, uint8_t len) {
    if (len > MAX_CODE_LEN) {
        return -1;
    }
    else if (len == 0) {
        return -1;
    }

    out[0] = 0xAA;
    out[1] = 0x03;
    out[2] = len;

    for (int i = 0; i < len; i++) {
        out[i+3] = data[i];
    }

    return len+3;
}
