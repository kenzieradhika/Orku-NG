#pragma once
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#include <chrono>
#include <string>
#include <fcntl.h>

// Small, bounded loopback HTTP/1.0 transport. One request per connection.
namespace local_http {
using Clock=std::chrono::steady_clock;
constexpr size_t limit=1024*1024;
struct Socket {
    int fd;
    Clock::time_point deadline=Clock::now()+std::chrono::seconds(5);
    explicit Socket(int descriptor):fd(descriptor){}
    Socket(const Socket&)=delete;
    ~Socket(){if(fd>=0) close(fd);}
    bool ready(short events){
        auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-Clock::now()).count();
        pollfd p{fd,events,0};
        return ms>0&&poll(&p,1,ms)>0&&(p.revents&events);
    }
    bool sendText(const std::string& text){
        size_t pos=0;
        while(pos<text.size()){
            if(!ready(POLLOUT)) return false;
            auto n=send(fd,text.data()+pos,text.size()-pos,MSG_NOSIGNAL|MSG_DONTWAIT);
            if(n<=0) return false;
            pos+=n;
        }
        return true;
    }
    bool receive(std::string& text,bool headersOnly){
        char buffer[4096];
        while(ready(POLLIN)){
            auto n=recv(fd,buffer,sizeof buffer,MSG_DONTWAIT);
            if(n<=0) return n==0&&!headersOnly;
            text.append(buffer,n);
            if(text.size()>(headersOnly?8192:limit+8192)) return false;
            if(headersOnly&&text.find("\r\n\r\n")!=std::string::npos) return true;
        }
        return false;
    }
};
inline bool exchange(int port,const std::string& arg,bool server,std::string& body){
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    addr.sin_port=htons(port);
    Socket sock(socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0));
    if(sock.fd<0) return false;
    std::string data;
    if(server){
        int yes=1;
        setsockopt(sock.fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
        if(arg.size()>limit||bind(sock.fd,(sockaddr*)&addr,sizeof addr)!=0||
           listen(sock.fd,1)!=0||!sock.ready(POLLIN)) return false;
        Socket peer(accept4(sock.fd,nullptr,nullptr,SOCK_CLOEXEC));
        if(peer.fd<0||!peer.receive(data,true)||!data.starts_with("GET ")) return false;
        return peer.sendText("HTTP/1.0 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: "+
                             std::to_string(arg.size())+"\r\nConnection: close\r\n\r\n"+arg);
    }
    if(!arg.starts_with('/')||arg.size()>4096) return false;
    for(unsigned char c:arg) if(c<=32||c>=127) return false;
    if(connect(sock.fd,(sockaddr*)&addr,sizeof addr)<0&&(errno!=EINPROGRESS||!sock.ready(POLLOUT))) return false;
    if(!sock.sendText("GET "+arg+" HTTP/1.0\r\nHost: 127.0.0.1:"+std::to_string(port)+
                      "\r\nConnection: close\r\n\r\n")||!sock.receive(data,false)) return false;
    auto i=data.find("\r\n\r\n");
    if(i>8192||!(data.starts_with("HTTP/1.0 200 ")||data.starts_with("HTTP/1.1 200 "))) return false;
    // Accept only identity responses framed by EOF or a matching length.
    auto headers=data.substr(0,i);
    for(char& c:headers) if(c>='A'&&c<='Z') c+=32;
    if(headers.find("\r\ntransfer-encoding:")!=std::string::npos) return false;
    body=data.substr(i+4);
    auto len=headers.find("\r\ncontent-length:");
    if(len!=std::string::npos){
        auto start=headers.find_first_not_of(" \t",len+17);
        if(start==std::string::npos||headers.substr(start,headers.find("\r\n",start)-start)!=std::to_string(body.size())) return false;
    }
    return body.size()<=limit;
}
}
