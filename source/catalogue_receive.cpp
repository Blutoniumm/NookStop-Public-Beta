// NookStop local catalogue receiver.
// Original NookStop implementation: a temporary, pairing-code protected HTTP
// endpoint used only to accept a user-selected catalogue export.
#include "catalogue_receive.h"
#include <switch.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>

namespace {
constexpr size_t kMaximumBody = 2u * 1024u * 1024u;
constexpr size_t kMaximumHeaders = 8192u;
constexpr unsigned kMaximumBadCodes = 5;
constexpr uint32_t kClientTimeoutMs = 20000;

const char kReceivePage[] = R"HTML(<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="color-scheme" content="light dark"><title>NookStop · Receive catalogue list</title><style>
:root{font-family:system-ui,sans-serif;color:#342c22;background:#e8e0d1}body{margin:0;padding:20px}main{max-width:560px;margin:0 auto;background:#fffaf0;border:2px solid #806b50;border-radius:18px;padding:22px;box-shadow:5px 5px 0 #806b50}h1{margin:0 0 8px;color:#426b42}p{line-height:1.5}label{display:block;margin:18px 0 6px;font-weight:650}input,button{font:inherit;width:100%;box-sizing:border-box;padding:12px;border:2px solid #a99578;border-radius:10px;background:#fff;color:#342c22}input[type=file]{padding:9px}button{margin-top:18px;background:#426b42;color:white;border:0;font-weight:700}small{color:#675b4b}.msg{padding:12px;border-radius:10px;background:#eee7d8;margin-top:14px;display:none}
</style></head><body><main><h1>Send a catalogue.ac list</h1><p>Export a list from catalogue.ac, or paste a shared list link. Your phone and NookStop must be on the same Wi-Fi network.</p><label for="code">4-digit code shown on NookStop</label><input id="code" inputmode="numeric" maxlength="4" placeholder="0000"><label for="file">Catalogue export (.json)</label><input id="file" type="file" accept=".json,application/json,text/plain"><label for="link">Or shared list link</label><input id="link" type="url" placeholder="https://catalogue.ac/?l=..."><button id="send">Send to NookStop</button><div id="msg" class="msg" role="status"></div><p><small>Nothing is written to your Animal Crossing save by receiving a list. NookStop validates it and shows a preview on the console.</small></p></main><script>
const byId=id=>document.getElementById(id),button=byId('send'),message=byId('msg');function report(value){message.textContent=value;message.style.display='block'}button.addEventListener('click',async()=>{const code=byId('code').value.trim(),file=byId('file').files[0],link=byId('link').value.trim();if(!/^\d{4}$/.test(code)){report('Enter the 4-digit code from NookStop.');return}if((!file&&!link)||(file&&link)){report('Choose one JSON export or paste one shared link.');return}let payload=link;if(file){if(file.size>2*1024*1024){report('That export is larger than 2 MB.');return}payload=await file.text()}button.disabled=true;button.textContent='Sending…';try{const response=await fetch('/send',{method:'POST',headers:{'Content-Type':'text/plain','X-Code':code},body:payload});const result=await response.json();report(result.message||'NookStop replied.')}catch(error){report('Could not reach NookStop. Keep its Receive screen open and try again.')}button.disabled=false;button.textContent='Send to NookStop'});
</script></body></html>)HTML";

struct HttpRequest {
    std::string method, target, body, pairingCode;
    bool oversized = false;
};

bool parseDecimalLength(const std::string& value, size_t& length) {
    if (value.empty() || value.size() > 9) return false;
    size_t result = 0;
    for (char c : value) {
        if (c < '0' || c > '9') return false;
        result = result * 10u + (size_t)(c - '0');
    }
    length = result;
    return true;
}

std::string trimHeaderValue(std::string value) {
    size_t first = 0;
    while (first < value.size() && (value[first] == ' ' || value[first] == '\t')) ++first;
    size_t last = value.size();
    while (last > first && (value[last - 1] == ' ' || value[last - 1] == '\t')) --last;
    return value.substr(first, last - first);
}

bool decodeRequest(const std::string& bytes, HttpRequest& request) {
    size_t boundary = bytes.find("\r\n\r\n");
    if (boundary == std::string::npos) {
        if (bytes.size() > kMaximumHeaders) request.oversized = true;
        return request.oversized;
    }
    if (boundary > kMaximumHeaders) { request.oversized = true; return true; }
    size_t lineEnd = bytes.find("\r\n");
    if (lineEnd == std::string::npos || lineEnd > boundary) return true;
    std::string firstLine = bytes.substr(0, lineEnd);
    size_t firstSpace = firstLine.find(' ');
    size_t secondSpace = firstSpace == std::string::npos ? std::string::npos : firstLine.find(' ', firstSpace + 1);
    if (firstSpace == std::string::npos || secondSpace == std::string::npos) return true;
    request.method = firstLine.substr(0, firstSpace);
    request.target = firstLine.substr(firstSpace + 1, secondSpace - firstSpace - 1);

    size_t contentLength = 0;
    bool sawContentLength = false;
    size_t cursor = lineEnd + 2;
    while (cursor < boundary) {
        size_t next = bytes.find("\r\n", cursor);
        if (next == std::string::npos || next > boundary) next = boundary;
        std::string header = bytes.substr(cursor, next - cursor);
        size_t colon = header.find(':');
        if (colon != std::string::npos) {
            std::string name = header.substr(0, colon);
            for (char& c : name) c = (char)std::tolower((unsigned char)c);
            std::string value = trimHeaderValue(header.substr(colon + 1));
            if (name == "content-length") {
                if (sawContentLength || !parseDecimalLength(value, contentLength)) return true;
                sawContentLength = true;
            } else if (name == "transfer-encoding") {
                return true; // Chunked bodies are intentionally unsupported.
            } else if (name == "x-code") {
                request.pairingCode = value;
            }
        }
        cursor = next + 2;
    }
    if (contentLength > kMaximumBody) { request.oversized = true; return true; }
    if (bytes.size() - boundary - 4 < contentLength) return false;
    request.body.assign(bytes.data() + boundary + 4, contentLength);
    return true;
}

uint32_t monotonicMilliseconds() {
    return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

} // namespace

bool CatalogueReceiveServer::open(std::string& address, int& code, std::string& error) {
    close(); error.clear();
    u32 ipAddress = 0;
    if (R_FAILED(nifmInitialize(NifmServiceType_User))) { error = "Could not open the network service."; return false; }
    bool hasNetwork = R_SUCCEEDED(nifmGetCurrentIpAddress(&ipAddress)) && ipAddress != 0;
    nifmExit();
    if (!hasNetwork) { error = "Connect the Switch to Wi-Fi first."; return false; }

    Result result = socketInitializeDefault();
    if (R_FAILED(result)) { error = "Could not start the Switch network socket."; return false; }
    sockets_ = true;
    uint32_t randomValue = 0;
    randomGet(&randomValue, sizeof(randomValue));
    code_ = (int)(randomValue % 10000u);
    wrong_ = 0;

    for (uint16_t port = 8080; port <= 8089; ++port) {
        int candidate = socket(AF_INET, SOCK_STREAM, 0);
        if (candidate < 0) continue;
        int enabled = 1;
        setsockopt(candidate, SOL_SOCKET, SO_REUSEADDR, &enabled, sizeof(enabled));
        sockaddr_in endpoint = {};
        endpoint.sin_family = AF_INET;
        endpoint.sin_port = htons(port);
        endpoint.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(candidate, (sockaddr*)&endpoint, sizeof(endpoint)) == 0 && listen(candidate, 2) == 0) {
            int flags = fcntl(candidate, F_GETFL, 0);
            fcntl(candidate, F_SETFL, flags | O_NONBLOCK);
            listen_ = candidate;
            in_addr shownAddress = {}; shownAddress.s_addr = ipAddress;
            address = std::string("http://") + inet_ntoa(shownAddress) + ":" + std::to_string(port);
            code = code_;
            return true;
        }
        ::close(candidate);
    }
    socketExit(); sockets_ = false;
    error = "Could not open a local receive port (8080–8089).";
    return false;
}

