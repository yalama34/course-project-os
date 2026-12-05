#pragma once

#include "transport/IPoller.hpp"

class ZmqPoller final : public IPoller {
public:
    int poll(std::vector<ChannelEvent>& events, long timeoutMs) override;
};
