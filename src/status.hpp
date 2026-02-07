#pragma once

#include <string>
#include "server.hpp"

class OnlineProvider {
public:
    virtual int32_t fetchOnline() = 0;
};

class HttpChecker {
public:
    HttpChecker(asio::io_context& io_context, OnlineProvider& provider, Server& server, std::chrono::seconds interval);
    
    ~HttpChecker();

    void start_check();
    
    void stop();
    
private:
    
    void check_status();
    
    asio::steady_timer timer_;
    OnlineProvider& provider_;
    Server& server_;
    std::chrono::seconds interval_;
    bool stopped_;
};

class StaticOnlineProvider : public OnlineProvider {
private:
    const int32_t online_;
public:
    StaticOnlineProvider(const int32_t online) : online_(online) {}

    int32_t fetchOnline() { return online_; }
};

class HttpOnlineProvider : public OnlineProvider {
private:
    const std::string host_;
    const std::string port_;
    const std::string path_;
public:
    HttpOnlineProvider(const std::string host, std::string port, std::string path) : host_(host), port_(port), path_(path) {}

    int32_t fetchOnline();
};