void CatalogueReceiveServer::close() {
    if (client_ >= 0) ::close(client_);
    if (listen_ >= 0) ::close(listen_);
    client_ = listen_ = -1;
    input_.clear();
    if (sockets_) { socketExit(); sockets_ = false; }
    code_ = -1; wrong_ = 0;
}

void CatalogueReceiveServer::respond(int status, const char* contentType, const std::string& body) {
    const char* reason = status == 200 ? "OK" : status == 403 ? "Forbidden" :
                         status == 413 ? "Payload Too Large" : status == 404 ? "Not Found" : "Bad Request";
    char header[320];
    std::snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Cache-Control: no-store\r\nConnection: close\r\nAccess-Control-Allow-Origin: null\r\n\r\n",
        status, reason, contentType, body.size());
    std::string response(header); response += body;
    if (client_ >= 0) {
        int flags = fcntl(client_, F_GETFL, 0);
        fcntl(client_, F_SETFL, flags & ~O_NONBLOCK);
        timeval timeout = {2, 0};
        setsockopt(client_, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
        size_t offset = 0;
        while (offset < response.size()) {
            ssize_t sent = send(client_, response.data() + offset, response.size() - offset, 0);
            if (sent <= 0) break;
            offset += (size_t)sent;
        }
        ::close(client_);
    }
    client_ = -1; input_.clear();
}

