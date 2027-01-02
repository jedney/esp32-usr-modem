#include "lan_address.h"
#include <WiFi.h>
#include <esp_random.h>
#include <lwip/tcpip.h>
#include <netif/ethernet.h>

namespace hw {
namespace {
LanAddress *active = nullptr;  // set and read on the TCP/IP task

bool exists(const netif *wanted) {
    const netif *each;
    NETIF_FOREACH(each) {
        if (each == wanted)
            return true;
    }
    return false;
}
}  // namespace

void LanAddress::begin() {
    stationIp_ = uint32_t(WiFi.localIP());
    ++wantedRun_;
    wanted_ = true;
    schedule();
}
void LanAddress::end() {
    wanted_ = false;
    schedule();
}
dialup::LeaseState LanAddress::state() const {
    if (!wanted_)
        return dialup::LeaseState::Idle;
    const uint32_t published = published_;
    return published >> 8 == (wantedRun_ & 0xffffff) ? dialup::LeaseState(published & 0xff)
                                                     : dialup::LeaseState::Waiting;
}
void LanAddress::mac(uint8_t out[6]) const {
    uint8_t station[6] = {};
    WiFi.macAddress(station);
    dialup::leaseMac(station, out);
}
void LanAddress::poll(uint32_t now) {
    if ((!wanted_ && !running_) || now - polledAt_ < 50)
        return;
    polledAt_ = now;
    schedule();
}
void LanAddress::schedule() {
    bool expected = false;
    if (scheduled_.compare_exchange_strong(expected, true) &&
        tcpip_try_callback(work, this) != ERR_OK)
        scheduled_ = false;  // the next poll tries again
}
void LanAddress::work(void *self) {
    auto &lan = *static_cast<LanAddress *>(self);
    lan.scheduled_ = false;  // first: a request made from here on schedules another pass
    lan.process();
}
void LanAddress::process() {
    const uint32_t wanted = wantedRun_;
    if (running_ && (!wanted_ || wanted != run_))
        stop();
    if (wanted_ && wanted != run_) {
        run_ = wanted;
        start();
    }
    if (running_)
        pump();
}
void LanAddress::start() {
    netif *wifi;
    NETIF_FOREACH(wifi) {
        if ((wifi->flags & NETIF_FLAG_ETHARP) && netif_ip4_addr(wifi)->addr == stationIp_)
            break;
    }
    // Frames are only diverted from lwIP's own input function, which inspect() stands in for.
    if (!wifi || wifi->input != tcpip_input) {
        publish(dialup::LeaseState::Failed);
        return;
    }
    wifi_ = wifi;
    lease_.start(wifi->hwaddr, lwip_ntohl(netif_ip4_addr(wifi)->addr),
                 lwip_ntohl(netif_ip4_netmask(wifi)->addr), esp_random(), millis());
    active = this;
    running_ = true;
    wifi->input = receive;
}
void LanAddress::stop() {
    // The interface can be gone by now (Wi-Fi off), or back with a new input function.
    const bool here = exists(wifi_);
    const size_t length = lease_.stop(frame_, sizeof frame_);
    if (here && length)
        transmit(length);
    if (here && wifi_->input == receive)
        wifi_->input = tcpip_input;
    active = nullptr;
    wifi_ = nullptr;
    running_ = false;
}
void LanAddress::pump() {
    if (!exists(wifi_)) {
        publish(dialup::LeaseState::Failed);
        return;
    }
    while (const size_t length = lease_.poll(millis(), frame_, sizeof frame_))
        transmit(length);
    address_ = lease_.address();
    publish(lease_.state());
}
void LanAddress::publish(dialup::LeaseState state) {
    published_ = run_ << 8 | uint32_t(state);
}
void LanAddress::transmit(size_t length) {
    pbuf *packet = pbuf_alloc(PBUF_RAW_TX, uint16_t(length), PBUF_RAM);
    if (!packet)
        return;  // everything that matters is sent again
    if (pbuf_take(packet, frame_, uint16_t(length)) == ERR_OK)
        wifi_->linkoutput(wifi_, packet);
    pbuf_free(packet);
}
// Runs on the Wi-Fi driver's task, in place of tcpip_input().
err_t LanAddress::receive(pbuf *packet, netif *interface) {
    return tcpip_inpkt(packet, interface, inspect);
}
// Runs on the TCP/IP task, in place of ethernet_input(). Frames already queued when the
// call ends still arrive here.
err_t LanAddress::inspect(pbuf *packet, netif *interface) {
    // The Wi-Fi driver copies each frame into one buffer (CONFIG_LWIP_L2_TO_L3_COPY).
    if (active && active->wifi_ == interface && packet->len == packet->tot_len) {
        const bool taken = active->lease_.input(static_cast<const uint8_t *>(packet->payload),
                                                packet->len, millis());
        active->pump();
        if (taken) {
            pbuf_free(packet);
            return ERR_OK;
        }
    }
    return ethernet_input(packet, interface);
}
}  // namespace hw
