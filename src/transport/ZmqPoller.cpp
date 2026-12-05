#include "transport/ZmqPoller.hpp"
#include "transport/ZmqMessageChannel.hpp"
#include <chrono>
#include <stdexcept>
#include <zmq.hpp>

int ZmqPoller::poll(std::vector<ChannelEvent>& events, long timeoutMs) {
    std::vector<zmq::pollitem_t> items;
    items.reserve(events.size());
    for (auto& event : events) {
        auto* channel = dynamic_cast<ZmqMessageChannel*>(event.channel);
        if (!channel) throw std::invalid_argument("expected ZeroMQ channel");
        items.push_back({channel->socket().handle(), 0, event.requested, 0});
    }
    const int count = zmq::poll(items.data(), items.size(), std::chrono::milliseconds(timeoutMs));
    for (std::size_t i = 0; i < events.size(); ++i) events[i].received = items[i].revents;
    return count;
}
