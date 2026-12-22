// NookStop local catalogue-list receiver interface.
#pragma once
#include <cstdint>
#include <string>

class CatalogueReceiveServer {
public:
    ~CatalogueReceiveServer() { close(); }
    bool open(std::string& address, int& code, std::string& error);
    void close();
    bool poll(std::string& received, std::string& error);
    bool running() const { return listen_ >= 0; }
private:
    void respond(int status, const char* contentType, const std::string& body);
    int listen_ = -1;
    int client_ = -1;
    int code_ = -1;
    unsigned wrong_ = 0;
    bool sockets_ = false;
    uint32_t clientSince_ = 0;
    std::string input_;
};
