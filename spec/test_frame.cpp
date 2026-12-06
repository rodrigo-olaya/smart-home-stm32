#include <cstring>
#include "CppUTest/TestHarness.h"

extern "C" {
#include "frame/frame.h"
}

// Encodes a scanned barcode as a frame for the Pi: AA, id, len, data...
//   id  = 0x03 (scanner), len = number of data bytes only, no checksum.
// The frame is built into a caller-supplied buffer, so nothing here touches a UART.
// Returns the frame length in bytes, or -1 for a barcode that can't be sent
// (empty, or longer than FRAME_MAX_DATA); in that case out is left untouched.
//
// A 0xEE fill before every test lets us see exactly how far the encoder wrote.
static const uint8_t FILL = 0xEE;
static const char *UPC = "036000291452";   // 12 digits, starts with 0

TEST_GROUP(FrameEncoder) {
    uint8_t out[300];
    int frameLen;

    void setup() {
        memset(out, FILL, sizeof out);
        frameLen = 0;
    }

    // True if the first n bytes of out are still the fill pattern (nothing was written)
    bool untouched(int n) {
        for (int i = 0; i < n; i++) {
            if (out[i] != FILL) return false;
        }
        return true;
    }

    void encode(const char *code) {
        frameLen = frameEncodeBarcode(out, (const uint8_t *)code, (uint8_t)strlen(code));
    }
};

// ---------------------------------------------------------------- Established by the existing protocol

// Every frame on the Pi link starts with 0xAA (heartbeat and sonar already do)
TEST(FrameEncoder, starts_with_the_start_byte) {
    encode(UPC);

    BYTES_EQUAL(0xAA, out[0]);
}

// The data bytes are the ASCII digits themselves, right after AA, id, len
TEST(FrameEncoder, data_is_the_ascii_digits_after_the_three_header_bytes) {
    encode(UPC);

    MEMCMP_EQUAL(UPC, &out[3], 12);
}

// A leading zero is the character '0' (0x30), not a number that could be dropped
TEST(FrameEncoder, keeps_the_leading_zero) {
    encode(UPC);

    BYTES_EQUAL('0', out[3]);
}

// Nothing may be written past the frame the function says it built
TEST(FrameEncoder, writes_nothing_past_the_reported_frame_length) {
    encode(UPC);

    for (int i = frameLen; i < (int)sizeof out; i++) {
        BYTES_EQUAL(FILL, out[i]);
    }
}

// ---------------------------------------------------------------- Your decisions

// Heartbeat is 0x01 and sonar is 0x02. The orchestrator routes on this byte.
TEST(FrameEncoder, uses_the_scanner_device_id) {
    encode(UPC);

    BYTES_EQUAL(0x03, out[1]);
}

// The length byte counts the data bytes only (the three header bytes are not included)
TEST(FrameEncoder, length_byte_counts_only_the_data) {
    encode(UPC);

    BYTES_EQUAL(12, out[2]);
}

// The function reports how many bytes of out are the frame: 3 header + 12 data, no checksum
TEST(FrameEncoder, reports_the_total_frame_length) {
    encode(UPC);

    LONGS_EQUAL(15, frameLen);
}

// Shortest realistic input
TEST(FrameEncoder, encodes_a_single_digit_code) {
    encode("7");

    LONGS_EQUAL(4, frameLen);
    BYTES_EQUAL(1, out[2]);
    BYTES_EQUAL('7', out[3]);
}

// An empty code can't be a real scan: refused, with nothing written
TEST(FrameEncoder, rejects_an_empty_code) {
    encode("");

    LONGS_EQUAL(-1, frameLen);
    CHECK(untouched(4));
}

// FRAME_MAX_DATA is the longest code allowed; one more is refused, with nothing written
TEST(FrameEncoder, rejects_a_code_longer_than_the_maximum) {
    static char tooLong[FRAME_MAX_DATA + 2];
    memset(tooLong, '1', FRAME_MAX_DATA + 1);
    tooLong[FRAME_MAX_DATA + 1] = '\0';

    encode(tooLong);

    LONGS_EQUAL(-1, frameLen);
    CHECK(untouched(FRAME_MAX_DATA + 4));
}

// The longest allowed code must still fit exactly
TEST(FrameEncoder, encodes_a_code_of_exactly_the_maximum_length) {
    static char longest[FRAME_MAX_DATA + 1];
    memset(longest, '1', FRAME_MAX_DATA);
    longest[FRAME_MAX_DATA] = '\0';

    encode(longest);

    LONGS_EQUAL(FRAME_MAX_DATA + 3, frameLen);
    BYTES_EQUAL(FRAME_MAX_DATA, out[2]);
    MEMCMP_EQUAL(longest, &out[3], FRAME_MAX_DATA);
}
