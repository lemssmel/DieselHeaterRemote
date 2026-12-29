#include "link.hpp"
#include "siphash.hpp"
#include <cstdlib>
#include <unity.h>

using model::Request;
using State = model::Heater;
using radiolink::Packet;
using radiolink::Result;

void setUp() {}
void tearDown() {}

static const radiolink::Key TestKey = {{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}};
static uint32_t nextRandom = 1000;
static uint32_t rnd() { return nextRandom += 7919; }

static model::Status status(State state) {
    model::Status s;
    s.heater = state;
    return s;
}

struct Pair {
    radiolink::Remote remote{TestKey};
    radiolink::Heater heater{TestKey};
    Packet question, answer;
    Request execute = Request::None;
    bool ready = true;

    bool ask(uint32_t now) { return remote.transmit(now, rnd(), question); }
    bool reply(State state, uint32_t now) {
        return heater.receive(question, status(state), ready, now, rnd(), answer, execute);
    }
    void contact(State state, uint32_t now) {
        TEST_ASSERT_TRUE(ask(now));
        TEST_ASSERT_TRUE(reply(state, now));
        remote.receive(answer, now);
    }
};
#define RESULT(expected, r) TEST_ASSERT_TRUE((r).takeResult() == Result::expected)

void test_siphash_reference() {
    uint8_t key[16], data[15];
    for (int i = 0; i < 16; ++i) key[i] = uint8_t(i);
    for (int i = 0; i < 15; ++i) data[i] = uint8_t(i);
    TEST_ASSERT_TRUE(siphash(key, data, 15) == 0xa129ca6149be45e5ULL); // From the specification
    TEST_ASSERT_TRUE(siphash(key, data, 0) == 0x726fdb47dd0e0e31ULL);
}

void test_status_values() {
    Pair p;
    model::Status s = status(State::Running);
    s.airC = -10.5f; s.exhaustC = 1023.75f; s.volts = 12.64f;
    TEST_ASSERT_TRUE(p.ask(0));
    TEST_ASSERT_TRUE(p.heater.receive(p.question, s, true, 0, rnd(), p.answer, p.execute));
    TEST_ASSERT_TRUE(p.answer.size <= Packet::Capacity);
    p.remote.receive(p.answer, 40);
    const model::Status &r = p.remote.status();
    TEST_ASSERT_TRUE(r.received && r.receivedMs == 40 && r.heater == State::Running);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -10.5f, r.airC);
    TEST_ASSERT_FLOAT_WITHIN(0.06f, 1023.75f, r.exhaustC);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 12.64f, r.volts);
    TEST_ASSERT_TRUE(std::isnan(r.amps));
    TEST_ASSERT_FALSE(p.ask(radiolink::Remote::PollMs - 1));
    TEST_ASSERT_TRUE(p.ask(radiolink::Remote::PollMs));
}

void test_lost_answer_executes_once() {
    Pair p;
    TEST_ASSERT_FALSE(p.remote.command(Request::Start, 0)); // No token yet
    p.contact(State::Off, 0);
    TEST_ASSERT_TRUE(p.remote.command(Request::Start, 100));
    TEST_ASSERT_FALSE(p.remote.command(Request::Start, 100));
    TEST_ASSERT_TRUE(p.ask(100));
    TEST_ASSERT_TRUE(p.reply(State::Off, 100));
    TEST_ASSERT_TRUE(p.execute == Request::Start); // The answer is lost
    TEST_ASSERT_FALSE(p.ask(300));
    TEST_ASSERT_TRUE(p.ask(400));
    TEST_ASSERT_TRUE(p.reply(State::Off, 400)); // The heater has not had time to react
    TEST_ASSERT_TRUE(p.execute == Request::None);
    p.remote.receive(p.answer, 400);
    RESULT(Accepted, p.remote);
    RESULT(None, p.remote);
}

void test_wrong_state_is_rejected() {
    Pair p;
    p.contact(State::Off, 0);
    p.remote.command(Request::Start, 10);
    p.ask(10);
    TEST_ASSERT_TRUE(p.reply(State::Starting, 10)); // Started from the panel
    TEST_ASSERT_TRUE(p.execute == Request::None);
    p.remote.receive(p.answer, 10);
    RESULT(Rejected, p.remote);
}

void test_busy_is_rejected() {
    Pair p;
    p.contact(State::Off, 0);
    p.ready = false;
    p.remote.command(Request::Start, 10);
    p.ask(10);
    TEST_ASSERT_TRUE(p.reply(State::Off, 10));
    TEST_ASSERT_TRUE(p.execute == Request::None);
    p.remote.receive(p.answer, 10);
    RESULT(Rejected, p.remote);
}

