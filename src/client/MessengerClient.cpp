#include "client/MessengerClient.hpp"
#include <chrono>
#include <stdexcept>

MessengerClient::MessengerClient(const std::string& endpoint)
    : channel_(context_, zmq::socket_type::dealer) {
    channel_.connect(endpoint);
}
std::uint64_t MessengerClient::request(MessageType type, const std::vector<std::string>& fields) {
    if (nextRequestId_ == 0) throw std::overflow_error("request identifiers exhausted");
    BinaryWriter writer;
    for (const auto& field : fields) writer.writeString(field);
    const auto id = nextRequestId_++;
    TransportMessage message{id, type, ResponseStatus::Request, writer.data()};
    channel_.send({serializeMessage(message)});
    return id;
}
bool MessengerClient::receive(TransportMessage& message, long timeoutMs) {
    zmq::pollitem_t item{channel_.socket().handle(), 0, ZMQ_POLLIN, 0};
    if (zmq::poll(&item, 1, std::chrono::milliseconds(timeoutMs)) == 0 || !(item.revents & ZMQ_POLLIN)) return false;
    MultipartMessage frames;
    if (!channel_.receive(frames, true)) return false;
    if (frames.size() != 1) throw std::runtime_error("invalid server message frames");
    message = deserializeMessage(frames[0]);
    return true;
}
