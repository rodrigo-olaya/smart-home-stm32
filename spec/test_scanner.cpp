#include "CppUTest/TestHarness.h"
#include "fake_scanner_io.h"

extern "C" {
#include "scanner/scanner.h"
}

// The GM65's 7-byte answer to the start-scan command
static const uint8_t ACK[] = {0x02, 0x00, 0x00, 0x01, 0x00, 0x33, 0x31};

TEST_GROUP(Scanner) {
    uint32_t now;
    uint8_t present;

    void setup() {
        now = 1000;
        present = 0;
        fakeReset();
        scannerInit();
    }

    // Let time pass, calling the module once per millisecond like a main loop
    void advance(uint32_t ms) {
        for (uint32_t i = 0; i < ms; i++) {
            now++;
            scannerUpdate(present, now);
        }
    }

    void itemArrives() { present = 1; advance(1); }
    void itemLeaves()  { present = 0; advance(1); }

    // Bytes from the GM65, delivered back to back
    void receive(const char *text) {
        while (*text) scannerOnByte((uint8_t)*text++, now);
        advance(1);
    }

    void receiveAck() {
        for (uint8_t b : ACK) scannerOnByte(b, now);
        advance(1);
    }

    // Item shows up and the GM65 accepts the command
    void startListening() {
        itemArrives();
        receiveAck();
    }

    // Stop on the exact millisecond the error is signalled, before Idle can act
    void runUntilError() {
        uint32_t limit = (SCANNER_MAX_RETRIES + 2) * (SCANNER_ACK_TIMEOUT_MS + 1);
        while (limit-- && fakeErrorCount() == 0) advance(1);
    }

    // One full read while listening, then the ack for the re-trigger
    void readAndRearm(const char *code) {
        receive(code);
        receive("\r");
        receiveAck();
    }
};

// ---------------------------------------------------------------- Idle

// Nothing in front of the sonar means the scanner is left alone
TEST(Scanner, stays_idle_while_no_item_is_present) {
    advance(SCANNER_LISTEN_TIMEOUT_MS * 2);

    LONGS_EQUAL(0, fakeTriggerCount());
    LONGS_EQUAL(0, fakeBarcodeCount());
    LONGS_EQUAL(0, fakeErrorCount());
}

// Presence starts a scan right away, with no hold time
TEST(Scanner, triggers_once_as_soon_as_item_arrives) {
    itemArrives();

    LONGS_EQUAL(1, fakeTriggerCount());
}

// Bytes that arrive when no scan was asked for are not a barcode
TEST(Scanner, ignores_bytes_while_idle) {
    receive("012345\r");
    advance(SCANNER_END_SILENCE_MS + 1);

    LONGS_EQUAL(0, fakeBarcodeCount());
}

// ---------------------------------------------------------------- ACK and retries

// The module waits for the ack and does not resend early
TEST(Scanner, does_not_resend_before_ack_timeout) {
    itemArrives();
    advance(SCANNER_ACK_TIMEOUT_MS - 1);

    LONGS_EQUAL(1, fakeTriggerCount());
}

TEST(Scanner, resends_trigger_when_ack_times_out) {
    itemArrives();
    advance(SCANNER_ACK_TIMEOUT_MS + 1);

    LONGS_EQUAL(2, fakeTriggerCount());
}

// A reply of the wrong shape counts the same as no reply
TEST(Scanner, resends_trigger_when_ack_is_garbage) {
    itemArrives();
    receive("garbage");
    advance(SCANNER_ACK_TIMEOUT_MS);

    LONGS_EQUAL(2, fakeTriggerCount());
    LONGS_EQUAL(0, fakeBarcodeCount());
}

// The ack is protocol traffic and must never reach the Pi
TEST(Scanner, ack_is_not_reported_as_a_barcode) {
    startListening();
    advance(SCANNER_END_SILENCE_MS + 1);

    LONGS_EQUAL(0, fakeBarcodeCount());
}

