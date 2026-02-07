
#include <asio/thread_pool.hpp>
#include <format>
#include <sstream>
#include <memory>
#include <functional>
#include "logger.hpp"
#include "read.hpp"
#include "write.hpp"
#include "configuration.hpp"
#include "server.hpp"

using asio::use_awaitable;
using asio::co_spawn;
using asio::detached;

// typedef asio::detail::socket_option::integer<SOL_SOCKET, SO_RCVTIMEO> rcv_timeout_option;
// typedef asio::detail::socket_option::integer<SOL_SOCKET, SO_SNDTIMEO> snd_timeout_option;

struct snd_timeout_option {
    int value;
    template<typename Protocol>
    int level(Protocol const&) const { return SOL_SOCKET; }
    template<typename Protocol>
    int name(Protocol const&) const { return SO_SNDTIMEO; }
    template<typename Protocol>
    int* data(Protocol const&) { return const_cast<int*>(&value); }
    template<typename Protocol>
    const int* data(Protocol const&) const { return &value; }
    template<typename Protocol>
    size_t size(Protocol const&) const { return sizeof(value); }
};

struct rcv_timeout_option {
    int value;
    template<typename Protocol>
    int level(Protocol const&) const { return SOL_SOCKET; }
    template<typename Protocol>
    int name(Protocol const&) const { return SO_RCVTIMEO; }
    template<typename Protocol>
    int* data(Protocol const&) { return const_cast<int*>(&value); }
    template<typename Protocol>
    const int* data(Protocol const&) const { return &value; }
    template<typename Protocol>
    size_t size(Protocol const&) const { return sizeof(value); }
};

Connection::Connection(tcp::socket socket, Configuration* config, std::chrono::steady_clock::duration readTimeout)
    : socket_(std::move(socket)),
        readTimeout_(readTimeout),
        config_(config),
        timeout_timer_(socket_.get_executor()) {
}

Connection::~Connection() {
    try {
        if (socket_.is_open()) {
            socket_.close();
        }
    } catch (...) {
    }
}

void Connection::start() {
    asio::co_spawn(
        socket_.get_executor(),
        [self = shared_from_this()]() -> awaitable<void> {
            try {
                co_await self->handle_connection();
            } catch (const std::exception& e) {
                LOG_ERROR("Connection error: " + std::string(e.what()));
            }
        },
        asio::detached
    );
}

void Connection::start_timeout_timer() {
    timeout_timer_.expires_after(readTimeout_);
    timeout_timer_.async_wait(
        [self = shared_from_this()](const asio::error_code& ec) {
            if (!ec && self->socket_.is_open()) {
                self->timed_out_ = true;
                LOG_WARNING("Connection timeout, closing");
                self->socket_.close();
            }
        }
    );
}

void Connection::reset_timeout_timer() {
    timeout_timer_.cancel();
    if (!timed_out_ && socket_.is_open()) {
        start_timeout_timer();
    }
}

awaitable<void> Connection::writeToSocket(const std::vector<uint8_t>& data) {
    size_t total_sent = 0;
    
    while (total_sent < data.size()) {
        size_t sent = co_await socket_.async_write_some(
            asio::buffer(data.data() + total_sent, data.size() - total_sent),
            use_awaitable
        );
        total_sent += sent;
    }
}

void Connection::sendStatusResponse(const std::string& message) {
    asio::co_spawn(
        socket_.get_executor(),
        [self = shared_from_this(), message]() -> awaitable<void> {
            std::vector<uint8_t> buffer;
            std::vector<uint8_t> packet_data;
            writeVarInt(packet_data, 0x00);
            writeString(packet_data, message);
            
            writeVarInt(buffer, static_cast<int32_t>(packet_data.size()));
            buffer.insert(buffer.end(), packet_data.begin(), packet_data.end());
            
            co_await self->writeToSocket(buffer);
        },
        asio::detached
    );
}

void Connection::sendPongResponse(uint64_t timestamp) {
    asio::co_spawn(
        socket_.get_executor(),
        [self = shared_from_this(), timestamp]() -> awaitable<void> {
            std::vector<uint8_t> buffer;
            writeVarInt(buffer, 9);
            writeVarInt(buffer, 0x01);
            writeLong(buffer, timestamp);
            
            co_await self->writeToSocket(buffer);
        },
        asio::detached
    );
}

Connection::Handshake Connection::handle_handshake(std::istream& stream) {
    Handshake handshake;
    handshake.protocol = ::readVarInt(stream);
    handshake.address = readString(stream);
    handshake.port = readShort(stream);
    handshake.intent = static_cast<HandshakeIntent>(::readVarInt(stream));
    
    LOG_DEBUG("Read handshake. Protocol " + std::to_string(handshake.protocol) + 
        " to " + handshake.address + ":" + std::to_string(handshake.port) +
        " with intent " + std::to_string(handshake.intent)
    );
    
    return handshake;
}

