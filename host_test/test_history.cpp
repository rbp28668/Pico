// BcdClock's movement history, from the sensor readings to the web page's data.

#include <cstring>

#include "check.hpp"
#include "../BcdClock/bst.hpp"
#include "../BcdClock/history.hpp"
#include "../BcdClock/history_webapp.hpp"

History history;        // used by the web app

static const time_t HOUR = 3600;
static const time_t DAY = 24 * HOUR;
static const time_t MIDNIGHT = 1704067200;      // 1 January 2024

// Calls add() for each second from one time to another.
static void record(History& h, time_t from, time_t to, bool active) {
    for (time_t t = from; t < to; ++t) h.add(active, t);
}

// The same, given GMT, and with summer time added as main.cpp does.
static void recordGmt(History& h, time_t from, time_t to, bool active) {
    for (time_t t = from; t < to; ++t) h.add(active, t + BST::offset(t));
}

static bool isEmpty(const History& h) {
    for (int i = 0; i < 24; ++i) if (h.past()[i]) return false;
    return true;
}

// 60 bits with those from first up to, but not including, last set. 0 is the left.
static uint64_t bits(int first, int last) {
    uint64_t value = 0;
    for (int i = first; i < last; ++i) value |= uint64_t(1) << (59 - i);
    return value;
}

static std::string get(const char* path) {
    static BlockPool pool;
    static HistoryWebapp webapp;
    std::string text = std::string("GET ") + path + " HTTP/1.1\r\n\r\n";
    Block* block = pool.allocate();
    HttpTransaction* tx = new (block) HttpTransaction(block);
    tx->request().parse(&text[0], text.size());
    std::string body;
    if (webapp.matches(tx->request().verb(), tx->request().path())) {
        webapp.process(tx->request(), tx->response());
        body = tx->response().getBody();
    }
    block->free();
    return body;
}

int main() {
    quiet();        // the web server prints every request

    {
        History h;
        for (int i = 0; i < 100; ++i) h.add(true, 0);
        check(h.current() == bits(0, 60), "last minute fills up");
        check(isEmpty(h), "hours are left alone until the time is known");
        h.add(false, 0);
        check(h.current() == bits(0, 59), "the latest second is on the right");
        for (int i = 0; i < 60; ++i) h.add(false, 0);
        check(h.current() == 0, "last minute empties");
    }
    {
        History h;
        time_t start = MIDNIGHT + 15 * HOUR + 20 * 60;
        record(h, start, start + 10 * 60, true);
        check(h.past()[15] == bits(20, 30), "recorded at the time of day, left to right");
        record(h, start + 10 * 60, start + DAY, false);
        check(h.past()[15] == bits(20, 30), "kept for 24 hours");
        record(h, start + DAY, start + DAY + 5 * 60, false);
        check(h.past()[15] == bits(25, 30), "then cleared a minute at a time");
        record(h, start + DAY + 5 * 60, start + DAY + 10 * 60, false);
        check(isEmpty(h), "until it has all gone");
    }
    {
        History h;
        h.add(true, MIDNIGHT + 30);
        record(h, MIDNIGHT + 31, MIDNIGHT + 60, false);
        check(h.past()[0] == bits(0, 1), "one second of movement marks its minute");
    }
    {
        History h;
        record(h, MIDNIGHT - 5 * 60, MIDNIGHT + 5 * 60, true);
        check(h.past()[23] == bits(55, 60) && h.past()[0] == bits(0, 5), "carries on over midnight");
    }
    {
        // Busy for two weeks, with a different 10 minutes of each hour each day.
        History h;
        for (int hour = 0; hour < 14 * 24; ++hour) {
            time_t start = MIDNIGHT + hour * HOUR;
            int busy = (hour / 24 + hour) % 6 * 10;
            record(h, start, start + busy * 60, false);
            record(h, start + busy * 60, start + (busy + 10) * 60, true);
            record(h, start + (busy + 10) * 60, start + HOUR, false);
        }
        bool ok = true;
        for (int hour = 0; hour < 24; ++hour) {
            int busy = (13 + 13 * 24 + hour) % 6 * 10;
            ok = ok && h.past()[hour] == bits(busy, busy + 10);
        }
        check(ok, "only the last day shows after two weeks");
    }
    {
        History h;
        record(h, MIDNIGHT, MIDNIGHT + DAY, true);
        h.add(false, MIDNIGHT + 5 * DAY);
        check(isEmpty(h), "a gap of days clears everything");
    }
    {
        // Clocks go forward at 01:00 GMT on 31 March 2024.
        const time_t CHANGE = 1711846800;
        History h;
        recordGmt(h, CHANGE - DAY, CHANGE, true);
        recordGmt(h, CHANGE, CHANGE + 60, true);
        check(h.past()[0] == bits(0, 60) && h.past()[1] == 0 && h.past()[2] == bits(0, 60),
              "the hour skipped in spring is empty");
    }
    {
        // Clocks go back at 01:00 GMT on 27 October 2024, from 02:00 to 01:00.
        const time_t CHANGE = 1729990800;
        History h;
        recordGmt(h, CHANGE - HOUR, CHANGE, true);
        check(h.past()[1] == bits(0, 60), "the hour before the clocks go back");
        recordGmt(h, CHANGE, CHANGE + 30 * 60, false);
        check(h.past()[1] == bits(30, 60), "is written over as it is repeated");
        recordGmt(h, CHANGE + 30 * 60, CHANGE + 2 * HOUR, false);
        check(isEmpty(h), "and recording carries on after it");
    }

    // The top 4 bits are the first hex digit, which the page draws on the left.
    record(history, MIDNIGHT, MIDNIGHT + 4 * 60, true);
    record(history, MIDNIGHT + 4 * 60, MIDNIGHT + 2 * HOUR - 60, false);
    record(history, MIDNIGHT + 2 * HOUR - 60, MIDNIGHT + 2 * HOUR, true);
    std::string expected = "{\"lastMin\":\"FFFFFFFFFFFFFFF\",\"hour\":[\"F00000000000000\",\"000000000000001\"";
    for (int i = 2; i < 24; ++i) expected += ",\"000000000000000\"";
    check(get("/historydata") == expected + "]}", "data for the web page");
    check(get("/history").find("<canvas id=hour23>") != std::string::npos, "the page itself");

    return summary();
}
