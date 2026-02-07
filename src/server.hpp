#pragma once

#include <asio.hpp>
#include <string>
#include "configuration.hpp"
#include "read.hpp"
#include "write.hpp"
#include "logger.hpp"

class Config;
struct StatusAnswer;

using asio::ip::tcp;
using asio::awaitable;

class Connection : public std::enable_shared_from_this<Connection> {
private:
    tcp::socket socket_;
    asio::streambuf buffer_;
    asio::steady_timer timeout_timer_;
    bool timed_out_ = false;
    Configuration* config_;
    std::chrono::steady_clock::duration readTimeout_;
    int32_t online_ = 0;
    static constexpr size_t BUFFER_SIZE = 4096;

    static constexpr size_t MAX_PACKET_SIZE = 32767;
    static constexpr uint8_t SEGMENT_BITS = 0x7F;
    static constexpr uint8_t CONTINUE_BIT = 0x80;

    void start_timeout_timer();
    void reset_timeout_timer();
    
public:
    Connection(tcp::socket socket, Configuration* config, std::chrono::steady_clock::duration readTimeout, int32_t online);
    ~Connection();
    
    void start();
    
private:
    enum HandshakeIntent {
        Status = 1,
        Login = 2,
        Transfer = 3
    };
    
    struct Handshake {
        int protocol;
        uint16_t port;
        std::string address;
        HandshakeIntent intent;
    };
    
    awaitable<void> writeToSocket(const std::vector<uint8_t>& data);
    void sendStatusResponse(const std::string& message);
    void sendPongResponse(uint64_t timestamp);
    
    Handshake handle_handshake(std::istream& stream);
    void handle_status_request(std::istream& stream, Handshake& handshake);
    void handle_ping(std::istream& stream);
    
    awaitable<int32_t> readVarInt();
    awaitable<uint8_t> async_read_byte();
    awaitable<std::vector<uint8_t>> readPacketData();
    
    awaitable<void> handle_status(Handshake& handshake);
    awaitable<void> handle_login(Handshake& handshake);
    awaitable<void> handle_connection();
};

class Server {
private:
    asio::io_context& io_context_;
    tcp::acceptor acceptor_;
    asio::thread_pool& pool_;
    Configuration config_;
    size_t maxPacketSize_;
    std::chrono::steady_clock::duration readTimeout_;
    volatile int32_t online_ = 0;
    
public:
    Server(asio::io_context& io_context, asio::thread_pool& pool, unsigned short port, Configuration config, size_t maxPacketSize, std::chrono::steady_clock::duration readTimeout);
    void start_accept();
    void updateOnline(int32_t online);
};
