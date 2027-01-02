#include "lan_lease.h"
#include <algorithm>
#include <cstring>

namespace dialup {
namespace {
constexpr size_t kEth = 14, kIpHeader = 20, kUdpHeader = 8, kBootp = 236, kArp = 28;
constexpr size_t kDhcp = kEth + kIpHeader + kUdpHeader;  // where the DHCP message starts
constexpr size_t kOptions = kBootp + 4;                  // after the magic cookie
constexpr uint8_t kCookie[] = {99, 130, 83, 99};
constexpr uint8_t kBroadcast[6] = {255, 255, 255, 255, 255, 255};
constexpr uint8_t kNobody[6] = {};
constexpr char kName[] = "usr-modem-ppp";  // what the DHCP server's list shows
enum : uint8_t {
    kDiscover = 1,
    kOffer,
    kRequest,
    kDecline,
    kAck,
    kNak,
    kRelease
};  // RFC 2132 message types

// The server answers by broadcast, which Wi-Fi does not repeat: a modem far from its access
// point can miss most of them. So everything that waits for an answer is asked often.
constexpr uint32_t kRetryMs = 500;
constexpr uint8_t kMaxRequests = 40;  // 20 s without a lease, then Failed
constexpr uint32_t kMinRenewMs = 1000, kMaxRenewMs = 60000;
constexpr uint32_t kRouterMs = 30000;  // how often the router is told where the address is
constexpr uint32_t kProbeMs = 200;     // three ARP probes, then one more gap to listen
constexpr uint8_t kProbes = 3, kAnnouncements = 2;
constexpr uint32_t kAnnounceMs = 1000;
constexpr uint32_t kMinLeaseS = 60, kMaxLeaseS = 7 * 24 * 3600;  // well inside a 32-bit ms clock

uint16_t be16(const uint8_t *p) {
    return uint16_t(p[0] << 8 | p[1]);
}
uint32_t be32(const uint8_t *p) {
    return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
void put16(uint8_t *p, unsigned n) {
    p[0] = uint8_t(n >> 8);
    p[1] = uint8_t(n);
}
void put32(uint8_t *p, uint32_t n) {
    put16(p, n >> 16);
    put16(p + 2, n & 0xffff);
}
uint32_t sum(const uint8_t *p, size_t n, uint32_t total = 0) {
    for (size_t i = 0; i + 1 < n; i += 2)
        total += be16(p + i);
    return n & 1 ? total + (uint32_t(p[n - 1]) << 8) : total;
}
uint16_t fold(uint32_t total) {
    while (total >> 16)
        total = (total & 0xffff) + (total >> 16);
    return uint16_t(total);
}
struct Reply {
    uint8_t type = 0;
    uint32_t address = 0, server = 0, seconds = 0, router = 0;
};
// A DHCP reply to (xid, mac), with every length checked. False for anything else.
bool parse(const uint8_t *frame, size_t length, uint32_t xid, const uint8_t *mac, Reply *out) {
    if (length < kDhcp + kOptions || be16(frame + 12) != 0x0800)
        return false;
    const uint8_t *ip = frame + kEth;
    const size_t header = size_t(ip[0] & 15) * 4, total = be16(ip + 2);
    if (ip[0] >> 4 != 4 || header < kIpHeader || total > length - kEth ||
        total < header + kUdpHeader + kOptions || ip[9] != 17 || (be16(ip + 6) & 0x3fff) ||
        fold(sum(ip, header)) != 0xffff)
        return false;
    const uint8_t *udp = ip + header;
    const size_t udpLength = be16(udp + 4);
    if (be16(udp) != 67 || be16(udp + 2) != 68 || udpLength > total - header ||
        udpLength < kUdpHeader + kOptions)
        return false;
    const uint8_t *m = udp + kUdpHeader;
    if (m[0] != 2 || m[1] != 1 || m[2] != 6 || be32(m + 4) != xid || memcmp(m + 28, mac, 6) ||
        memcmp(m + kBootp, kCookie, 4))
        return false;
    out->address = be32(m + 16);
    const size_t end = udpLength - kUdpHeader;
    for (size_t i = kOptions; i < end && m[i] != 255;) {
        if (m[i] == 0) {
            ++i;
            continue;
        }
        if (end - i < 2 || m[i + 1] > end - i - 2)
            return false;
        const uint8_t code = m[i], size = m[i + 1];
        const uint8_t *value = m + i + 2;
        if (code == 53 && size == 1)
            out->type = *value;
        else if (code == 54 && size == 4)
            out->server = be32(value);
        else if (code == 51 && size == 4)
            out->seconds = be32(value);
        else if (code == 3 && size >= 4)
            out->router = be32(value);
        i += size_t(size) + 2;
    }
    return true;
}
}  // namespace

void leaseMac(const uint8_t station[6], uint8_t out[6]) {
    memcpy(out, station, 6);
    out[0] ^= 2;
}

void LanLease::start(const uint8_t station[6], uint32_t stationIp, uint32_t mask, uint32_t xid,
                     uint32_t now) {
    *this = {};
    memcpy(station_, station, 6);
    leaseMac(station, mac_);
    stationIp_ = stationIp;
    mask_ = mask;
    xid_ = xid;
    discover(now);
}
void LanLease::discover(uint32_t now) {
    step_ = Step::Discover;
    address_ = server_ = 0;
    sentAt_ = now;
    due_ = true;
    arps_ = 0;
}
size_t LanLease::stop(uint8_t *out, size_t cap) {
    const bool held = step_ == Step::Bound || step_ == Step::Probe;
    const size_t n = held && cap >= kLeaseFrame ? dhcp(kRelease, out) : 0;
    step_ = Step::Idle;
    address_ = 0;
    return n;
}
LeaseState LanLease::state() const {
    switch (step_) {
        case Step::Idle:
            return LeaseState::Idle;
        case Step::Bound:
            return LeaseState::Bound;
        case Step::Failed:
            return LeaseState::Failed;
        default:
            return LeaseState::Waiting;
    }
}
size_t LanLease::poll(uint32_t now, uint8_t *out, size_t cap) {
    if (cap < kLeaseFrame)
        return 0;
    if (decline_) {
        // Another device answered for the address: hand it back, then ask for a new one.
        decline_ = false;
        const size_t n = dhcp(kDecline, out);
        discover(now);
        return n;
    }
    if (answer_) {
        answer_ = false;
        return arpFrame(2, askerMac_, address_, askerIp_, out);
    }
    const uint32_t waited = now - sentAt_;
    switch (step_) {
        case Step::Discover:
        case Step::Request:
            if (!due_ && waited < kRetryMs)
                return 0;
            if (requests_ >= kMaxRequests) {
                step_ = Step::Failed;
                return 0;
            }
            due_ = false;
            ++requests_;
            sentAt_ = requestedAt_ = now;
            return dhcp(step_ == Step::Discover ? kDiscover : kRequest, out);
        case Step::Probe:
            if (arps_ && waited < (arps_ < kProbes ? kProbeMs : 2 * kProbeMs))
                return 0;
            sentAt_ = now;
            if (arps_ < kProbes) {
                ++arps_;
                return arpFrame(1, kBroadcast, 0, address_, out);
            }
            step_ = Step::Bound;
            arps_ = 1;
            return arpFrame(1, kBroadcast, address_, address_, out);
        case Step::Bound: {
            if (arps_ < kAnnouncements && waited >= kAnnounceMs) {
                ++arps_;
                sentAt_ = now;
                return arpFrame(1, kBroadcast, address_, address_, out);
            }
            // The router's own ARP request for the address is a broadcast that can get lost.
            // A request from the address gives it the same answer, and this way is reliable.
            if (router_ && (!told_ || now - toldAt_ >= kRouterMs)) {
                told_ = true;
                toldAt_ = now;
                return arpFrame(1, kBroadcast, address_, router_, out);
            }
            if (!leaseMs_)
                return 0;
            const uint32_t age = now - boundAt_;
            if (age >= leaseMs_) {
                step_ = Step::Failed;
                return 0;
            }
            // Renew from half-way, until an answer gets through or the lease runs out.
            if (age < leaseMs_ / 2 ||
                (renewing_ &&
                 now - requestedAt_ < std::clamp(leaseMs_ / 256, kMinRenewMs, kMaxRenewMs)))
                return 0;
            renewing_ = true;
            requestedAt_ = now;
            return dhcp(kRequest, out);
        }
        default:
            return 0;
    }
}
bool LanLease::input(const uint8_t *frame, size_t length, uint32_t now) {
    if (step_ == Step::Idle || step_ == Step::Failed || length < kEth + kArp)
        return false;
    if (be16(frame + 12) == 0x0806) {
        arp(frame, length, now);
        return false;  // the network stack learns from it too
    }
    Reply reply;
    if (!parse(frame, length, xid_, mac_, &reply))
        return false;
    if (reply.type == kNak) {
        if (step_ == Step::Request)
            discover(now);
        else if (step_ == Step::Bound && renewing_)
            step_ = Step::Failed;
        return true;
    }
    // Only an address the Wi-Fi network delivers to this station is of any use, and never
    // the modem's own (from a server that looks at something other than the made-up MAC).
    const uint32_t host = reply.address & ~mask_;
    const bool usable = (reply.address & mask_) == (stationIp_ & mask_) && host && host != ~mask_ &&
                        reply.address != stationIp_;
    if (!usable)
        return true;
    if (reply.type == kOffer && step_ == Step::Discover && reply.server) {
        address_ = reply.address;
        server_ = reply.server;
        step_ = Step::Request;
        due_ = true;
    } else if (reply.type == kAck && reply.address == address_ &&
               (step_ == Step::Request || (step_ == Step::Bound && renewing_))) {
        if (reply.server)
            server_ = reply.server;
        leaseMs_ = reply.seconds == 0xffffffff
                       ? 0
                       : std::clamp(reply.seconds, kMinLeaseS, kMaxLeaseS) * 1000;
        boundAt_ = requestedAt_;
        renewing_ = false;
        if (step_ == Step::Request) {
            step_ = Step::Probe;
            arps_ = 0;
            const bool near = (reply.router & mask_) == (stationIp_ & mask_);
            router_ =
                near && reply.router != stationIp_ && reply.router != address_ ? reply.router : 0;
            told_ = false;
        }
    }
    return true;
}
void LanLease::arp(const uint8_t *frame, size_t, uint32_t) {
    const uint8_t *p = frame + kEth;
    if (be16(p) != 1 || be16(p + 2) != 0x0800 || p[4] != 6 || p[5] != 4)
        return;
    const uint8_t *sender = p + 8;
    const uint32_t senderIp = be32(p + 14), target = be32(p + 24);
    const bool ours = !memcmp(sender, station_, 6) || !memcmp(sender, mac_, 6);
    if (step_ == Step::Probe) {
        // Someone uses the address, or is probing for it at the same moment (RFC 5227).
        const bool probe = be16(p + 6) == 1 && !senderIp && target == address_;
        decline_ |= !ours && (senderIp == address_ || probe);
    } else if (step_ == Step::Bound && be16(p + 6) == 1 && target == address_ &&
               senderIp != address_ && !ours) {
        memcpy(askerMac_, sender, 6);
        askerIp_ = senderIp;
        answer_ = true;
    }
}
size_t LanLease::arpFrame(uint16_t operation, const uint8_t *to, uint32_t sender, uint32_t target,
                          uint8_t *out) const {
    memcpy(out, to, 6);
    memcpy(out + 6, station_, 6);
    put16(out + 12, 0x0806);
    uint8_t *p = out + kEth;
    put16(p, 1);
    put16(p + 2, 0x0800);
    p[4] = 6;
    p[5] = 4;
    put16(p + 6, operation);
    memcpy(p + 8, station_, 6);
    put32(p + 14, sender);
    memcpy(p + 18, operation == 2 ? to : kNobody, 6);
    put32(p + 24, target);
    return kEth + kArp;
}
size_t LanLease::dhcp(uint8_t type, uint8_t *out) const {
    // Everything goes out as a broadcast, renewals and the release included: the server may
    // be anywhere on the network and its MAC address is not known here.
    const bool holding = step_ == Step::Bound || (type == kRelease && step_ == Step::Probe);
    memset(out, 0, kLeaseFrame);
    memcpy(out, kBroadcast, 6);
    memcpy(out + 6, station_, 6);
    put16(out + 12, 0x0800);

    uint8_t *m = out + kDhcp;
    m[0] = 1;  // request
    m[1] = 1;  // Ethernet
    m[2] = 6;
    put32(m + 4, xid_);
    put16(m + 10, 0x8000);  // answer by broadcast: nobody owns the made-up MAC
    if (holding)
        put32(m + 12, address_);
    memcpy(m + 28, mac_, 6);
    memcpy(m + kBootp, kCookie, 4);
    uint8_t *o = m + kOptions;
    const auto option = [&o](uint8_t code, const void *data, size_t size) {
        *o++ = code;
        *o++ = uint8_t(size);
        memcpy(o, data, size);
        o += size;
    };
    const auto ipOption = [&option](uint8_t code, uint32_t ip) {
        uint8_t bytes[4];
        put32(bytes, ip);
        option(code, bytes, 4);
    };
    option(53, &type, 1);
    uint8_t id[7] = {1};
    memcpy(id + 1, mac_, 6);
    option(61, id, sizeof id);
    if (type == kDecline || (type == kRequest && !holding))
        ipOption(50, address_);
    if (type == kDecline || type == kRelease || (type == kRequest && !holding))
        ipOption(54, server_);
    if (type == kDiscover || type == kRequest) {
        option(12, kName, sizeof kName - 1);
        const uint8_t wanted[] = {1, 3, 51, 54};
        option(55, wanted, sizeof wanted);
        const uint8_t largest[] = {2, 64};  // 576 bytes
        option(57, largest, sizeof largest);
    }
    *o = 255;

    uint8_t *ip = out + kEth, *udp = ip + kIpHeader;
    const size_t udpLength = kLeaseFrame - kEth - kIpHeader;
    ip[0] = 0x45;
    put16(ip + 2, unsigned(kIpHeader + udpLength));
    ip[8] = 64;
    ip[9] = 17;
    put32(ip + 12, holding ? address_ : 0);
    put32(ip + 16, 0xffffffff);
    put16(ip + 10, uint16_t(~fold(sum(ip, kIpHeader))));
    put16(udp, 68);
    put16(udp + 2, 67);
    put16(udp + 4, unsigned(udpLength));
    const uint16_t check =
        uint16_t(~fold(sum(udp, udpLength, sum(ip + 12, 8, uint32_t(17 + udpLength)))));
    put16(udp + 6, check ? check : 0xffff);
    return kLeaseFrame;
}
}  // namespace dialup
