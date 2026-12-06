#pragma once

#include "protocol/TransportMessage.hpp"
#include "transport/ZmqMessageChannel.hpp"
#include <cstdint>
#include <string>
#include <vector>

class MessengerClient {
public:
    explicit MessengerClient(const std::string& endpoint);
    std::uint64_t request(MessageType type, const std::vector<std::string>& fields = {});
    bool receive(TransportMessage& message, long timeoutMs);
    zmq::socket_t& socket() { return channel_.socket(); }
private:
    zmq::context_t context_{1};
    ZmqMessageChannel channel_;
    std::uint64_t nextRequestId_ = 1;
};