void test_replay_does_nothing() {
    Pair p;
    p.contact(State::Off, 0);
    p.remote.command(Request::Start, 10);
    p.ask(10);
    const Packet recorded = p.question;
    p.reply(State::Off, 10);
    p.remote.receive(p.answer, 10);
    // Later, when the heater is off again
    for (uint32_t now = 1000; now < 60000; now += 7000) {
        p.question = recorded;
        p.reply(State::Off, now);
        TEST_ASSERT_TRUE(p.execute == Request::None);
    }
    // Also after another command has been run
    p.contact(State::Running, 60000);
    p.remote.command(Request::Stop, 60010);
    p.ask(60010);
    p.reply(State::Running, 60010);
    TEST_ASSERT_TRUE(p.execute == Request::Stop);
    p.question = recorded;
    p.reply(State::Off, 60020);
    TEST_ASSERT_TRUE(p.execute == Request::None);
}

void test_delayed_command_expires() {
    Pair p;
    p.contact(State::Off, 0);
    p.remote.command(Request::Start, 10);
    p.ask(10); // Blocked by someone and replayed later
    TEST_ASSERT_TRUE(p.reply(State::Off, radiolink::Heater::ExpireMs));
    TEST_ASSERT_TRUE(p.execute == Request::None);
}

void test_no_answer() {
    Pair p;
    p.contact(State::Off, 0);
    p.remote.command(Request::Start, 100);
    unsigned sent = 0;
    for (uint32_t now = 100; now < 1700; now += 10) sent += p.ask(now);
    TEST_ASSERT_EQUAL(radiolink::Remote::Attempts, sent);
    RESULT(NoAnswer, p.remote);
    TEST_ASSERT_FALSE(p.remote.command(Request::Start, 1700)); // Needs new contact
}

void test_damaged_and_foreign_messages() {
    Pair p;
    p.ask(0);
    const Packet good = p.question;
    for (size_t byte = 0; byte < good.size; ++byte)
        for (int bit = 0; bit < 8; ++bit) {
            p.question = good;
            p.question.data[byte] ^= uint8_t(1 << bit);
            TEST_ASSERT_FALSE(p.reply(State::Off, 0));
        }
    for (size_t size = 0; size <= Packet::Capacity; ++size) {
        if (size == good.size) continue;
        p.question = good;
        p.question.size = size;
        TEST_ASSERT_FALSE(p.reply(State::Off, 0));
    }
    radiolink::Key other = TestKey;
    other.bytes[15] ^= 1;
    radiolink::Remote stranger(other);
    TEST_ASSERT_TRUE(stranger.transmit(0, 1, p.question));
    TEST_ASSERT_FALSE(p.reply(State::Off, 0));
    radiolink::Remote noKey{radiolink::Key{}};
    TEST_ASSERT_FALSE(noKey.transmit(0, 1, p.question));
}

void test_old_answer_is_ignored() {
    Pair p;
    p.ask(0);
    p.reply(State::Off, 0);
    const Packet old = p.answer;
    p.ask(radiolink::Remote::PollMs);
    p.remote.receive(old, radiolink::Remote::PollMs);
    TEST_ASSERT_FALSE(p.remote.status().received);
}

// A thousand rounds with half of all messages lost: a command is never run more than once.
void test_lossy_radio() {
    srand(1);
    Pair p;
    uint32_t now = 0;
    unsigned accepted = 0;
    for (int round = 0; round < 1000; ++round) {
        unsigned executed = 0;
        Result result = Result::None;
        bool commanded = false;
        for (int step = 0; step < 4000 && result == Result::None; ++step, now += 50) {
            if (!commanded) commanded = p.remote.command(Request::Start, now);
            if (p.ask(now) && rand() % 2) {
                TEST_ASSERT_TRUE(p.reply(State::Off, now));
                executed += p.execute != Request::None;
                if (rand() % 2) p.remote.receive(p.answer, now);
            }
            result = p.remote.takeResult();
        }
        TEST_ASSERT_TRUE(result != Result::None);
        TEST_ASSERT_TRUE(executed <= 1);
        if (result == Result::Accepted) {
            TEST_ASSERT_EQUAL(1, executed);
            ++accepted;
        }
    }
    TEST_ASSERT_TRUE(accepted > 600); // Expected: about 76 %
}

void test_poll_interval() {
    Pair p;
    TEST_ASSERT_TRUE(p.ask(0));
    p.remote.pollEvery(60000); // Asleep
    TEST_ASSERT_FALSE(p.ask(59999));
    TEST_ASSERT_TRUE(p.ask(60000));
    p.remote.pollEvery(radiolink::Remote::PollMs); // Awake again: asks at once
    TEST_ASSERT_TRUE(p.ask(70000));
    TEST_ASSERT_FALSE(p.ask(71999));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_siphash_reference);
    RUN_TEST(test_status_values);
    RUN_TEST(test_lost_answer_executes_once);
    RUN_TEST(test_wrong_state_is_rejected);
    RUN_TEST(test_busy_is_rejected);
    RUN_TEST(test_replay_does_nothing);
    RUN_TEST(test_delayed_command_expires);
    RUN_TEST(test_no_answer);
    RUN_TEST(test_damaged_and_foreign_messages);
    RUN_TEST(test_old_answer_is_ignored);
    RUN_TEST(test_lossy_radio);
    RUN_TEST(test_poll_interval);
    return UNITY_END();
}
