#pragma once

#include "transport/IMessageChannel.hpp"
#include <vector>

struct ChannelEvent {
    IMessageChannel* channel;
    short requested;
    short received = 0;
};

class IPoller {
public:
    virtual ~IPoller() = default;
    virtual int poll(std::vector<ChannelEvent>& events, long timeoutMs) = 0;
};
