#include <asio.hpp>
#include <asio/thread_pool.hpp>
#include <format>
#include <string>
#include <sstream>
#include <memory>
#include <functional>
#include <chrono>
#include "logger.hpp"
#include "configuration.hpp"
#include "server.hpp"
#include "status.hpp"

using asio::ip::tcp;
using asio::awaitable;
using asio::co_spawn;
using asio::detached;
using asio::use_awaitable;


std::unordered_map<std::string, std::string> parseCommandLineArgs(int argc, char* argv[]) {
    std::unordered_map<std::string, std::string> args;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg.size() > 2 && arg.substr(0, 2) == "--") {
            size_t equalsPos = arg.find('=');
            
            if (equalsPos != std::string::npos) {
                std::string key = arg.substr(2, equalsPos - 2);
                std::string value = arg.substr(equalsPos + 1);
                args[key] = value;
            } else {
                std::string key = arg.substr(2);
                args[key] = "true";

                if (i + 1 < argc && argv[i + 1][0] != '-') {
                    args[key] = argv[i + 1];
                    ++i;
                }
            }
        }
        else if (arg.size() > 1 && arg[0] == '-') {
            std::string key = arg.substr(1);

            if (i + 1 < argc && argv[i + 1][0] != '-') {
                args[key] = argv[i + 1];
                ++i;
            } else {
                args[key] = "true";
            }
        }
    }
    
    return args;
}

std::unordered_map<std::string, std::string> getEnvironmentVariables() {
    std::unordered_map<std::string, std::string> envVars;

    extern char** environ;
    
    for (char** env = environ; *env != nullptr; ++env) {
        std::string envStr = *env;
        size_t equalsPos = envStr.find('=');
        
        if (equalsPos != std::string::npos) {
            std::string key = envStr.substr(0, equalsPos);
            std::string value = envStr.substr(equalsPos + 1);
            envVars[key] = value;
        }
    }
    
    return envVars;
}
LogLevel parseLogLevel(const std::string& levelStr) {
    std::string lower = levelStr;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    
    if (lower == "debug" || lower == "3") return LogLevel::LOG_DEBUG;
    if (lower == "info" || lower == "2") return LogLevel::LOG_INFO;
    if (lower == "warning" || lower == "1") return LogLevel::LOG_WARNING;
    if (lower == "error" || lower == "0") return LogLevel::LOG_ERROR;
    
    return LogLevel::LOG_INFO;
}

OnlineProvider* getOnlineProvider(int argc, char* argv[]) {
    auto cmdArgs = parseCommandLineArgs(argc, argv);
    auto envVars = getEnvironmentVariables();
    std::string host;
    std::string port = "8080";
    std::string path = "/api/online";
    int32_t online = 0;
    if (cmdArgs.count("status-host") > 0) {
        host = cmdArgs["status-host"];
    } else if (envVars.count("STATUS_SERVER_HOST") > 0) {
        host = envVars["STATUS_SERVER_HOST"];
    }
    if (cmdArgs.count("status-port") > 0) {
        port = cmdArgs["status-port"];
    } else if (envVars.count("STATUS_SERVER_PORT") > 0) {
        port = envVars["STATUS_SERVER_PORT"];
    }
    if (cmdArgs.count("status-path") > 0) {
        path = cmdArgs["status-path"];
    } else if (envVars.count("STATUS_SERVER_PATH") > 0) {
        path = envVars["STATUS_SERVER_PATH"];
    }
    if (cmdArgs.count("online") > 0) {
        try {
            online = std::stoi(cmdArgs["online"]);
        } catch (...) {
            std::cerr << "Warning: Invalid online in command line arguments" << std::endl;
        }
    } else if (envVars.count("ONLINE") > 0) {
        try {
            online = std::stoi(envVars["ONLINE"]);
        } catch (...) {
            std::cerr << "Warning: Invalid SERVER_ONLINE environment variable" << std::endl;
        }
    }
    if (!host.empty()) {
        LOG_INFO("Update online by http://" + host + ":" + port + path);
        return new HttpOnlineProvider(host, port, path);
    } else {
        LOG_INFO("Static online: " + std::to_string(online));
        return new StaticOnlineProvider(online);
    }
}

