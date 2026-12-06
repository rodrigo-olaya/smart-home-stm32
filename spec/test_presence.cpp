#include "CppUTest/TestHarness.h"

extern "C" {
#include "presence/presence.h"
}

// Turns raw sonar readings (centimetres, 0 = no echo) into a steady "is something there?".
// presenceUpdate() is called once per reading and returns 1 while an item is present.
// It reports the LEVEL (present or not), not edges; the scanner state machine handles edges.
//
// Your constants decide the numbers; these tests only use them:
//   PRESENCE_MAX_CM       farthest distance that counts as "in the scan window"
//   PRESENCE_ENTER_COUNT  consecutive in-window readings needed to become present
//   PRESENCE_EXIT_COUNT   consecutive out-of-window readings needed to stop being present

static const uint16_t NEAR_CM = 10;    // clearly inside the window
static const uint16_t FAR_CM = 400;    // clearly outside it

static_assert(PRESENCE_MAX_CM > NEAR_CM && PRESENCE_MAX_CM < FAR_CM,
              "pick PRESENCE_MAX_CM between 10 and 400, or change NEAR_CM/FAR_CM in this test");
static_assert(PRESENCE_ENTER_COUNT >= 2, "these tests need PRESENCE_ENTER_COUNT >= 2");
static_assert(PRESENCE_EXIT_COUNT >= 2, "these tests need PRESENCE_EXIT_COUNT >= 2");

TEST_GROUP(Presence) {
    void setup() {
        presenceInit();
    }

    // Feeds the same reading `times` times and returns the answer to the last one
    uint8_t feed(uint16_t cm, int times) {
        uint8_t present = 0;
        for (int i = 0; i < times; i++) present = presenceUpdate(cm);
        return present;
    }

    void becomePresent() {
        feed(NEAR_CM, PRESENCE_ENTER_COUNT);
    }
};

// ---------------------------------------------------------------- Arriving

// Nothing in the window means nothing is there
TEST(Presence, stays_absent_while_everything_is_far) {
    LONGS_EQUAL(0, feed(FAR_CM, 100));
}

// A single reading is not enough: one stray echo must not start a scan
TEST(Presence, is_not_present_before_enough_readings_in_a_row) {
    LONGS_EQUAL(0, feed(NEAR_CM, PRESENCE_ENTER_COUNT - 1));
}

TEST(Presence, becomes_present_after_enough_readings_in_a_row) {
    LONGS_EQUAL(1, feed(NEAR_CM, PRESENCE_ENTER_COUNT));
}

// "In a row" means the run is broken by one bad reading
TEST(Presence, an_interrupted_run_does_not_count_towards_arriving) {
    feed(NEAR_CM, PRESENCE_ENTER_COUNT - 1);
    feed(FAR_CM, 1);

    LONGS_EQUAL(0, feed(NEAR_CM, PRESENCE_ENTER_COUNT - 1));
}

// ---------------------------------------------------------------- The edge of the window

// One centimetre past the limit is outside
TEST(Presence, a_reading_just_past_the_maximum_is_outside_the_window) {
    LONGS_EQUAL(0, feed(PRESENCE_MAX_CM + 1, 100));
}

// The limit is inclusive: "up to and including PRESENCE_MAX_CM" is inside the window
// (same convention as the guide LEDs in positionHandler)
TEST(Presence, a_reading_exactly_at_the_maximum_is_inside_the_window) {
    LONGS_EQUAL(1, feed(PRESENCE_MAX_CM, PRESENCE_ENTER_COUNT));
}

// ---------------------------------------------------------------- No echo (a reading of 0)

// With nothing in front of the sonar, 0 is just "no echo" and must never start a scan
TEST(Presence, no_echo_alone_never_makes_something_present) {
    LONGS_EQUAL(0, feed(0, 100));
}

// While present, "no echo" counts like any other out-of-window reading. A few in a row
// are noise (see the single-bad-reading test); PRESENCE_EXIT_COUNT in a row means gone.
// The sonar also returns 0 for an item that is too close, which is out of scan range anyway.
TEST(Presence, repeated_no_echo_while_present_counts_as_leaving) {
    becomePresent();

    LONGS_EQUAL(0, feed(0, PRESENCE_EXIT_COUNT));
}

TEST(Presence, a_single_no_echo_while_present_is_ignored) {
    becomePresent();

    LONGS_EQUAL(1, feed(0, 1));
}

// ---------------------------------------------------------------- Staying and leaving

// One dropped or wild reading while the item is there must not end the presence
TEST(Presence, stays_present_through_a_single_bad_reading) {
    becomePresent();

    LONGS_EQUAL(1, feed(FAR_CM, 1));
}

TEST(Presence, stays_present_until_the_last_reading_before_the_exit_count) {
    becomePresent();

    LONGS_EQUAL(1, feed(FAR_CM, PRESENCE_EXIT_COUNT - 1));
}

TEST(Presence, stops_being_present_after_enough_bad_readings_in_a_row) {
    becomePresent();

    LONGS_EQUAL(0, feed(FAR_CM, PRESENCE_EXIT_COUNT));
}

// A good reading in between restarts the count, so scattered bad readings never add up
TEST(Presence, a_good_reading_restarts_the_count_towards_leaving) {
    becomePresent();
    feed(FAR_CM, PRESENCE_EXIT_COUNT - 1);
    feed(NEAR_CM, 1);

    LONGS_EQUAL(1, feed(FAR_CM, PRESENCE_EXIT_COUNT - 1));
}

// ---------------------------------------------------------------- Coming back, and reset

// Two items one after the other: the second must be detected like the first
TEST(Presence, becomes_present_again_after_leaving) {
    becomePresent();
    feed(FAR_CM, PRESENCE_EXIT_COUNT);

    LONGS_EQUAL(1, feed(NEAR_CM, PRESENCE_ENTER_COUNT));
}

// presenceInit() wipes any half-counted readings
TEST(Presence, init_clears_a_partly_counted_arrival) {
    feed(NEAR_CM, PRESENCE_ENTER_COUNT - 1);
    presenceInit();

    LONGS_EQUAL(0, feed(NEAR_CM, PRESENCE_ENTER_COUNT - 1));
}

TEST(Presence, init_clears_presence) {
    becomePresent();
    presenceInit();

    LONGS_EQUAL(0, feed(FAR_CM, 1));
}
