#include "configuration.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>

StatusAnswer::StatusAnswer(uint32_t maxOnline, uint32_t online,
                        std::vector<std::string> sample,
                        std::string desc, std::string fav, std::string ver,
                        std::string disconnectMessage)
    : maxOnline_(maxOnline), online_(online),
      sample_(std::move(sample)), description_(std::move(desc)),
      favicon_(std::move(fav)), version_(std::move(ver)),
      disconnectMessage_(disconnectMessage) {}

Configuration::Configuration(const std::string& filepath) {
    if (!loadFromFile(filepath)) {
        throw std::runtime_error("Failed to load configuration from " + filepath);
    }
}

bool Configuration::loadFromFile(const std::string& filepath) {
    try {
        std::ifstream file(filepath);
        if (!file.is_open()) {
            std::cerr << "Cannot open config file: " << filepath << std::endl;
            return false;
        }
        
        nlohmann::json config;
        file >> config;

        if (config.contains("supported_protocols") && config["supported_protocols"].is_array()) {
            for (const auto& proto : config["supported_protocols"]) {
                if (proto.is_number()) {
                    supportedProtocols_.insert(proto.get<int>());
                }
            }
        }

        if (config.contains("status_answers")) {
            const auto& answers = config["status_answers"];

            if (answers.contains("default")) {
                const auto& def = answers["default"];
                defaultAnswer_ = StatusAnswer(
                    def.value("max_online", 100),
                    def.value("online", 0),
                    def.value("sample", std::vector<std::string>{}),
                    def.value("description", "Minecraft Server"),
                    def.value("favicon", ""),
                    def.value("version", "unknown"),
                    def.value("disconnectMessage", "[\"Server unavaliable\"]")
                );
            }

            if (answers.contains("version_mapping") && answers["version_mapping"].is_array()) {
                for (const auto& mapping : answers["version_mapping"]) {
                    if (mapping.contains("versions") && mapping["versions"].is_array() &&
                        mapping.contains("answer")) {
                        
                        const auto& answerJson = mapping["answer"];
                        StatusAnswer answer(
                            answerJson.value("max_online", 100),
                            answerJson.value("online", 0),
                            answerJson.value("sample", std::vector<std::string>{}),
                            answerJson.value("description", "Minecraft Server"),
                            answerJson.value("favicon", ""),
                            answerJson.value("version", "1.0.0"),
                            answerJson.value("disconnectMessage", "[\"Server unavaliable\"]")
                        );

                        for (const auto& version : mapping["versions"]) {
                            if (version.is_number()) {
                                versionToAnswer_[version.get<int>()] = answer;
                            }
                        }
                    }
                }
            }
        }
        
        return true;
        
    } catch (const nlohmann::json::exception& e) {
        std::cerr << "JSON parsing error: " << e.what() << std::endl;
        return false;
    } catch (const std::exception& e) {
        std::cerr << "Error loading config: " << e.what() << std::endl;
        return false;
    }
}

bool Configuration::isSupportedProtocol(int protocol) const {
    return supportedProtocols_.find(protocol) != supportedProtocols_.end();
}

const StatusAnswer& Configuration::getAnswer(int version) const {
    auto it = versionToAnswer_.find(version);
    if (it != versionToAnswer_.end()) {
        return it->second;
    }
    return defaultAnswer_;
}
