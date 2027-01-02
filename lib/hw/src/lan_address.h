#pragma once
#include <lwip/netif.h>
#include <atomic>
#include "lan_lease.h"

namespace hw {
// The second address on the Wi-Fi network for PPP with AT&L1: runs dialup::LanLease on
// lwIP's TCP/IP task and, only while it runs, looks at the frames the Wi-Fi interface
// receives. Packets for the address are then forwarded by lwIP (hw::InternetNetwork).
class LanAddress : public dialup::LanAddress {
public:
    void begin() override;
    void end() override;
    dialup::LeaseState state() const override;
    uint32_t address() const override { return address_; }
    void mac(uint8_t out[6]) const override;
    void poll(uint32_t now);
    bool idle() const { return !wanted_ && !running_ && !scheduled_; }

private:
    static void work(void *self);
    static err_t receive(pbuf *packet, netif *interface);
    static err_t inspect(pbuf *packet, netif *interface);
    void schedule();
    void process();
    void start();
    void stop();
    void pump();
    void transmit(size_t length);
    void publish(dialup::LeaseState state);

    // Touched only on the TCP/IP task.
    dialup::LanLease lease_;
    netif *wifi_ = nullptr;
    uint32_t run_ = 0;
    uint8_t frame_[dialup::kLeaseFrame] = {};

    uint32_t polledAt_ = 0;  // touched only on the loop task
    // Each begin() is a new run. published_ holds the run with its state, so the last
    // words of an earlier run are never taken for the new one's.
    std::atomic<uint32_t> wantedRun_{0}, published_{0}, stationIp_{0}, address_{0};
    std::atomic<bool> wanted_{false}, running_{false}, scheduled_{false};
};
}  // namespace hw
