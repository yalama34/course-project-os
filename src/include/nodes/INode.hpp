#pragma once

#include "transport/IPoller.hpp"
#include <vector>

class INode {
public:
    virtual ~INode() = default;
    virtual void run() = 0;
    virtual void stop() = 0;
    virtual bool send(IMessageChannel& channel, const MultipartMessage& message) = 0;
    virtual bool receive(IMessageChannel& channel, MultipartMessage& message) = 0;
    virtual int poll(std::vector<ChannelEvent>& events, long timeoutMs) = 0;
};
