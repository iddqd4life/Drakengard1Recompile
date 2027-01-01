#include "../native/runner/native_terrain_texture.h"
#include <cassert>
#include <iostream>
#include <iterator>
#include <set>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace native_terrain;
int main(int argc,char**) {
    if(argc>1) {
#ifdef _WIN32
        _setmode(_fileno(stdin),_O_BINARY);
#endif
        std::vector<uint8_t> b{std::istreambuf_iterator<char>(std::cin),{}};
        Mesh mesh;
        if(!parse(b,mesh)) return 1;
        std::array<std::set<uint32_t>,2> ids;
        for(const auto& c:mesh.clusters) for(size_t j=0;j<c.referenceWords.size();j+=3)
            for(size_t k=0;k<2;++k) {
                uint32_t p=c.referenceWords[j+1+k];
                if(!p)continue;
                uint32_t count=uint32_t(b[p])+b[p+1];
                for(uint32_t q=0;q<count;++q)ids[k].insert(read16(b,p+2+q*2));
            }
        std::array<uint32_t,4> count{};
        uint64_t bytes=0;
        for(size_t k=0;k<2;++k) for(uint32_t id:ids[k]) {
            TextureResource t;
            if(!parseTextureResource(b,mesh,id,k!=0,t)) {
                std::cerr<<"texture parse failed: palette="<<k<<" id="<<id<<'\n';return 2;
            }
            ++count[static_cast<size_t>(t.format)];
            for(auto c:t.chunks)bytes+=c.size;
        }
        std::cout<<"reserved="<<count[0]<<" index4="<<count[1]<<" index8="<<count[2]
                 <<" palettes="<<count[3]<<" packedBytes="<<bytes<<'\n';
        return 0;
    }
    Mesh mesh; mesh.sections[5]=0;mesh.sections[6]=32;mesh.sections[7]=32;
    mesh.headerCounts[3]=1;
    std::vector<uint8_t> b(32+112+32);
    const auto put=[&](size_t o,uint64_t v){for(int i=0;i<8;i++)b[o+i]=uint8_t(v>>(i*8));};
    put(0,(uint64_t(0x14)<<20)|(uint64_t(3)<<26)|(uint64_t(3)<<30));
    put(16,(uint64_t(32)<<32)|0x30000009);
    size_t p=32;
    put(p+8,0x5000000400000000ull);put(p+16,0x1000000000000003ull);put(p+24,0xe);
    put(p+40,0x51);put(p+48,uint64_t(8)<<32|8);put(p+56,0x52);put(p+72,0x53);
    put(p+80,0);put(p+88,0x5000000300000000ull);put(p+96,0x1800000000008002ull);
    TextureResource t;
    assert(parseTextureResource(b,mesh,0,false,t));
    assert(t.format==TextureFormat::Index4 && t.width==8 && t.height==8);
    assert(t.chunks.size()==1 && t.chunks[0].offset==p+112 && t.chunks[0].size==32);
    put(p+96,0x1800000000008003ull);assert(!parseTextureResource(b,mesh,0,false,t));
    put(p+96,0x1800000000000002ull);assert(!parseTextureResource(b,mesh,0,false,t));
    assert(!parseTextureResource(b,mesh,1,false,t));
}

