#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

class StatusAnswer {
public:
    StatusAnswer() = default;
    StatusAnswer(
        uint32_t maxOnline,
        uint32_t online, 
        std::vector<std::string> sample,
        std::string desc,
        std::string fav,
        std::string ver,
        std::string disconnectMessage
    );
    uint32_t maxOnline() const { return maxOnline_; }
    uint32_t online() const { return online_; }
    const std::vector<std::string>& sample() const { return sample_; }
    const std::string& description() const { return description_; }
    const std::string& favicon() const { return favicon_; }
    const std::string& version() const { return version_; }
    const std::string& disconnectMessage() const { return disconnectMessage_; }
private:
    uint32_t maxOnline_ = 0;
    uint32_t online_ = 0;
    std::vector<std::string> sample_;
    std::string description_ = "Just a minecraft server!";
    std::string favicon_ = "";
    std::string version_ = "Unknown";
    std::string disconnectMessage_ = "[\"Server unavaliable\"]";
};

class Configuration {
public:
    Configuration() = default;
    Configuration(const std::string& filepath);

    bool isSupportedProtocol(int protocol) const;

    const StatusAnswer& getAnswer(int version) const;
private:
    bool loadFromFile(const std::string& filepath);
    
    std::unordered_set<int> supportedProtocols_;
    StatusAnswer defaultAnswer_;
    std::unordered_map<int, StatusAnswer> versionToAnswer_;
};
