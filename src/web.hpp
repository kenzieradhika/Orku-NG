#pragma once
#include "transport.hpp"
#include "websocket.hpp"
#include "json.hpp"

namespace web {
using local_http::Socket;
using local_http::limit;
inline string lowercase(string key){
    for(char& c:key) c=corelib::changeCase(c,false);
    return key;
}
inline bool token(const string& key){
    if(key.empty()) return false;
    for(char c:key) if(!ident(c)&&!digit(c)&&c!='-') return false;
    return true;
}
inline string escape(const string& raw){
    string html;
    for(char c:raw){
        switch(c){
            case '&':html+="&amp;";break;
            case '<':html+="&lt;";break;
            case '>':html+="&gt;";break;
            case '"':html+="&quot;";break;
            case 39:html+="&#39;";break;
            default:html+=c;
        }
    }
    return html;
}
inline string render(const string& pattern,const Value& fields,Token t){
    string result;
    size_t pos=0;
    while(pos<pattern.size()){
        auto start=pattern.find("[[",pos);
        if(start==string::npos){result+=pattern.substr(pos);break;}
        result+=pattern.substr(pos,start-pos);
        auto end=pattern.find("]]",start+2);
        if(end==string::npos) fail(t,"R312","Template belum ditutup");
        auto key=pattern.substr(start+2,end-start-2);
        if(!fields.fields.count(key)) fail(t,"R312","Field template tidak dikenal");
        result+=escape(display(fields.fields.at(key),t));
        pos=end+2;
    }
    return result;
}
struct Request {
    string method,path,body;
    bool http11=false;
    map<string,string> headers;
};
struct Response {
    int status=200;
    string type="text/plain; charset=utf-8",body;
};
inline const map<int,string> reasons={
    {200,"OK"},{201,"Created"},{202,"Accepted"},{204,"No Content"},
    {400,"Bad Request"},{401,"Unauthorized"},{403,"Forbidden"},{404,"Not Found"},
    {405,"Method Not Allowed"},{408,"Request Timeout"},{409,"Conflict"},
    {411,"Length Required"},{413,"Content Too Large"},{415,"Unsupported Media Type"},
    {422,"Unprocessable Content"},{429,"Too Many Requests"},{431,"Request Header Fields Too Large"},
    {500,"Internal Server Error"},{503,"Service Unavailable"}
};
inline int readRequest(Channel& peer,Request& request){
    string data;
    size_t end;
    while((end=data.find("\r\n\r\n"))==string::npos){
        if(data.size()>=8192) return 431;
        if(!peer.readPart(data,8192-data.size())) return 408;
    }
    auto line=data.find("\r\n");
    auto first=data.find(' '),second=data.find(' ',first+1);
    if(first>=line||second>=line) return 400;
    string version=data.substr(second+1,line-second-1);
    if(version!="HTTP/1.1"&&version!="HTTP/1.0") return 400;
    request.http11=version=="HTTP/1.1";
    request.method=data.substr(0,first);
    auto target=data.substr(first+1,second-first-1);
    if(!token(request.method)||!target.starts_with('/')||target.size()>4096) return 400;
    for(unsigned char c:target) if(c<=32||c>=127||c=='#') return 400;
    request.path=target.substr(0,target.find('?'));
    for(size_t pos=line+2;pos<end;){
        auto next=data.find("\r\n",pos);
        auto colon=data.find(':',pos);
        if(colon>=next) return 400;
        string name=lowercase(data.substr(pos,colon-pos));
        if(!token(name)||request.headers.count(name)) return 400;
        auto a=colon+1,b=next;
        while(a<b&&(data[a]==' '||data[a]=='\t')) ++a;
        while(b>a&&(data[b-1]==' '||data[b-1]=='\t')) --b;
        string value=data.substr(a,b-a);
        for(unsigned char c:value) if((c<32&&c!='\t')||c==127) return 400;
        if(!validUTF(value)) return 400;
        request.headers.emplace(name,move(value));
        pos=next+2;
    }
    if(version=="HTTP/1.1"&&request.headers["host"].empty()) return 400;
    if(request.headers.count("transfer-encoding")||request.headers.count("expect")) return 400;
    size_t size=0;
    if(request.headers.count("content-length")){
        auto& s=request.headers.at("content-length");
        auto last=s.data()+s.size();
        auto r=from_chars(s.data(),last,size);
        if(r.ec!=errc()||r.ptr!=last) return 400;
        if(size>limit) return 413;
    }else if(request.method=="POST"||request.method=="PUT"||request.method=="PATCH") return 411;
    request.body=data.substr(end+4);
    if(request.body.size()>size) return 400;
    while(request.body.size()<size){
        if(!peer.readPart(request.body,size-request.body.size())) return 408;
    }
    return validUTF(request.body)?0:400;
}
inline void sendResponse(Channel& peer,Response response){
    if(response.body.size()>limit) response={500,"text/plain","Internal Server Error"};
    if(response.status==204) response.body.clear();
    auto header="HTTP/1.1 "+to_string(response.status)+" "+reasons.at(response.status)+
        "\r\nConnection: close\r\nContent-Type: "+response.type+
        "\r\nX-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\n";
    if(response.status==401) header+="WWW-Authenticate: Bearer\r\n";
    if(response.status!=204) header+="Content-Length: "+to_string(response.body.size())+"\r\n";
    peer.sendText(header+"\r\n"+response.body);
}
struct Route {
    string method,prefix,handler;
    bool parameter;
};
struct App {
    vector<Route> routes;
    vector<string> filters;
    Request request;
    Response response;
    bool active=false,upgraded=false;
    string bearerEnv;
    void add(string method,string path,string handler,Token t){
        if(active) fail(t,"R312","Rute tidak dapat diubah saat menangani permintaan");
        if(!set<string>{"GET","POST","PUT","PATCH","DELETE","WS"}.count(method)||!path.starts_with('/'))
            fail(t,"R312","Metode atau jalur tidak sah");
        for(unsigned char c:path) if(c<=32||c>=127||c=='?'||c=='#') fail(t,"R312","Jalur tidak sah");
        auto pos=path.find(':');
        bool param=pos!=string::npos;
        if(param&&(path[pos-1]!='/'||!token(path.substr(pos+1)))) fail(t,"R312","Parameter harus ada di akhir jalur");
        string prefix=path.substr(0,pos);
        for(auto& r:routes) if(method==r.method&&prefix==r.prefix&&param==r.parameter)
            fail(t,"R312","Rute sudah ada");
        routes.push_back({method,prefix,handler,param});
    }
    template<class Invoke> void dispatch(Invoke& invoke,Channel& peer,int port){
        for(auto& filter:filters){
            if(!invoke(filter,request.method,request.path).n){
                if(response.status==200) response.status=403;
                response.body=reasons.at(response.status);
                return;
            }
        }
        bool matched=false;
        for(bool dynamic:{false,true}){
            for(auto& r:routes){
                if(r.parameter!=dynamic||!request.path.starts_with(r.prefix)) continue;
                auto param=request.path.substr(r.prefix.size());
                if(dynamic?(param.empty()||param.find('/')!=string::npos):!param.empty()) continue;
                matched=true;
                if(r.method=="WS"){
                    if(request.method!="GET"||!request.headers.count("upgrade")) continue;
                    auto& headers=request.headers;
                    if(headers.count("origin")){
                        string scheme=peer.established?"https://":"http://";
                        string suffix=":"+to_string(port);
                        if(headers["origin"]!=scheme+"127.0.0.1"+suffix&&headers["origin"]!=scheme+"localhost"+suffix){
                            response.status=403;response.body="Forbidden";return;
                        }
                    }
                    auto key=ws::acceptKey(headers["sec-websocket-key"]);
                    if(!request.http11||!request.body.empty()||key.empty()||
                       lowercase(headers["upgrade"])!="websocket"||headers["sec-websocket-version"]!="13"||
                       !ws::hasUpgrade(headers["connection"])){
                        response.status=400;response.body="Bad Request";return;
                    }
                    upgraded=true;
                    ws::run(peer,key,[&](const string& message){return invoke(r.handler,message,param).str;});
                    return;
                }
                if(r.method!=request.method||request.headers.count("upgrade")) continue;
                response.body=invoke(r.handler,request.body,param).str;
                return;
            }
        }
        response.status=matched?405:404;
        response.body=reasons.at(response.status);
    }
    template<class Invoke> int serve(int port,int maximum,Token t,SSL_CTX* ctx,Invoke invoke){
        if(active||routes.empty()) fail(t,"R312","Server aktif atau tidak memiliki rute");
        if(!bearerEnv.empty()&&!ctx) fail(t,"R314","Bearer memerlukan HTTPS");
        const char* secret=bearerEnv.empty()?nullptr:bearerSecret(bearerEnv,t);
        PipeGuard guard(ctx!=nullptr);
        Socket server(socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0));
        sockaddr_in addr{};
        addr.sin_family=AF_INET;
        addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        addr.sin_port=htons(port);
        int yes=1;
        setsockopt(server.fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
        if(server.fd<0||bind(server.fd,(sockaddr*)&addr,sizeof addr)||listen(server.fd,16))
            fail(t,"R312","Gagal membuka server lokal");
        struct Reset {
            App& app;
            ~Reset(){app.active=false;app.request={};app.response={};}
        } reset{*this};
        active=true;
        int count=0;
        while(count<maximum){
            server.deadline=local_http::Clock::now()+chrono::seconds(5);
            if(!server.ready(POLLIN)) break;
            Channel peer(accept4(server.fd,nullptr,nullptr,SOCK_CLOEXEC|SOCK_NONBLOCK));
            if(peer.fd<0) fail(t,"R312","Gagal menerima koneksi");
            ++count;
            request={};response={};upgraded=false;
            if(!peer.acceptTLS(ctx)) continue;
            int status=readRequest(peer,request);
            if(!status&&secret&&!authorized(request.headers["authorization"],secret)) status=401;
            if(!status){
                try{dispatch(invoke,peer,port);}
                catch(const Error& e){
                    if(!e.code.starts_with("R")) throw;
                    status=500;
                }
            }
            if(upgraded) continue;
            if(status) response={status,"text/plain; charset=utf-8",reasons.at(status)};
            sendResponse(peer,move(response));
        }
        return count;
    }
};
}
