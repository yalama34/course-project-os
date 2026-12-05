#include "nodes/RequestReceiver.hpp"
#include "transport/ZmqMessageChannel.hpp"
#include <utility>

RequestReceiver::RequestReceiver(zmq::context_t& context, std::string endpoint, std::string backend)
    : context_(context), endpoint_(std::move(endpoint)), backend_(std::move(backend)) {}

void RequestReceiver::run() {
    ZmqMessageChannel clients(context_, zmq::socket_type::router);
    ZmqMessageChannel workers(context_, zmq::socket_type::dealer);
    clients.bind(endpoint_);
    workers.bind(backend_);
    std::vector<ChannelEvent> events{{&clients, ZMQ_POLLIN}, {&workers, ZMQ_POLLIN}};
    while (running_.load()) {
        poll(events, 100);
        MultipartMessage message;
        if ((events[0].received & ZMQ_POLLIN) && receive(clients, message) && message.size() == 2)
            send(workers, message);
        if ((events[1].received & ZMQ_POLLIN) && receive(workers, message) && message.size() == 2)
            send(clients, message);
    }
}
