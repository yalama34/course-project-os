#include "nodes/Worker.hpp"
#include "protocol/TransportMessage.hpp"
#include "transport/ZmqMessageChannel.hpp"
#include <stdexcept>
#include <utility>

namespace {
MessageFrame frame(const std::string& value) { return {value.begin(), value.end()}; }
std::string text(const MessageFrame& value) { return {value.begin(), value.end()}; }
}

Worker::Worker(zmq::context_t& context, ServerState& state, std::string backend)
    : context_(context), state_(state), backend_(std::move(backend)) {}

void Worker::run() {
    ZmqMessageChannel channel(context_, zmq::socket_type::dealer);
    channel.connect(backend_);
    std::vector<ChannelEvent> events{{&channel, ZMQ_POLLIN}};
    while (running_.load()) {
        poll(events, 100);
        MultipartMessage message;
        if ((events[0].received & ZMQ_POLLIN) && receive(channel, message) && message.size() == 2)
            process(channel, message);
    }
}

void Worker::process(IMessageChannel& channel, const MultipartMessage& message) {
    TransportMessage request;
    StateResult result;
    std::string body;
    std::string group;
    try {
        request = deserializeMessage(message[1]);
        if (request.status != ResponseStatus::Request || request.requestId == 0)
            throw std::runtime_error("invalid request header");
        BinaryReader reader(request.payload);
        std::string first, second;
        switch (request.type) {
        case MessageType::Login:
            first = reader.readString(); break;
        case MessageType::Logout:
            break;
        case MessageType::CreateGroup:
            first = reader.readString(); break;
        case MessageType::SendPrivateMessage:
        case MessageType::AddGroupMember:
        case MessageType::SendGroupMessage:
            first = reader.readString(); second = reader.readString(); break;
        default:
            throw std::runtime_error("invalid request type");
        }
        if (reader.remaining() != 0) throw std::runtime_error("extra request data");
        const auto route = text(message[0]);
        switch (request.type) {
        case MessageType::Login: result = state_.login(route, first); break;
        case MessageType::Logout: result = state_.logout(route); break;
        case MessageType::CreateGroup: result = state_.createGroup(route, first); break;
        case MessageType::AddGroupMember: result = state_.addMember(route, first, second); break;
        case MessageType::SendPrivateMessage: result = state_.privateRecipients(route, first); body = second; break;
        case MessageType::SendGroupMessage: result = state_.groupRecipients(route, first); group = first; body = second; break;
        default: throw std::runtime_error("invalid request type");
        }
    } catch (const std::exception& error) {
        result = {false, error.what(), {}, {}};
    }
    if (result.ok && (request.type == MessageType::SendPrivateMessage || request.type == MessageType::SendGroupMessage)) {
        BinaryWriter payload;
        payload.writeString(result.sender);
        if (request.type == MessageType::SendGroupMessage) payload.writeString(group);
        payload.writeString(body);
        TransportMessage event{0, request.type == MessageType::SendGroupMessage ? MessageType::GroupMessage : MessageType::PrivateMessage,
                               ResponseStatus::Event, payload.data()};
        for (const auto& route : result.routes) send(channel, {frame(route), serializeMessage(event)});
    }
    BinaryWriter payload;
    payload.writeString(result.message);
    TransportMessage response{request.requestId, request.type, result.ok ? ResponseStatus::Ok : ResponseStatus::Error, payload.data()};
    send(channel, {message[0], serializeMessage(response)});
}
