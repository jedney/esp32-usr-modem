// The call summary the login page shows before anyone logs in. Anyone on the network can read
// it, so it holds these fields only. No Arduino or socket dependencies.
#pragma once
#include <cstdint>
#include <string>

namespace webinterface {
struct CallStatus {
    bool online = false;  // connected: dialling and ringing do not count
    bool incoming = false;
    const char *mode = "";  // static text: telnet, raw, ssh, ppp or slip
    char number[12] = {};   // the number dialled; empty for a host dialled directly
    char host[64] = {};     // empty for PPP and SLIP
    uint16_t port = 0;
    char ip[16] = {};  // the other end, or the computer's own address in a PPP or SLIP call
    uint32_t seconds = 0;
};
// The reply to GET /api/call. Only {"online":false} while there is no connected call.
std::string callStatusJson(const CallStatus &call);
}  // namespace webinterface
