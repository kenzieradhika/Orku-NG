#pragma once
#include "transport.hpp"

namespace web::ws {
inline string base64(const unsigned char* bytes,size_t size){
    string out(4*((size+2)/3)+1,0);
    int n=EVP_EncodeBlock(reinterpret_cast<unsigned char*>(out.data()),bytes,int(size));
    out.resize(n);
    return out;
}
inline bool hasUpgrade(string value){
    for(auto& c:value) c=corelib::changeCase(c,false);
    for(size_t i=0;i<value.size();){
        auto end=value.find(',',i);
        auto part=value.substr(i,end-i);
        auto a=part.find_first_not_of(" \t");
        if(a!=string::npos&&part.substr(a,part.find_last_not_of(" \t")-a+1)=="upgrade") return true;
        if(end==string::npos) break;
        i=end+1;
    }
    return false;
}
// RFC 6455 section 4.2.2. The protocol handshake does not authenticate peers.
inline string acceptKey(const string& key){
    unsigned char nonce[18];
    if(key.size()!=24||!key.ends_with("==")||
       EVP_DecodeBlock(nonce,reinterpret_cast<const unsigned char*>(key.data()),24)!=18||
       base64(nonce,16)!=key) return {};
    string value=key+"258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    unsigned char hash[EVP_MAX_MD_SIZE];
    unsigned int n=0;
    if(EVP_Digest(value.data(),value.size(),hash,&n,EVP_sha1(),nullptr)!=1) return {};
    return base64(hash,n);
}
inline bool sendFrame(Channel& peer,unsigned opcode,const string& payload){
    string out(1,char(128|opcode));
    if(payload.size()<126) out+=char(payload.size());
    else {
        int bytes=payload.size()<65536?2:8;
        out+=char(bytes==2?126:127);
        for(int i=bytes-1;i>=0;--i) out+=char(uint64_t(payload.size())>>(8*i));
    }
    return peer.sendText(out+payload);
}
inline void finish(Channel& peer,int code){
    sendFrame(peer,8,string{char(code>>8),char(code)});
}
inline bool validClose(unsigned code){
    return (code>=1000&&code<=1014&&code!=1004&&code!=1005&&code!=1006)||
           (code>=3000&&code<=4999);
}
template<class Callback> void run(Channel& peer,const string& accept,Callback invoke){
    if(!peer.sendText("HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\n"
                      "Connection: Upgrade\r\nSec-WebSocket-Accept: "+accept+"\r\n\r\n")) return;
    using namespace local_http;
    string message;
    bool fragmented=false;
    const auto end=Clock::now()+chrono::seconds(60);
    for(int frame=0;frame<256;++frame){
        peer.deadline=min(end,Clock::now()+chrono::seconds(5));
        string header;
        if(!peer.readExactly(header,2)) return;
        bool final=header[0]&128;
        unsigned opcode=header[0]&15;
        bool control=opcode>=8;
        uint64_t count=header[1]&127;
        if((header[0]&112)||!(header[1]&128)||(control&&(!final||count>125)))
            return finish(peer,1002);
        if(count>=126){
            int bytes=count==126?2:8;
            string extra;
            if(!peer.readExactly(extra,bytes)) return;
            count=0;
            for(unsigned char c:extra) count=(count<<8)|c;
            if((bytes==8&&(count<65536||count>>63))||(bytes==2&&count<126))
                return finish(peer,1002);
        }
        if(count>limit||(!control&&message.size()+count>limit)) return finish(peer,1009);
        string mask,body;
        if(!peer.readExactly(mask,4)||!peer.readExactly(body,size_t(count))) return;
        for(size_t i=0;i<count;++i) body[i]^=mask[i%4];
        if(opcode==8){
            if(count==1) return finish(peer,1002);
            if(count>=2){
                unsigned code=256*(unsigned char)body[0]+(unsigned char)body[1];
                if(!validClose(code)) return finish(peer,1002);
                if(!validUTF(body.substr(2))) return finish(peer,1007);
            }
            sendFrame(peer,8,body);
            return;
        }
        if(opcode==9){if(!sendFrame(peer,10,body)) return;continue;}
        if(opcode==10) continue;
        if(opcode>2||((opcode==0)!=fragmented)) return finish(peer,1002);
        if(opcode==2) return finish(peer,1003);
        message+=body;
        fragmented=!final;
        if(fragmented) continue;
        if(!validUTF(message)) return finish(peer,1007);
        try{
            auto reply=invoke(message);
            if(reply.size()>limit) return finish(peer,1009);
            if(!sendFrame(peer,1,reply)) return;
        }catch(const Error& e){
            if(!e.code.starts_with("R")) throw;
            return finish(peer,1011);
        }
        message.clear();
    }
    finish(peer,1000);
}
}
