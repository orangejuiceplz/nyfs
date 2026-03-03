#pragma once

#include <filesystem>
#include <string>
#include <thread>

namespace nyfs {

class FsContext;

class StatusSocket {
public:
    StatusSocket(const std::filesystem::path& sock_path, FsContext* ctx);
    ~StatusSocket();

    void start();
    void stop();

private:
    void run(std::stop_token token);
    std::string handle_command(const std::string& cmd);

    std::filesystem::path sock_path_;
    FsContext* ctx_;
    int listen_fd_ = -1;
    std::jthread thread_;
};

} // namespace nyfs
