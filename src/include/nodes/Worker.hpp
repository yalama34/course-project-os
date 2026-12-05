#pragma once

#include "nodes/NodeBase.hpp"
#include "server/ServerState.hpp"
#include <string>
#include <zmq.hpp>

class Worker final : public NodeBase {
public:
    Worker(zmq::context_t& context, ServerState& state, std::string backend);
    void run() override;
private:
    void process(IMessageChannel& channel, const MultipartMessage& message);
    zmq::context_t& context_;
    ServerState& state_;
    std::string backend_;
};
