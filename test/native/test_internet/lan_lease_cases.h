// dialup::LanLease: the DHCP lease and proxy ARP behind AT&L1, against a small DHCP server
// that checks every frame independently of the code under test.
#pragma once
#include <unity.h>
#include <cstring>
#include <string>
#include <vector>
#include "lan_lease.h"

namespace lease_cases {
using Bytes = std::vector<uint8_t>;
constexpr uint8_t kStation[6] = {0x24, 0x0a, 0xc4, 1, 2, 3};
constexpr uint8_t kMade[6] = {0x26, 0x0a, 0xc4, 1, 2, 3};
constexpr uint8_t kOther[6] = {0x10, 0x20, 0x30, 4, 5, 6};
constexpr uint32_t kStationIp = 0x0a0000df, kMask = 0xffffff00, kAddress = 0x0a000077,
                   kServer = 0x0a000001, kXid = 0x12345678;

inline uint32_t get(const Bytes &b, size_t at, unsigned size) {
    uint32_t n = 0;
    for (unsigned i = 0; i < size; ++i)
        n = n << 8 | b.at(at + i);
    return n;
}
inline void add(Bytes &b, uint32_t n, unsigned size) {
    while (size--)
        b.push_back(uint8_t(n >> (8 * size)));
}
inline uint32_t onesSum(const Bytes &b, size_t from, size_t to) {
    uint32_t total = 0;
    for (size_t i = from; i < to; i += 2)
        total += get(b, i, 2);
    while (total >> 16)
        total = (total & 0xffff) + (total >> 16);
    return total;
}
inline Bytes option(const Bytes &frame, uint8_t code) {
    for (size_t i = 282; frame.at(i) != 255; i += 2 + frame.at(i + 1))
        if (frame[i] == code)
            return Bytes(frame.begin() + long(i) + 2,
                         frame.begin() + long(i) + 2 + frame.at(i + 1));
    return {};
}
inline uint32_t number(const Bytes &b) {
    return b.empty() ? 0 : get(b, 0, unsigned(b.size()));
}
inline Bytes reply(uint8_t type, uint32_t address, uint32_t seconds = 3600, uint32_t xid = kXid,
                   const uint8_t *mac = kMade, uint32_t router = 0) {
    Bytes m{2, 1, 6, 0};
    add(m, xid, 4);
    add(m, 0x8000, 4);
    add(m, 0, 4);
    add(m, address, 4);
    m.resize(28);
    m.insert(m.end(), mac, mac + 6);
    m.resize(236);
    for (uint8_t b : {99, 130, 83, 99, 53, 1, int(type), 54, 4})
        m.push_back(b);
    add(m, kServer, 4);
    m.push_back(51);
    m.push_back(4);
    add(m, seconds, 4);
    if (router) {
        m.push_back(3);
        m.push_back(8);  // two routers: the first counts
        add(m, router, 4);
        add(m, 0x0a000002, 4);
    }
    m.push_back(255);
    Bytes f(12, 0xff);
    add(f, 0x0800, 2);
    add(f, 0x4500, 2);
    add(f, uint32_t(28 + m.size()), 2);
    add(f, 0, 4);
    add(f, 0x4011, 2);
    add(f, 0, 2);
    add(f, kServer, 4);
    add(f, 0xffffffff, 4);
    const uint32_t check = ~onesSum(f, 14, 34);
    f[24] = uint8_t(check >> 8);
    f[25] = uint8_t(check);
    add(f, 67, 2);
    add(f, 68, 2);
    add(f, uint32_t(8 + m.size()), 2);
    add(f, 0, 2);
    f.insert(f.end(), m.begin(), m.end());
    return f;
}
inline Bytes arp(uint16_t operation, const uint8_t *sender, uint32_t senderIp, uint32_t target) {
    Bytes f(6, 0xff);
    f.insert(f.end(), sender, sender + 6);
    add(f, 0x0806, 2);
    add(f, 0x00010800, 4);
    add(f, 0x0604, 2);
    add(f, operation, 2);
    f.insert(f.end(), sender, sender + 6);
    add(f, senderIp, 4);
    f.resize(38);
    add(f, target, 4);
    return f;
}
struct Rig {
    dialup::LanLease lease;
    uint32_t now;
    explicit Rig(uint32_t start = 0) : now(start) {
        lease.start(kStation, kStationIp, kMask, kXid, now);
    }
    Bytes out() {
        uint8_t frame[dialup::kLeaseFrame];
        const size_t n = lease.poll(now, frame, sizeof frame);
        Bytes f(frame, frame + n);
        if (n) {
            TEST_ASSERT_EQUAL_MEMORY(kStation, f.data() + 6, 6);  // Wi-Fi allows no other sender
        }
        return f;
    }
    bool in(const Bytes &frame) { return lease.input(frame.data(), frame.size(), now); }
    // The next DHCP message, checked as a server would.
    Bytes dhcp(uint8_t type) {
        Bytes f = out();
        TEST_ASSERT_EQUAL(dialup::kLeaseFrame, f.size());
        check(f, type);
        return f;
    }
    static void check(const Bytes &f, uint8_t type) {
        TEST_ASSERT_EQUAL_HEX32(0x0800, get(f, 12, 2));
        TEST_ASSERT_EQUAL_HEX32(0xffff, onesSum(f, 14, 34));
        Bytes pseudo(f.begin() + 26, f.end());
        add(pseudo, 17, 2);
        add(pseudo, get(f, 38, 2), 2);
        TEST_ASSERT_EQUAL_HEX32(0xffff, onesSum(pseudo, 0, pseudo.size()));
        TEST_ASSERT_EQUAL(f.size() - 34, get(f, 38, 2));
        TEST_ASSERT_EQUAL_HEX32(kXid, get(f, 46, 4));
        TEST_ASSERT_EQUAL_HEX32(0x8000, get(f, 52, 2));
        TEST_ASSERT_EQUAL_MEMORY(kMade, f.data() + 70, 6);
        TEST_ASSERT_EQUAL(type, number(option(f, 53)));
        TEST_ASSERT_EQUAL_MEMORY(kMade, option(f, 61).data() + 1, 6);
    }
    void bind(uint32_t seconds = 3600, uint32_t router = 0) {
        dhcp(1);
        TEST_ASSERT_TRUE(in(reply(2, kAddress)));
        const Bytes request = dhcp(3);
        TEST_ASSERT_EQUAL_HEX32(kAddress, number(option(request, 50)));
        TEST_ASSERT_EQUAL_HEX32(kServer, number(option(request, 54)));
        TEST_ASSERT_TRUE(in(reply(5, kAddress, seconds, kXid, kMade, router)));
        for (unsigned i = 0; i < 3; ++i) {
            const Bytes probe = out();
            TEST_ASSERT_EQUAL(42, probe.size());
            TEST_ASSERT_EQUAL_HEX32(0, get(probe, 28, 4));
            TEST_ASSERT_EQUAL_HEX32(kAddress, get(probe, 38, 4));
            TEST_ASSERT_EQUAL(0, out().size());
            TEST_ASSERT_EQUAL(dialup::LeaseState::Waiting, lease.state());
            now += 200;
        }
        now += 200;
        const Bytes announcement = out();
        TEST_ASSERT_EQUAL_HEX32(kAddress, get(announcement, 28, 4));
        TEST_ASSERT_EQUAL(dialup::LeaseState::Bound, lease.state());
        TEST_ASSERT_EQUAL_HEX32(kAddress, lease.address());
        if (router)
            toldRouter(router);
        now += 1000;
        TEST_ASSERT_EQUAL(42, out().size());
        TEST_ASSERT_EQUAL(0, out().size());
    }
    // An ARP request from the computer's address: the router learns where that address is.
    void toldRouter(uint32_t router) {
        const Bytes f = out();
        TEST_ASSERT_EQUAL(42, f.size());
        TEST_ASSERT_EQUAL(1, get(f, 20, 2));
        TEST_ASSERT_EQUAL_MEMORY(kStation, f.data() + 22, 6);
        TEST_ASSERT_EQUAL_HEX32(kAddress, get(f, 28, 4));
        TEST_ASSERT_EQUAL_HEX32(router, get(f, 38, 4));
    }
};

inline void test_lease_gets_probes_and_announces_an_address() {
    Rig normal;
    normal.bind();
    Rig wrap(0xffffff00u);  // the millisecond clock wraps in the middle
    wrap.bind();
}
// Wi-Fi broadcasts are not repeated, and a distant modem can miss most of them.
inline void test_lease_survives_a_network_that_loses_most_replies() {
    Rig r;
    unsigned sent = 0;
    for (uint8_t type : {2, 5}) {
        for (unsigned lost = 0; lost < 15; ++lost) {
            r.dhcp(type == 2 ? 1 : 3);
            TEST_ASSERT_EQUAL(0, r.out().size());
            r.now += 500;
            ++sent;
        }
        r.dhcp(type == 2 ? 1 : 3);
        TEST_ASSERT_TRUE(r.in(reply(type, kAddress)));
    }
    TEST_ASSERT_EQUAL(30, sent);
    TEST_ASSERT_EQUAL(42, r.out().size());  // on to the probes
    TEST_ASSERT_EQUAL(dialup::LeaseState::Waiting, r.lease.state());
}
inline void test_lease_keeps_telling_the_router_where_the_address_is() {
    Rig r;
    r.bind(3600, kServer);
    r.now += 28000;
    TEST_ASSERT_EQUAL(0, r.out().size());
    for (unsigned i = 0; i < 3; ++i) {
        r.now += 30000;
        r.toldRouter(kServer);
        TEST_ASSERT_EQUAL(0, r.out().size());
    }
    // Not a router the address can reach, or nobody else: nothing to tell.
    for (uint32_t router : {0x0a000101u, kStationIp, kAddress}) {
        Rig none;
        none.dhcp(1);
        none.in(reply(2, kAddress));
        none.dhcp(3);
        none.in(reply(5, kAddress, 3600, kXid, kMade, router));
        for (unsigned i = 0; i < 5; ++i, none.now += 1000)
            none.out();
        TEST_ASSERT_EQUAL(dialup::LeaseState::Bound, none.lease.state());
        none.now += 60000;
        TEST_ASSERT_EQUAL(0, none.out().size());
    }
}
inline void test_lease_answers_arp_for_its_address_only() {
    Rig r;
    r.bind();
    TEST_ASSERT_FALSE(r.in(arp(1, kOther, 0x0a000005, kStationIp)));
    TEST_ASSERT_EQUAL(0, r.out().size());
    TEST_ASSERT_FALSE(r.in(arp(1, kOther, 0x0a000005, kAddress)));  // lwIP sees it as well
    const Bytes answer = r.out();
    TEST_ASSERT_EQUAL_MEMORY(kOther, answer.data(), 6);
    TEST_ASSERT_EQUAL(2, get(answer, 20, 2));
    TEST_ASSERT_EQUAL_MEMORY(kStation, answer.data() + 22, 6);
    TEST_ASSERT_EQUAL_HEX32(kAddress, get(answer, 28, 4));
    TEST_ASSERT_EQUAL_MEMORY(kOther, answer.data() + 32, 6);
    TEST_ASSERT_EQUAL_HEX32(0x0a000005, get(answer, 38, 4));
    TEST_ASSERT_EQUAL(0, r.out().size());
}
inline void test_lease_declines_an_address_in_use() {
    Rig r;
    r.dhcp(1);
    r.in(reply(2, kAddress));
    r.dhcp(3);
    r.in(reply(5, kAddress));
    TEST_ASSERT_EQUAL(42, r.out().size());
    r.in(arp(2, kMade, kAddress, kStationIp));  // an access point answering for us is no clash
    TEST_ASSERT_EQUAL(0, r.out().size());
    r.in(arp(2, kOther, kAddress, kStationIp));
    const Bytes decline = r.dhcp(4);
    TEST_ASSERT_EQUAL_HEX32(kAddress, number(option(decline, 50)));
    TEST_ASSERT_EQUAL_HEX32(0, get(decline, 54, 4));
    r.dhcp(1);
    TEST_ASSERT_EQUAL(dialup::LeaseState::Waiting, r.lease.state());
}
inline void test_lease_renews_and_ends_when_it_runs_out() {
    Rig r;
    r.bind(3600);
    r.now = 1799000;
    TEST_ASSERT_EQUAL(0, r.out().size());
    r.now = 1801000;
    const Bytes renewal = r.dhcp(3);
    TEST_ASSERT_EQUAL_HEX32(kAddress, get(renewal, 54, 4));
    TEST_ASSERT_EQUAL_HEX32(kAddress, get(renewal, 26, 4));
    TEST_ASSERT_TRUE(option(renewal, 50).empty() && option(renewal, 54).empty());
    TEST_ASSERT_EQUAL(0, r.out().size());
    TEST_ASSERT_TRUE(r.in(reply(5, kAddress, 3600)));
    r.now += 1799000;
    TEST_ASSERT_EQUAL(0, r.out().size());
    unsigned tries = 0;
    for (; r.lease.state() == dialup::LeaseState::Bound && tries < 1000; r.now += 50)
        tries += !r.out().empty();
    TEST_ASSERT_EQUAL(dialup::LeaseState::Failed, r.lease.state());
    TEST_ASSERT_TRUE(tries >= 120 && tries <= 128);

    Rig day;  // a long lease: once a minute is enough
    day.bind(86400);
    day.now = 43201000;
    day.dhcp(3);
    day.now += 59000;
    TEST_ASSERT_EQUAL(0, day.out().size());
    day.now += 1000;
    day.dhcp(3);

    Rig forever;
    forever.bind(0xffffffff);
    forever.now += 0x7fffffff;
    TEST_ASSERT_EQUAL(0, forever.out().size());
    TEST_ASSERT_EQUAL(dialup::LeaseState::Bound, forever.lease.state());

    Rig refused;
    refused.bind(3600);
    refused.now = 1801000;
    refused.dhcp(3);
    TEST_ASSERT_TRUE(refused.in(reply(6, 0)));
    TEST_ASSERT_EQUAL(dialup::LeaseState::Failed, refused.lease.state());
}
inline void test_lease_gives_up_without_a_usable_offer() {
    Rig silent;
    for (unsigned i = 0; i < 40; ++i) {
        silent.dhcp(1);
        TEST_ASSERT_EQUAL(0, silent.out().size());
        silent.now += 500;
    }
    TEST_ASSERT_EQUAL(0, silent.out().size());
    TEST_ASSERT_EQUAL(dialup::LeaseState::Failed, silent.lease.state());

    Rig r;
    r.dhcp(1);
    // The modem's own address, another subnet, the network and the broadcast address.
    for (uint32_t address : {kStationIp, 0x0a000177u, 0x0a000000u, 0x0a0000ffu}) {
        TEST_ASSERT_TRUE(r.in(reply(2, address)));
        TEST_ASSERT_EQUAL(0, r.out().size());
    }
    r.in(reply(2, kAddress));
    r.dhcp(3);
    r.in(reply(6, 0));  // refused: ask again from the start
    r.dhcp(1);
}
inline void test_lease_ignores_other_and_malformed_replies() {
    Rig r;
    r.dhcp(1);
    TEST_ASSERT_FALSE(r.in(reply(2, kAddress, 3600, kXid + 1)));
    TEST_ASSERT_FALSE(r.in(reply(2, kAddress, 3600, kXid, kStation)));  // lwIP's own lease
    const Bytes good = reply(2, kAddress);
    for (size_t n = 0; n < good.size(); ++n)
        TEST_ASSERT_FALSE(r.lease.input(Bytes(good.begin(), good.begin() + long(n)).data(), n, 0));
    for (size_t at : {size_t(14), size_t(23), size_t(24), size_t(37), size_t(278)}) {
        Bytes bad = good;
        bad[at] ^= 0x41;
        TEST_ASSERT_FALSE(r.in(bad));
    }
    Bytes bad = good;
    bad[292] = 200;  // an option longer than the message
    TEST_ASSERT_FALSE(r.in(bad));
    TEST_ASSERT_EQUAL(0, r.out().size());
    TEST_ASSERT_TRUE(r.in(good));
    r.dhcp(3);
}
inline void test_lease_is_released_once() {
    Rig r;
    r.bind();
    uint8_t frame[dialup::kLeaseFrame];
    const size_t n = r.lease.stop(frame, sizeof frame);
    TEST_ASSERT_EQUAL(sizeof frame, n);
    const Bytes release(frame, frame + n);
    Rig::check(release, 7);
    TEST_ASSERT_EQUAL_HEX32(kAddress, get(release, 54, 4));
    TEST_ASSERT_EQUAL_HEX32(kServer, number(option(release, 54)));
    TEST_ASSERT_EQUAL(0, r.lease.stop(frame, sizeof frame));
    r.in(arp(1, kOther, 0x0a000005, kAddress));
    TEST_ASSERT_EQUAL(0, r.out().size());
    TEST_ASSERT_EQUAL(dialup::LeaseState::Idle, r.lease.state());
}
}  // namespace lease_cases

inline void runLanLeaseCases() {
    using namespace lease_cases;
    RUN_TEST(test_lease_gets_probes_and_announces_an_address);
    RUN_TEST(test_lease_survives_a_network_that_loses_most_replies);
    RUN_TEST(test_lease_keeps_telling_the_router_where_the_address_is);
    RUN_TEST(test_lease_answers_arp_for_its_address_only);
    RUN_TEST(test_lease_declines_an_address_in_use);
    RUN_TEST(test_lease_renews_and_ends_when_it_runs_out);
    RUN_TEST(test_lease_gives_up_without_a_usable_offer);
    RUN_TEST(test_lease_ignores_other_and_malformed_replies);
    RUN_TEST(test_lease_is_released_once);
}
