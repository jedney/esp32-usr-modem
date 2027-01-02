#include "call_status.h"
#include <cstring>
#include "web_policy.h"

namespace webinterface {
namespace {
// "1 (bbs.example.com:2323)", "bbs.example.com" or "666". The usual port is left out.
std::string dialled(const CallStatus &call) {
    std::string host = call.host;
    const uint16_t usual = strcmp(call.mode, "ssh") == 0 ? 22 : 23;
    if (!host.empty() && call.port && call.port != usual) {
        host += ":" + std::to_string(call.port);
    }
    if (!*call.number || host.empty()) {
        return *call.number ? call.number : host;
    }
    return std::string(call.number) + " (" + host + ")";
}
}  // namespace
std::string callStatusJson(const CallStatus &call) {
    if (!call.online) {
        return "{\"online\":false}";
    }
    return std::string("{\"online\":true,\"incoming\":") + (call.incoming ? "true" : "false") +
           ",\"mode\":" + jsonString(call.mode) +
           ",\"dialled\":" + jsonString(call.incoming ? "" : dialled(call).c_str()) +
           ",\"ip\":" + jsonString(call.ip) + ",\"seconds\":" + std::to_string(call.seconds) + "}";
}
}  // namespace webinterface