bool CatalogueReceiveServer::poll(std::string& received, std::string& error) {
    received.clear(); error.clear();
    if (listen_ < 0) return false;
    uint32_t now = monotonicMilliseconds();
    if (client_ < 0) {
        int accepted = accept(listen_, nullptr, nullptr);
        if (accepted < 0) return false;
        client_ = accepted;
        int flags = fcntl(client_, F_GETFL, 0);
        fcntl(client_, F_SETFL, flags | O_NONBLOCK);
#ifdef SO_NOSIGPIPE
        int enabled = 1;
        setsockopt(client_, SOL_SOCKET, SO_NOSIGPIPE, &enabled, sizeof(enabled));
#endif
        clientSince_ = now;
        input_.clear();
    }

    char buffer[16384];
    for (unsigned reads = 0; reads < 64; ++reads) {
        ssize_t count = recv(client_, buffer, sizeof(buffer), 0);
        if (count > 0) {
            if (input_.size() + (size_t)count > kMaximumBody + kMaximumHeaders + 16) {
                respond(413, "application/json", "{\"ok\":false,\"message\":\"List exceeds the 2 MB limit.\"}");
                return false;
            }
            input_.append(buffer, (size_t)count);
            continue;
        }
        if (count == 0) { ::close(client_); client_ = -1; input_.clear(); return false; }
        if (errno != EAGAIN && errno != EWOULDBLOCK) { ::close(client_); client_ = -1; input_.clear(); }
        break;
    }

    HttpRequest request;
    if (!input_.empty() && decodeRequest(input_, request)) {
        if (request.oversized) {
            respond(413, "application/json", "{\"ok\":false,\"message\":\"List exceeds the 2 MB limit.\"}");
            return false;
        }
        if (request.method == "GET" && (request.target == "/" || request.target == "/index.html")) {
            respond(200, "text/html; charset=utf-8", kReceivePage);
            return false;
        }
        if (request.method != "POST" || request.target != "/send") {
            respond(404, "text/plain", "Not found"); return false;
        }
        char expected[8]; std::snprintf(expected, sizeof(expected), "%04d", code_);
        if (request.pairingCode != expected) {
            respond(403, "application/json", "{\"ok\":false,\"message\":\"Wrong code. Check the four digits on NookStop.\"}");
            if (++wrong_ >= kMaximumBadCodes) { error = "Five incorrect codes; reopen Receive to try again."; close(); }
            return false;
        }
        received = std::move(request.body);
        respond(200, "application/json", "{\"ok\":true,\"message\":\"Received. Return to NookStop to review the list.\"}");
        return true;
    }
    if (client_ >= 0 && now - clientSince_ > kClientTimeoutMs) {
        ::close(client_); client_ = -1; input_.clear();
    }
    return false;
}
