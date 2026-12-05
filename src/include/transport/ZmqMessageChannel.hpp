#pragma once

#include "transport/IMessageChannel.hpp"
#include <zmq.hpp>

class ZmqMessageChannel final : public IMessageChannel {
public:
    ZmqMessageChannel(zmq::context_t& context, zmq::socket_type type);
    void bind(const std::string& address) override;
    void connect(const std::string& address) override;
    bool send(const MultipartMessage& message, bool nonBlocking = false) override;
    bool receive(MultipartMessage& message, bool nonBlocking = false) override;
    zmq::socket_t& socket() { return socket_; }

private:
    zmq::socket_t socket_;
};
