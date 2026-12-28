#pragma once
#include "codegen.hpp"
#include <filesystem>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
namespace fs=std::filesystem;

extern "C" {
    extern const char _binary_src_native_api_hpp_start[], _binary_src_native_api_hpp_end[];
    extern const char _binary_build_runtime_o_start[], _binary_build_runtime_o_end[];
}

struct Staging {
    fs::path path;
    explicit Staging(const fs::path& dir) {
        auto pattern=(dir/".orku-XXXXXX").string();
        if(!mkdtemp(pattern.data())) throw runtime_error("Gagal membuat direktori build di "+dir.string());
        path=pattern;
    }
    ~Staging() {
        error_code ec;
        fs::remove_all(path,ec);
    }
};

inline void buildNative(Engine& engine,const Node& root,fs::path source,fs::path dest){
    if(dest.empty()){
        if(source.extension()!=".ork") throw runtime_error("Gunakan sumber .ork atau tentukan -o");
        dest=source;
        dest.replace_extension();
    }
    dest=fs::absolute(dest);
    constexpr string_view marker="Orku-NG native ELF v1";
    // Never overwrite source, compiler, links, or unrelated user documents.
    if(fs::is_symlink(dest)) throw runtime_error("Target berupa symlink");
    if(fs::exists(dest)){
        if(!fs::is_regular_file(dest)||fs::equivalent(dest,source)||fs::equivalent(dest,"/proc/self/exe"))
            throw runtime_error("Target tidak aman");
        ifstream prev(dest,ios::binary);
        char magic[4]{};
        prev.read(magic,4);
        prev.seekg(-streamoff(marker.size()),ios::end);
        string tail(marker.size(), ' ');
        if(!prev.read(tail.data(),tail.size())||tail!=marker||string(magic,4)!="\177ELF")
            throw runtime_error("Target sudah ada. Pilih nama lain dengan -o");
    }
    Staging tmp(dest.parent_path());
    auto cpp=tmp.path/"program.cpp", obj=tmp.path/"runtime.o", exe=tmp.path/"program";
    {
        ofstream out;
        out.exceptions(ios::badbit|ios::failbit);
        out.open(cpp,ios::binary);
        out.write(_binary_src_native_api_hpp_start,
                  _binary_src_native_api_hpp_end-_binary_src_native_api_hpp_start);
        Codegen{engine,out,""}.generate(root,source.string());
        out.close();
        out.open(obj,ios::binary);
        out.write(_binary_build_runtime_o_start,
                  _binary_build_runtime_o_end-_binary_build_runtime_o_start);
        out.close();
    }
    // Separate argv entries keep filenames out of shell syntax.
    pid_t pid=fork();
    if(pid<0) throw runtime_error("fork gagal");
    if(pid==0){
        execlp("g++","g++","-std=c++20","-O2","-static","-s","-Wl,--gc-sections",
               cpp.c_str(),obj.c_str(),"-o",exe.c_str(),(char*)nullptr);
        _exit(127);
    }
    int status=0;
    while(waitpid(pid,&status,0)<0) if(errno!=EINTR) throw runtime_error("waitpid gagal");
    if(!WIFEXITED(status)||WEXITSTATUS(status)!=0)
        throw runtime_error("Kompilasi gagal. Periksa g++ dan library statis Linux");
    // An ELF loader ignores the trailer. Use it to distinguish prior Orku
    // outputs from unrelated binaries when rebuilding the same target.
    ofstream trailer(exe,ios::binary|ios::app);
    trailer.exceptions(ios::badbit|ios::failbit);
    trailer<<marker;
    trailer.close();
    fs::rename(exe,dest);
}
