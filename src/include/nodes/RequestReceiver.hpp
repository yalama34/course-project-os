#pragma once

#include "nodes/NodeBase.hpp"
#include <string>
#include <zmq.hpp>

class RequestReceiver final : public NodeBase {
public:
    RequestReceiver(zmq::context_t& context, std::string endpoint, std::string backend);
    void run() override;
private:
    zmq::context_t& context_;
    std::string endpoint_;
    std::string backend_;
};
