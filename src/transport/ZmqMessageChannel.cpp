#include "transport/ZmqMessageChannel.hpp"
#include <stdexcept>

ZmqMessageChannel::ZmqMessageChannel(zmq::context_t& context, zmq::socket_type type)
    : socket_(context, type) {
    socket_.set(zmq::sockopt::linger, 0);
    socket_.set(zmq::sockopt::sndtimeo, 1000);
}

void ZmqMessageChannel::bind(const std::string& address) { socket_.bind(address); }
void ZmqMessageChannel::connect(const std::string& address) { socket_.connect(address); }

bool ZmqMessageChannel::send(const MultipartMessage& message, bool nonBlocking) {
    if (message.empty()) throw std::invalid_argument("empty multipart message");
    for (std::size_t i = 0; i < message.size(); ++i) {
        auto flags = nonBlocking ? zmq::send_flags::dontwait : zmq::send_flags::none;
        if (i + 1 < message.size()) flags = flags | zmq::send_flags::sndmore;
        if (!socket_.send(zmq::buffer(message[i]), flags)) {
            if (i != 0) throw std::runtime_error("partial multipart send");
            return false;
        }
    }
    return true;
}

bool ZmqMessageChannel::receive(MultipartMessage& message, bool nonBlocking) {
    MultipartMessage result;
    do {
        zmq::message_t frame;
        auto flags = result.empty() && nonBlocking ? zmq::recv_flags::dontwait : zmq::recv_flags::none;
        if (!socket_.recv(frame, flags)) return false;
        const auto* begin = static_cast<const std::uint8_t*>(frame.data());
        if (frame.size() == 0) result.emplace_back();
        else result.emplace_back(begin, begin + frame.size());
    } while (socket_.get(zmq::sockopt::rcvmore));
    message = std::move(result);
    return true;
}
