#pragma once
#ifndef ORKU_PORTABLE
#include "codegen.hpp"
#endif
#include <random>
#include <filesystem>
#include <cstdlib>
namespace fs=std::filesystem;

struct Staging {
    fs::path path;
    explicit Staging(const fs::path& dir) {
#ifdef _WIN32
        random_device random;
        for(int i=0;i<32;i++){
            auto candidate=dir/(".orku-"+to_string(random())+"-"+to_string(random()));
            if(fs::create_directory(candidate)){path=candidate;return;}
        }
        throw runtime_error("Gagal membuat direktori build");
#else
        auto pattern=(dir/".orku-XXXXXX").string();
        if(!mkdtemp(pattern.data())) throw runtime_error("Gagal membuat direktori build di "+dir.string());
        path=pattern;
#endif
    }
    ~Staging() {
        error_code ec;
        fs::remove_all(path,ec);
    }
};

template<class Generate>
inline void buildArtifact(fs::path source,fs::path dest,bool wasmTarget,Generate generate){
    if(dest.empty()){
        if(source.extension()!=".ork") throw runtime_error("Gunakan sumber .ork atau tentukan -o");
        dest=source;
        dest.replace_extension(wasmTarget?".wasm":"");
    }
    dest=fs::absolute(dest);
    string_view marker=wasmTarget?"Orku-NG wasm v1":"Orku-NG native ELF v1";
    // Never overwrite source, compiler, links, or unrelated user documents.
    if(fs::is_symlink(dest)) throw runtime_error("Target berupa symlink");
    if(fs::exists(dest)){
        if(!fs::is_regular_file(dest)||fs::equivalent(dest,source)
#ifdef __linux__
           ||fs::equivalent(dest,"/proc/self/exe")
#endif
        )
            throw runtime_error("Target tidak aman");
        ifstream prev(dest,ios::binary);
        char magic[4]{};
        prev.read(magic,4);
        prev.seekg(-streamoff(marker.size()),ios::end);
        string tail(marker.size(), ' ');
        if(!prev.read(tail.data(),tail.size())||tail!=marker||string(magic,4)!=(wasmTarget?string("\0asm",4):"\177ELF"))
            throw runtime_error("Target sudah ada. Pilih nama lain dengan -o");
    }
    Staging tmp(dest.parent_path());
    auto exe=tmp.path/"program";
    ofstream output;
    output.exceptions(ios::badbit|ios::failbit);
    output.open(exe,ios::binary);
    generate(output);
    if(!wasmTarget) output<<marker;
    output.close();
    if(!wasmTarget) fs::permissions(exe,fs::perms::owner_exec,fs::perm_options::add);
    fs::rename(exe,dest);
}

#ifndef ORKU_PORTABLE
inline void buildNative(const Program& program,fs::path source,fs::path dest){
    buildArtifact(source,dest,false,[&](ostream& out){X64{}.generate(program,source.string(),out);});
}
#endif
