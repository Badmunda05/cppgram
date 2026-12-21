#include "cppgram/botapi105/webhook_server.h"
#include "botapi105/fake_transport.h"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include <cerrno>
#include <iostream>
#include <stdexcept>
#include <thread>

using namespace cppgram::botapi105;
void check(bool result, const char* message) { if (!result) throw std::runtime_error(message); }
struct Socket {
    int fd = -1;
    explicit Socket(std::uint16_t port) {
        fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) throw std::runtime_error("socket");
        timeval timeout{4,0};
        ::setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));
        ::setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
        sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_port=htons(port);
        addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        if (::connect(fd,reinterpret_cast<sockaddr*>(&addr),sizeof(addr)) != 0) {
            ::close(fd); throw std::runtime_error("connect");
        }
    }
    ~Socket() { if (fd>=0) ::close(fd); }
    void send_all(std::string_view s) {
        while (!s.empty()) {
            auto n=::send(fd,s.data(),s.size(),MSG_NOSIGNAL);
            check(n>0,"send"); s.remove_prefix(static_cast<std::size_t>(n));
        }
    }
    std::string receive() {
        std::string response; char buffer[1024];
        for (;;) {
            auto n=::recv(fd,buffer,sizeof(buffer),0);
            if(n<=0) break;
            response.append(buffer,static_cast<std::size_t>(n));
        }
        return response;
    }
};
int main() {
    auto transport=std::make_shared<cppgram::testing::FakeTransport>();
    ClientConfig config; config.token="123:fixture";
    Client client(config,transport);
    Dispatcher dispatcher;
    std::atomic<int> seen{0};
    dispatcher.on_update([&](Client&,const Update& u){seen.store(static_cast<int>(u.update_id));});
    WebhookServerOptions options;
    options.port=0; options.secret_token="secret_1"; options.max_body_bytes=128;
    options.max_concurrent_connections=1; options.worker_threads=1;
    options.read_timeout=std::chrono::seconds(1);
    options.shutdown_grace=std::chrono::seconds(0);
    WebhookServer server(client,dispatcher,options);
    server.start(); check(server.running() && server.port()!=0,"start");
    const std::string token="X-Telegram-Bot-Api-Secret-Token: secret_1\r\n";
    auto request=[&](const std::string& method,const std::string& path,const std::string& headers,const std::string& body,int status) {
        Socket sock(server.port());
        sock.send_all(method+" "+path+" HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n"+headers+"Content-Length: "+std::to_string(body.size())+"\r\n\r\n"+body);
        auto response=sock.receive();
        if (response.find("HTTP/1.1 "+std::to_string(status)+" ")!=0) {
            std::cerr << method << " " << path << " headers=" << headers.size() << " body=" << body.size() << " expected " << status << ", got " << response.substr(0,120) << '\n';
            throw std::runtime_error("HTTP status");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    };
    const std::string body=R"({"update_id":42})";
    request("POST","/webhook?test=1",token,body,200); check(seen==42,"dispatch");
    request("POST","/webhook","",body,401);
    request("POST","/webhook","X-Telegram-Bot-Api-Secret-Token: wrong\r\n",body,401);
    request("POST","/webhook",token+token,body,401);
    request("GET","/webhook",token,"",405);
    request("POST","/wrong",token,body,404);
    request("POST","/webhook",token,"{bad",400);
    request("POST","/webhook",token,std::string(129,'x'),413);
    request("POST","/webhook",token+"Content-Encoding: gzip\r\n",body,400);
    {
        Socket stall(server.port());
        stall.send_all("POST /webhook HTTP/1.1\r\nHost: localhost\r\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        Socket excess(server.port()); check(excess.receive().empty(),"connection cap");
        std::this_thread::sleep_for(std::chrono::milliseconds(1200));
        const auto before=std::chrono::steady_clock::now();
        char buffer[1024]; ssize_t n;
        do { n=::recv(stall.fd,buffer,sizeof(buffer),0); } while(n>0);
        check(n==0 || (n<0 && errno==ECONNRESET),"whole request deadline closure");
        check(std::chrono::steady_clock::now()-before<std::chrono::seconds(1),"whole request deadline exceeded");
    }
    server.stop(); check(!server.running(),"stop");
    server.start(); request("POST","/webhook",token,body,200);
    server.stop(); server.stop();
    check(transport->requests.empty(),"unexpected external request");
    std::cout<<"Webhook offline loopback: routing, dispatch, secrets, payload, encoding, capacity, deadline, restart PASS\n";
}
