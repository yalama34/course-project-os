#pragma once

#include "nodes/INode.hpp"
#include "transport/ZmqPoller.hpp"
#include <atomic>

class NodeBase : public INode {
public:
    void stop() override { running_.store(false); }
    bool send(IMessageChannel& channel, const MultipartMessage& message) override {
        return channel.send(message);
    }
    bool receive(IMessageChannel& channel, MultipartMessage& message) override {
        return channel.receive(message, true);
    }
    int poll(std::vector<ChannelEvent>& events, long timeoutMs) override {
        return poller_.poll(events, timeoutMs);
    }
protected:
    std::atomic<bool> running_{true};
private:
    ZmqPoller poller_;
};