// First attempt plus SCANNER_MAX_RETRIES retries, then the user is told
TEST(Scanner, signals_error_after_all_retries_fail) {
    itemArrives();
    runUntilError();

    LONGS_EQUAL(1 + SCANNER_MAX_RETRIES, fakeTriggerCount());
    LONGS_EQUAL(1, fakeErrorCount());
}

// Error goes to Idle, and Idle sees the item, so a new attempt starts
TEST(Scanner, starts_over_after_error_if_item_still_present) {
    itemArrives();
    runUntilError();
    advance(2);

    LONGS_EQUAL(2 + SCANNER_MAX_RETRIES, fakeTriggerCount());
}

// Error falls back to Idle, so there is nothing more to do once the item is gone
TEST(Scanner, returns_to_idle_after_error) {
    itemArrives();
    runUntilError();
    itemLeaves();
    int triggersSoFar = fakeTriggerCount();
    advance(SCANNER_LISTEN_TIMEOUT_MS * 2);

    LONGS_EQUAL(triggersSoFar, fakeTriggerCount());
}

// ...and a new item gets a fresh attempt, no reset needed
TEST(Scanner, tries_again_for_the_next_item_after_error) {
    itemArrives();
    runUntilError();
    itemLeaves();
    int triggersSoFar = fakeTriggerCount();
    itemArrives();

    LONGS_EQUAL(triggersSoFar + 1, fakeTriggerCount());
}

// Old failures must not eat into a later scan's retries
TEST(Scanner, good_ack_resets_the_retry_count) {
    itemArrives();
    for (int i = 0; i < SCANNER_MAX_RETRIES; i++) advance(SCANNER_ACK_TIMEOUT_MS + 1);
    receiveAck();
    receive("111\r");   // read succeeds, module re-triggers
    for (int i = 0; i < SCANNER_MAX_RETRIES; i++) advance(SCANNER_ACK_TIMEOUT_MS + 1);

    LONGS_EQUAL(0, fakeErrorCount());
}

// ---------------------------------------------------------------- Listening

TEST(Scanner, does_not_retrigger_before_listen_timeout) {
    startListening();
    advance(SCANNER_LISTEN_TIMEOUT_MS - 2);

    LONGS_EQUAL(1, fakeTriggerCount());
}

// The GM65 gave up silently, but the item is still there: keep trying
TEST(Scanner, retriggers_after_long_silence_while_item_present) {
    startListening();
    advance(SCANNER_LISTEN_TIMEOUT_MS + 1);

    LONGS_EQUAL(2, fakeTriggerCount());
    LONGS_EQUAL(0, fakeErrorCount());
}

TEST(Scanner, stops_when_item_leaves_while_listening) {
    startListening();
    itemLeaves();
    advance(SCANNER_LISTEN_TIMEOUT_MS * 2);

    LONGS_EQUAL(1, fakeTriggerCount());
    LONGS_EQUAL(0, fakeErrorCount());
}

// ---------------------------------------------------------------- Reading

TEST(Scanner, sends_barcode_ended_by_carriage_return) {
    startListening();
    receive("012345678905\r");

    LONGS_EQUAL(1, fakeBarcodeCount());
    STRCMP_EQUAL("012345678905", fakeBarcode(0));
}

TEST(Scanner, sends_barcode_ended_by_line_feed) {
    startListening();
    receive("012345678905\n");

    LONGS_EQUAL(1, fakeBarcodeCount());
    STRCMP_EQUAL("012345678905", fakeBarcode(0));
}

// The second terminator byte must not produce a second, empty barcode
TEST(Scanner, treats_crlf_as_one_terminator) {
    startListening();
    receive("012345\r\n");
    advance(SCANNER_END_SILENCE_MS + 1);

    LONGS_EQUAL(1, fakeBarcodeCount());
    STRCMP_EQUAL("012345", fakeBarcode(0));
}

