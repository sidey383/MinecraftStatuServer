#include <asio.hpp>
#include "status.hpp"

using asio::ip::tcp;
using asio::awaitable;

typedef asio::detail::socket_option::integer<SOL_SOCKET, SO_RCVTIMEO> rcv_timeout_option;
typedef asio::detail::socket_option::integer<SOL_SOCKET, SO_SNDTIMEO> snd_timeout_option;

HttpChecker::HttpChecker(asio::io_context& io_context, 
                OnlineProvider& provider,
                Server& server,
                std::chrono::seconds interval)
        : timer_(io_context)
        , provider_(provider)
        , server_(server)
        , interval_(interval)
        , stopped_(false)
    {}

HttpChecker::~HttpChecker() {
    stop();
}
void HttpChecker::start_check() {
    if (stopped_) return;
    
    timer_.expires_after(interval_);
    timer_.async_wait([this](const asio::error_code& ec) {
        if (!ec && !stopped_) {
            check_status();
        }
    });
}

void HttpChecker::stop() {
    stopped_ = true;
    timer_.cancel();
}

void HttpChecker::check_status() {
    try {
        LOG_DEBUG("Online status request");
        int32_t online = provider_.fetchOnline();
        server_.updateOnline(online);
        LOG_DEBUG("Fetch online " + std::to_string(online));
    } catch (const std::exception& e) {
        LOG_ERROR("HTTP check failed: " + std::string(e.what()));
    }
    start_check();
}

int32_t HttpOnlineProvider::fetchOnline() {
    try {
        asio::io_context io_context;
        asio::ip::tcp::socket socket(io_context);
        asio::ip::tcp::resolver resolver(io_context);

        auto endpoints = resolver.resolve(host_, port_);
        asio::connect(socket, endpoints);

        socket.set_option(snd_timeout_option{ 1000 });
        socket.set_option(rcv_timeout_option{ 1000 });
        
        std::string request = "GET " + path_ + " HTTP/1.1\r\n"
                             "Host: " + host_ + "\r\n"
                             "Connection: close\r\n\r\n";
        
        asio::write(socket, asio::buffer(request));
        
        std::string response;
        char buf[1024];
        asio::error_code ec;
        
        while (size_t len = socket.read_some(asio::buffer(buf), ec)) {
            response.append(buf, len);
        }
        
        LOG_DEBUG("Status answer " + response);
        size_t body_pos = response.find("\r\n\r\n");
        if (body_pos != std::string::npos) {
            std::string body = response.substr(body_pos + 4);
            return std::stoi(body);
        } else {
            return std::stoi(response);
        }
    } catch (const std::exception& e) {
        LOG_WARNING("Status request failed " + std::string(e.what()));
        return 0;
    }
}