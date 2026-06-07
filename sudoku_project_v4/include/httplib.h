/*
 * httplib.h — HTTP Server hỗ trợ cả Windows và Linux
 * Windows: dùng Winsock2
 * Linux/Mac: dùng POSIX socket
 */
#pragma once
#include <string>
#include <functional>
#include <map>
#include <sstream>
#include <iostream>
#include <cstring>
#include <thread>

// ─── Platform: Windows ───────────────────────────────────────
#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  #pragma comment(lib, "ws2_32.lib")

  using socket_t = SOCKET;
  #define INVALID_SOCK INVALID_SOCKET
  #define CLOSE_SOCK(s) closesocket(s)
  inline bool sockValid(socket_t s) { return s != INVALID_SOCKET; }

// ─── Platform: Linux / macOS ─────────────────────────────────
#else
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
  #include <netdb.h>
  #include <unistd.h>
  #include <signal.h>

  using socket_t = int;
  #define INVALID_SOCK (-1)
  #define CLOSE_SOCK(s) close(s)
  inline bool sockValid(socket_t s) { return s >= 0; }
#endif

namespace httplib {

inline void initSockets() {
#ifdef _WIN32
    static bool done = false;
    if (!done) { WSADATA w; WSAStartup(MAKEWORD(2,2), &w); done = true; }
#endif
}

struct Request {
    std::string method, path, body;
    std::map<std::string,std::string> headers;
};

struct Response {
    int status = 200;
    std::string body;
    std::map<std::string,std::string> headers;
    void set_content(const std::string& b, const std::string& ct) {
        body = b; headers["Content-Type"] = ct;
    }
    void set_header(const std::string& k, const std::string& v) { headers[k] = v; }
};

using Handler = std::function<void(const Request&, Response&)>;

class Server {
public:
    void Get    (const std::string& p, Handler h) { gets[p]  = h; }
    void Post   (const std::string& p, Handler h) { posts[p] = h; }
    void Options(const std::string& p, Handler h) { opts[p]  = h; }

    bool listen(const std::string&, int port) {
        initSockets();
#ifndef _WIN32
        signal(SIGPIPE, SIG_IGN);
#endif
        socket_t fd = socket(AF_INET, SOCK_STREAM, 0);
        if (!sockValid(fd)) return false;

        int opt = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family      = AF_INET;
        addr.sin_port        = htons((u_short)port);
        addr.sin_addr.s_addr = INADDR_ANY;

        if (bind(fd, (sockaddr*)&addr, sizeof(addr)) != 0) { CLOSE_SOCK(fd); return false; }
        ::listen(fd, 16);

        while (true) {
            socket_t cli = accept(fd, nullptr, nullptr);
            if (!sockValid(cli)) continue;
            std::thread([this, cli]{ handleClient(cli); }).detach();
        }
        CLOSE_SOCK(fd);
        return true;
    }

private:
    std::map<std::string,Handler> gets, posts, opts;

    std::string readRaw(socket_t fd) {
        std::string buf; buf.reserve(8192);
        char tmp[4096];
        while (buf.find("\r\n\r\n") == std::string::npos) {
            int n = recv(fd, tmp, (int)sizeof(tmp)-1, 0);
            if (n <= 0) break;
            buf.append(tmp, n);
        }
        size_t hend = buf.find("\r\n\r\n");
        if (hend != std::string::npos) {
            size_t clp = buf.find("Content-Length:");
            if (clp == std::string::npos) clp = buf.find("content-length:");
            if (clp != std::string::npos) {
                size_t nl = buf.find("\r\n", clp);
                int cl    = std::stoi(buf.substr(clp+15, nl-clp-15));
                int need  = cl - ((int)buf.size() - (int)(hend+4));
                while (need > 0) {
                    int r = recv(fd, tmp, std::min((int)sizeof(tmp)-1, need), 0);
                    if (r <= 0) break;
                    buf.append(tmp, r); need -= r;
                }
            }
        }
        return buf;
    }

