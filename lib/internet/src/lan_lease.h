// An address of the computer's own on the Wi-Fi network, for PPP with AT&L1 (spec 3.6).
//
// A Wi-Fi station can only send from its own MAC address, so the modem cannot bridge the
// computer on to the network. Instead it leases a second address from the network's DHCP
// server and answers ARP for it (proxy ARP). The lease is asked for under a made-up MAC
// address, so the server sees a separate device; the frames still come from the station.
//
// LanLease is the protocol only: Ethernet frames in and out, and the time as an argument.
// The board's side is hw::LanAddress (lib/hw).
#pragma once
#include <cstddef>
#include <cstdint>

namespace dialup {
enum class LeaseState : uint8_t { Idle, Waiting, Bound, Failed };

// What the dialler needs from the board.
class LanAddress {
public:
    virtual ~LanAddress() = default;
    virtual void begin() = 0;  // starts asking for an address (again)
    virtual void end() = 0;    // releases it
    virtual LeaseState state() const = 0;
    virtual uint32_t address() const = 0;        // valid while Bound; 10.0.0.1 == 0x0a000001
    virtual void mac(uint8_t out[6]) const = 0;  // the made-up MAC, for a DHCP reservation
};

constexpr size_t kLeaseFrame = 342;  // the longest frame LanLease sends

// The MAC address the lease is asked for under: the station's with the "locally
// administered" bit changed, so it never clashes with a real device and never changes.
void leaseMac(const uint8_t station[6], uint8_t out[6]);

class LanLease {
public:
    void start(const uint8_t station[6], uint32_t stationIp, uint32_t mask, uint32_t xid,
               uint32_t now);
    // Ends the lease. Writes the DHCPRELEASE to send and returns its length, or 0.
    size_t stop(uint8_t *out, size_t cap);
    // Writes the next frame that is due and returns its length, or 0 if none is.
    size_t poll(uint32_t now, uint8_t *out, size_t cap);
    // Looks at a received Ethernet frame. True if it was a DHCP reply for this lease,
    // which nothing else should see.
    bool input(const uint8_t *frame, size_t length, uint32_t now);
    LeaseState state() const;
    uint32_t address() const { return address_; }

private:
    enum class Step : uint8_t { Idle, Discover, Request, Probe, Bound, Failed };
    void discover(uint32_t now);
    void arp(const uint8_t *frame, size_t length, uint32_t now);
    size_t dhcp(uint8_t type, uint8_t *out) const;
    size_t arpFrame(uint16_t operation, const uint8_t *to, uint32_t sender, uint32_t target,
                    uint8_t *out) const;

    Step step_ = Step::Idle;
    uint8_t station_[6] = {}, mac_[6] = {}, askerMac_[6] = {};
    uint32_t stationIp_ = 0, mask_ = 0, xid_ = 0;
    uint32_t address_ = 0, server_ = 0, router_ = 0, askerIp_ = 0;
    uint32_t leaseMs_ = 0;      // 0 = for ever
    uint32_t boundAt_ = 0;      // when the running lease was asked for
    uint32_t sentAt_ = 0;       // the last DISCOVER, REQUEST, probe or announcement
    uint32_t requestedAt_ = 0;  // the last REQUEST
    uint32_t toldAt_ = 0;       // the last ARP request to the router
    uint8_t requests_ = 0;      // DISCOVERs and REQUESTs since start()
    uint8_t arps_ = 0;          // probes, then announcements, sent
    bool due_ = false, answer_ = false, decline_ = false, renewing_ = false, told_ = false;
};
}  // namespace dialup