Configuration readConfiguration(int argc, char* argv[], uint16_t* port, size_t* maxPacketSize, std::chrono::steady_clock::duration* timeout) {
    auto cmdArgs = parseCommandLineArgs(argc, argv);
    auto envVars = getEnvironmentVariables();
    Configuration config;

    std::string configFile = "config.json";

    if (cmdArgs.count("config") > 0) {
        configFile = cmdArgs["config"];
    } else if (envVars.count("SERVER_CONFIG") > 0) {
        configFile = envVars["SERVER_CONFIG"];
    }
    
    try {
        config = Configuration(configFile);
    } catch (const std::exception& e) {
        std::cerr << "Warning: Could not load config file: " << e.what() << std::endl;
    }

    if (cmdArgs.count("port") > 0) {
        try {
            *port = std::stoi(cmdArgs["port"]);
        } catch (...) {
            std::cerr << "Warning: Invalid port number in command line arguments" << std::endl;
        }
    }
    
    if (cmdArgs.count("max-packet-size") > 0) {
        try {
            *maxPacketSize = std::stoul(cmdArgs["max-packet-size"]);
        } catch (...) {
            std::cerr << "Warning: Invalid max-packet-size in command line arguments" << std::endl;
        }
    }
    
    if (cmdArgs.count("read-timeout") > 0) {
        try {
            int timeoutMs = std::stoi(cmdArgs["read-timeout"]);
            *timeout = std::chrono::milliseconds(timeoutMs);
        } catch (...) {
            std::cerr << "Warning: Invalid read-timeout in command line arguments" << std::endl;
        }
    }

    if (envVars.count("SERVER_PORT") > 0 && cmdArgs.count("port") == 0) {
        try {
            *port = std::stoi(envVars["SERVER_PORT"]);
        } catch (...) {
            std::cerr << "Warning: Invalid SERVER_PORT environment variable" << std::endl;
        }
    }
    
    if (envVars.count("MAX_PACKET_SIZE") > 0 && cmdArgs.count("max-packet-size") == 0) {
        try {
            *maxPacketSize = std::stoul(envVars["MAX_PACKET_SIZE"]);
        } catch (...) {
            std::cerr << "Warning: Invalid MAX_PACKET_SIZE environment variable" << std::endl;
        }
    }
    
    if (envVars.count("READ_TIMEOUT_MS") > 0 && cmdArgs.count("read-timeout") == 0) {
        try {
            int timeoutMs = std::stoi(envVars["READ_TIMEOUT_MS"]);
            *timeout = std::chrono::milliseconds(timeoutMs);
        } catch (...) {
            std::cerr << "Warning: Invalid READ_TIMEOUT_MS environment variable" << std::endl;
        }
    }

    LogLevel logLevel = LogLevel::LOG_INFO;
    std::string logFile = "";

    if (cmdArgs.count("log-level") > 0) {
        logLevel = parseLogLevel(cmdArgs["log-level"]);
    } else if (envVars.count("LOG_LEVEL") > 0) {
        logLevel = parseLogLevel(envVars["LOG_LEVEL"]);
    }

    if (cmdArgs.count("log-file") > 0) {
        logFile = cmdArgs["log-file"];
    } else if (envVars.count("LOG_FILE") > 0) {
        logFile = envVars["LOG_FILE"];
    }
    
    Logger::getInstance().setLogLevel(logLevel);
    if (!logFile.empty()) {
        Logger::getInstance().setLogToFile(logFile);
    }

    if (cmdArgs.count("help") > 0 || cmdArgs.count("h") > 0) {
        std::cout << "Usage: " << (argc > 0 ? argv[0] : "server") << " [OPTIONS]\n"
                  << "Options:\n"
                  << "  --config=FILE        Configuration file (default: config.json)\n"
                  << "  --port=PORT          Server port\n"
                  << "  --max-packet-size=SIZE Maximum packet size in bytes\n"
                  << "  --read-timeout=MS    Read timeout in milliseconds\n"
                  << "  --log-level=LEVEL    Log level (debug, info, warning, error)\n"
                  << "  --log-file=FILE      Log file path\n"
                  << "  --help, -h           Show this help message\n"
                  << "  --online             Server online\n"
                  << "  --status-path         Status server path\n"
                  << "  --status-port         Status server port\n"
                  << "  --status-host         Status server host\n"
                  << "\nEnvironment variables:\n"
                  << "  SERVER_CONFIG        Configuration file path\n"
                  << "  SERVER_PORT          Server port\n"
                  << "  MAX_PACKET_SIZE      Maximum packet size\n"
                  << "  READ_TIMEOUT_MS      Read timeout in milliseconds\n"
                  << "  LOG_LEVEL            Log level\n"
                  << "  LOG_FILE             Log file path\n"
                  << "  ONLINE               Server onlie\n"
                  << "  STATUS_SERVER_PATH   Status server path\n"
                  << "  STATUS_SERVER_PORT   Status server port\n"
                  << "  STATUS_SERVER_HOST   Status server host\n";
        exit(0);
    }
    return config;
}

int main(int argc, char* argv[]) {
    uint16_t port = 25565;
    size_t maxPacketSize = 4096;
    std::chrono::steady_clock::duration readTimeout = std::chrono::milliseconds(1000);
    OnlineProvider* onlineProvider;
    try {        
        Configuration config = readConfiguration(argc, argv, &port, &maxPacketSize, &readTimeout);
        onlineProvider = getOnlineProvider(argc, argv);
        unsigned int num_threads = std::thread::hardware_concurrency();
        if (num_threads == 0) num_threads = 4;
        
        asio::io_context io_context(num_threads);
        asio::thread_pool pool(num_threads);
        
        Server server(io_context, pool, port, config, maxPacketSize, readTimeout);
        server.start_accept();
        
        HttpChecker checker(io_context, *onlineProvider, server, std::chrono::seconds(5));
        checker.start_check();
        
        LOG_INFO("Server started on port " + std::to_string(port));

        asio::signal_set signals(io_context, SIGINT, SIGTERM);
        signals.async_wait(
            [&io_context, &pool, &checker](const asio::error_code& error, int signal_number) {
                if (!error) {
                    LOG_INFO("Received signal " + std::to_string(signal_number) + 
                             ", shutting down...");
                    checker.stop();
                    io_context.stop();
                    pool.stop();
                }
            }
        );

        std::vector<std::thread> threads;
        for (unsigned int i = 0; i < num_threads; ++i) {
            threads.emplace_back([&io_context]() {
                try {
                    io_context.run();
                } catch (const std::exception& e) {
                    LOG_ERROR("IO context error: " + std::string(e.what()));
                }
            });
        }

        for (auto& thread : threads) {
            thread.join();
        }
        
        pool.join();
        
    } catch (const std::exception& e) {
        LOG_ERROR(std::string("Error: ") + e.what());
        return 1;
    }
    if (onlineProvider != nullptr) {
        delete onlineProvider;
    }
    return 0;
}