    Request parseRequest(const std::string& raw) {
        Request req;
        std::istringstream ss(raw);
        std::string line;
        std::getline(ss, line);
        if (!line.empty() && line.back()=='\r') line.pop_back();
        std::istringstream ls(line); std::string ver;
        ls >> req.method >> req.path >> ver;
        while (std::getline(ss, line)) {
            if (line=="\r"||line.empty()) break;
            if (line.back()=='\r') line.pop_back();
            auto p = line.find(':');
            if (p != std::string::npos) req.headers[line.substr(0,p)] = line.substr(p+2);
        }
        size_t hend = raw.find("\r\n\r\n");
        if (hend != std::string::npos) req.body = raw.substr(hend+4);
        return req;
    }

    std::string buildResponse(Response& res) {
        res.headers["Access-Control-Allow-Origin"]  = "*";
        res.headers["Access-Control-Allow-Headers"] = "Content-Type";
        res.headers["Access-Control-Allow-Methods"] = "GET,POST,OPTIONS";
        res.headers["Content-Length"] = std::to_string(res.body.size());
        std::ostringstream out;
        out << "HTTP/1.1 " << res.status << " OK\r\n";
        for (auto& [k,v] : res.headers) out << k << ": " << v << "\r\n";
        out << "\r\n" << res.body;
        return out.str();
    }

    void handleClient(socket_t cli) {
        std::string raw = readRaw(cli);
        if (raw.empty()) { CLOSE_SOCK(cli); return; }
        Request req = parseRequest(raw);
        Response res;
        Handler* h = nullptr;
        if      (req.method=="GET"     && gets.count(req.path))  h=&gets[req.path];
        else if (req.method=="POST"    && posts.count(req.path)) h=&posts[req.path];
        else if (req.method=="OPTIONS" && opts.count(req.path))  h=&opts[req.path];
        if (h) (*h)(req,res);
        else { res.status=404; res.set_content("Not Found","text/plain"); }
        std::string resp = buildResponse(res);
        send(cli, resp.c_str(), (int)resp.size(), 0);
        CLOSE_SOCK(cli);
    }
};

// ─── Hàm gọi HTTP GET đơn giản (proxy sugoku) ────────────────
inline std::string httpGet(const std::string& host, const std::string& path) {
    initSockets();
    struct addrinfo hints{}, *res=nullptr;
    hints.ai_family=AF_INET; hints.ai_socktype=SOCK_STREAM;
    if (getaddrinfo(host.c_str(),"80",&hints,&res)!=0) return "";
    socket_t sock = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (!sockValid(sock)) { freeaddrinfo(res); return ""; }
#ifdef _WIN32
    DWORD tv=30000;
    setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,(const char*)&tv,sizeof(tv));
    setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,(const char*)&tv,sizeof(tv));
#else
    struct timeval tv{30,0};
    setsockopt(sock,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof(tv));
    setsockopt(sock,SOL_SOCKET,SO_SNDTIMEO,&tv,sizeof(tv));
#endif
    if (connect(sock,res->ai_addr,(int)res->ai_addrlen)!=0) {
        CLOSE_SOCK(sock); freeaddrinfo(res); return "";
    }
    freeaddrinfo(res);
    std::string req = "GET "+path+" HTTP/1.0\r\nHost: "+host+"\r\nConnection: close\r\n\r\n";
    send(sock,req.c_str(),(int)req.size(),0);
    std::string response; char buf[4096]; int n;
    while ((n=recv(sock,buf,(int)sizeof(buf)-1,0))>0) { buf[n]='\0'; response.append(buf,n); }
    CLOSE_SOCK(sock);
    size_t body=response.find("\r\n\r\n");
    return (body!=std::string::npos) ? response.substr(body+4) : "";
}

} // namespace httplib