void Connection::handle_status_request(std::istream& stream, Handshake& handshake) {
    LOG_DEBUG("Handle status request");
    
    bool isSupport = config_->isSupportedProtocol(handshake.protocol);
    StatusAnswer answer = config_->getAnswer(handshake.protocol);
    
    std::ostringstream ss;
    ss << "{" <<
        "\"version\":{" <<
            "\"name\":\"" << answer.version() << "\"," <<
            "\"protocol\":" << (isSupport ? handshake.protocol : 0) <<
        "}," <<
        "\"players\":{" <<
            "\"max\":" << answer.maxOnline() << "," <<
            "\"online\":" << answer.online() << "," <<
            "\"sample\": [";
    
    auto sample = answer.sample();
    for (size_t i = 0; i < sample.size(); i++) {
        ss << "{" <<
            "\"name\": \"" << sample[i] << "\"," <<
            "\"id\": \"00000000-0000-0000-0000-000000000000\"" <<
            (i == sample.size() - 1 ? "}" : "},");
    }
    
    ss << "]},"
        "\"description\":{" <<
            "\"text\": \"" << answer.description() << "\"" <<
        "},";
    
    auto favicon = answer.favicon();
    if (!favicon.empty()) {
        ss << "\"favicon\": \"" << favicon << "\",";
    }
    
    ss << "\"enforcesSecureChat\": false}";
    
    sendStatusResponse(ss.str());
}

void Connection::handle_ping(std::istream& stream) {
    LOG_DEBUG("Handle ping request");
    uint64_t timestamp = ::readLong(stream);
    sendPongResponse(timestamp);
}

awaitable<int32_t> Connection::readVarInt() {
    int32_t value = 0;
    int shift = 0;
    
    while (true) {
        uint8_t byte = co_await async_read_byte();
        value |= (byte & SEGMENT_BITS) << shift;
        shift += 7;
        
        if ((byte & CONTINUE_BIT) == 0) {
            break;
        }
        
        if (shift >= 35) {
            throw std::runtime_error("VarInt too large");
        }
    }
    
    co_return value;
}

awaitable<uint8_t> Connection::async_read_byte() {
    co_await asio::async_read(socket_, buffer_, asio::transfer_exactly(1), use_awaitable);
    std::istream stream(&buffer_);
    uint8_t byte = stream.get();
    co_return byte;
}

awaitable<std::vector<uint8_t>> Connection::readPacketData() {
    reset_timeout_timer();

    int32_t packet_length = co_await readVarInt();
    
    LOG_DEBUG("Read packet with length: " + std::to_string(packet_length));
    
    if (packet_length > MAX_PACKET_SIZE) {
        throw std::runtime_error("Packet too large");
    }
    
    if (packet_length == 0) {
        throw std::runtime_error("Zero packet length");
    }

    co_await asio::async_read(socket_, buffer_, 
        asio::transfer_exactly(packet_length), use_awaitable);
    
    std::istream stream(&buffer_);
    std::vector<uint8_t> data(packet_length);
    stream.read(reinterpret_cast<char*>(data.data()), packet_length);
    
    co_return data;
}

awaitable<void> Connection::handle_login(Handshake& handshake) {
    auto packet_data = co_await readPacketData();
    std::istringstream stream(
        std::string(reinterpret_cast<char*>(packet_data.data()),
        packet_data.size())
    );
    int32_t packet_id = ::readVarInt(stream);
    if (packet_id != 0x00) {
        LOG_WARNING("Unknown packet ID at login session: " + std::to_string(packet_id));
        co_return;
    }
    std::string username = readString(stream);
    LOG_WARNING("Login request from " + socket_.remote_endpoint().address().to_string() + " with username " + username);
    sendStatusResponse(config_->getAnswer(handshake.protocol).disconnectMessage());
    co_return;
}

awaitable<void> Connection::handle_status(Handshake& handshake) {
    LOG_DEBUG("Switch to status");
    
    while (true) {
        auto packet_data = co_await readPacketData();
        std::istringstream stream(std::string(
            reinterpret_cast<char*>(packet_data.data()), packet_data.size()));
        
        int32_t packet_id = ::readVarInt(stream);
        
        switch (packet_id) {
            case 0x00:
                handle_status_request(stream, handshake);
                break;
            case 0x01:
                handle_ping(stream);
                co_return;
            default:
                LOG_WARNING("Unknown packet ID in status session: " + std::to_string(packet_id));
                co_return;
        }
    }
}

awaitable<void> Connection::handle_connection() {
    try {
        asio::error_code ec;
        socket_.set_option(snd_timeout_option{ 1000 });
        socket_.set_option(rcv_timeout_option{ 1000 });

        start_timeout_timer();

        auto packet_data = co_await readPacketData();
        std::istringstream stream(std::string(
            reinterpret_cast<char*>(packet_data.data()), packet_data.size()));
        
        int32_t packet_id = ::readVarInt(stream);
        
        if (packet_id != 0) {
            LOG_WARNING("Unexpected handshake packet ID: " + std::to_string(packet_id));
            co_return;
        }
        
        Handshake handshake = handle_handshake(stream);
        
        switch (handshake.intent) {
            case Status:
                co_await handle_status(handshake);
                break;
            default:
                co_await handle_login(handshake);
                break;
        }
    } catch (const std::exception& e) {
        LOG_ERROR(std::string("Connection error: ") + e.what());
    }
    
    if (socket_.is_open()) {
        socket_.close();
    }
}

Server::Server(asio::io_context& io_context, asio::thread_pool& pool, unsigned short port, Configuration config, size_t maxPacketSize, std::chrono::steady_clock::duration readTimeout)
    : io_context_(io_context),
      acceptor_(io_context, tcp::endpoint(tcp::v4(), port)),
      pool_(pool),
      config_(config),
      readTimeout_(readTimeout) {
}

void Server::start_accept() {
    acceptor_.async_accept(
        [this](const asio::error_code& error, tcp::socket socket) {
            if (!error) {
                std::make_shared<Connection>(std::move(socket), &config_, readTimeout_)->start();
            }
            start_accept();
        }
    );
}