TEST(Scanner, sends_barcode_ended_by_silence) {
    startListening();
    receive("012345");
    advance(SCANNER_END_SILENCE_MS + 1);

    LONGS_EQUAL(1, fakeBarcodeCount());
    STRCMP_EQUAL("012345", fakeBarcode(0));
}

// Bytes trickle in, so a short gap is not the end of the code
TEST(Scanner, joins_pieces_separated_by_a_short_gap) {
    startListening();
    receive("0123");
    advance(SCANNER_END_SILENCE_MS / 2);
    LONGS_EQUAL(0, fakeBarcodeCount());
    receive("45\r");

    LONGS_EQUAL(1, fakeBarcodeCount());
    STRCMP_EQUAL("012345", fakeBarcode(0));
}

// Reading does not check presence: data already flowing is still delivered
TEST(Scanner, finishes_a_read_even_if_item_leaves_midway) {
    startListening();
    receive("0123");
    itemLeaves();
    receive("45\r");

    LONGS_EQUAL(1, fakeBarcodeCount());
    STRCMP_EQUAL("012345", fakeBarcode(0));
    LONGS_EQUAL(1, fakeTriggerCount());
}

// ---------------------------------------------------------------- After a read, and duplicates

TEST(Scanner, retriggers_after_successful_read_while_item_present) {
    startListening();
    receive("111\r");

    LONGS_EQUAL(2, fakeTriggerCount());
}

TEST(Scanner, ignores_same_barcode_while_item_stays) {
    startListening();
    readAndRearm("111");
    readAndRearm("111");

    LONGS_EQUAL(1, fakeBarcodeCount());
}

// An ignored duplicate must not stall the loop
TEST(Scanner, keeps_triggering_after_ignoring_a_duplicate) {
    startListening();
    readAndRearm("111");
    receive("111\r");

    LONGS_EQUAL(3, fakeTriggerCount());
}

// Swapping items without leaving the sonar window
TEST(Scanner, sends_a_different_barcode_without_item_leaving) {
    startListening();
    readAndRearm("111");
    readAndRearm("222");
    readAndRearm("333");

    LONGS_EQUAL(3, fakeBarcodeCount());
    STRCMP_EQUAL("111", fakeBarcode(0));
    STRCMP_EQUAL("222", fakeBarcode(1));
    STRCMP_EQUAL("333", fakeBarcode(2));
}

// Only the previous code is remembered, not every code seen
TEST(Scanner, sends_a_code_again_after_a_different_one) {
    startListening();
    readAndRearm("111");
    readAndRearm("222");
    readAndRearm("111");

    LONGS_EQUAL(3, fakeBarcodeCount());
}

// A shared prefix is not a match
TEST(Scanner, does_not_confuse_a_longer_code_with_its_prefix) {
    startListening();
    readAndRearm("1234");
    readAndRearm("123");

    LONGS_EQUAL(2, fakeBarcodeCount());
}

TEST(Scanner, sends_same_barcode_again_after_item_leaves) {
    startListening();
    readAndRearm("111");
    itemLeaves();
    startListening();
    receive("111\r");

    LONGS_EQUAL(2, fakeBarcodeCount());
}

// The item left during the read, so the next one is a new item
TEST(Scanner, forgets_barcode_when_item_left_during_the_read) {
    startListening();
    receive("11");
    itemLeaves();
    receive("1\r");
    advance(1);
    startListening();
    receive("111\r");

    LONGS_EQUAL(2, fakeBarcodeCount());
}

// ---------------------------------------------------------------- Clock

// The millisecond counter wraps after ~49 days; timeouts must survive it
TEST(Scanner, ack_timeout_survives_clock_rollover) {
    now = UINT32_MAX - SCANNER_ACK_TIMEOUT_MS / 2;
    itemArrives();
    advance(SCANNER_ACK_TIMEOUT_MS - 1);
    LONGS_EQUAL(1, fakeTriggerCount());
    advance(2);

    LONGS_EQUAL(2, fakeTriggerCount());
}
