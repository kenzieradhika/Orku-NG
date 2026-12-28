#pragma once
#include "http.hpp"
#include "value.hpp"
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <csignal>
#include <memory>

namespace web {
using Context=unique_ptr<SSL_CTX,decltype(&SSL_CTX_free)>;
inline Context serverContext(const string& cert,const string& key,Token t){
    Context ctx(SSL_CTX_new(TLS_server_method()),SSL_CTX_free);
    if(!ctx||cert.empty()||key.empty()||cert.find('\0')!=string::npos||key.find('\0')!=string::npos)
        fail(t,"R313","Konfigurasi TLS tidak sah");
    SSL_CTX_set_default_passwd_cb(ctx.get(),[](char*,int,int,void*){return 0;});
    if(SSL_CTX_set_min_proto_version(ctx.get(),TLS1_2_VERSION)!=1||
       SSL_CTX_use_certificate_chain_file(ctx.get(),cert.c_str())!=1||
       SSL_CTX_use_PrivateKey_file(ctx.get(),key.c_str(),SSL_FILETYPE_PEM)!=1||
       SSL_CTX_check_private_key(ctx.get())!=1)
        fail(t,"R313","Sertifikat atau kunci TLS tidak dapat digunakan");
    SSL_CTX_set_options(ctx.get(),SSL_OP_NO_COMPRESSION|SSL_OP_NO_RENEGOTIATION);
    return ctx;
}

// OpenSSL socket BIOs can raise SIGPIPE when a client closes the connection.
// Block it on this serving thread only, restoring the previous mask on exit.
struct PipeGuard {
    sigset_t blocked{},old{};
    bool changed=false;
    explicit PipeGuard(bool tls){
        if(!tls) return;
        sigemptyset(&blocked);
        sigaddset(&blocked,SIGPIPE);
        if(pthread_sigmask(SIG_BLOCK,&blocked,&old)) throw runtime_error("Gagal mengatur SIGPIPE");
        changed=true;
    }
    ~PipeGuard(){
        if(!changed) return;
        if(!sigismember(&old,SIGPIPE)){
            timespec ts{};
            while(sigtimedwait(&blocked,nullptr,&ts)<0&&errno==EINTR){}
        }
        pthread_sigmask(SIG_SETMASK,&old,nullptr);
    }
};

struct Channel:local_http::Socket {
    unique_ptr<SSL,decltype(&SSL_free)> ssl{nullptr,SSL_free};
    bool established=false,failed=false;
    explicit Channel(int fd):Socket(fd){}
    bool retry(int result){
        int err=SSL_get_error(ssl.get(),result);
        if(err==SSL_ERROR_WANT_READ&&ready(POLLIN)) return true;
        if(err==SSL_ERROR_WANT_WRITE&&ready(POLLOUT)) return true;
        failed=true;
        return false;
    }
    bool acceptTLS(SSL_CTX* ctx){
        if(!ctx) return true;
        ssl.reset(SSL_new(ctx));
        if(!ssl||SSL_set_fd(ssl.get(),fd)!=1) return false;
        while(true){
            ERR_clear_error();
            int rc=SSL_accept(ssl.get());
            if(rc==1){established=true;return true;}
            if(!retry(rc)) return false;
        }
    }
    ~Channel(){
        if(established&&!failed) SSL_shutdown(ssl.get());
    }
    bool readPart(string& dest,size_t maxBytes){
        char chunk[4096];
        if(!maxBytes) return false;
        int n=0;
        if(!ssl){
            if(!ready(POLLIN)) return false;
            n=recv(fd,chunk,min(sizeof chunk,maxBytes),MSG_DONTWAIT);
        }else{
            if(failed) return false;
            do{
                ERR_clear_error();
                n=SSL_read(ssl.get(),chunk,int(min(sizeof chunk,maxBytes)));
            }while(n<=0&&retry(n));
        }
        if(n<=0) return false;
        dest.append(chunk,n);
        return true;
    }
    bool readExactly(string& dest,size_t size){
        while(dest.size()<size) if(!readPart(dest,size-dest.size())) return false;
        return true;
    }
    bool sendText(const string& data){
        if(!ssl) return Socket::sendText(data);
        if(failed) return false;
        for(size_t offset=0;offset<data.size();){
            ERR_clear_error();
            int n=SSL_write(ssl.get(),data.data()+offset,int(data.size()-offset));
            if(n>0) offset+=n;
            else if(!retry(n)) return false;
        }
        return true;
    }
};

inline const char* bearerSecret(const string& variable,Token t){
    if(variable.empty()||variable.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=string::npos)
        fail(t,"R314","Nama variabel token tidak sah");
    const char* value=getenv(variable.c_str());
    string_view token=value?value:"";
    if(token.size()<32||token.size()>1024||token.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~+/=")!=string_view::npos)
        fail(t,"R314","Token lingkungan tidak tersedia atau tidak sah");
    return value;
}
inline bool authorized(const string& header,string_view expected){
    if(header.size()!=7+expected.size()||header[6]!=' ') return false;
    for(int i=0;i<6;++i) if(tolower((unsigned char)header[i])!="bearer"[i]) return false;
    return CRYPTO_memcmp(header.data()+7,expected.data(),expected.size())==0;
}
}
