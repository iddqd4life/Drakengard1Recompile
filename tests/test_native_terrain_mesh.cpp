#include "../native/runner/native_terrain_mesh.h"
#include <cassert>
#include <iostream>
#include <iterator>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using native_terrain::Mesh;
int main(int argc, char**) {
    if (argc>1) {
#ifdef _WIN32
        _setmode(_fileno(stdin),_O_BINARY);
#endif
        std::vector<uint8_t> b{std::istreambuf_iterator<char>(std::cin),{}};
        Mesh m;
        if(!native_terrain::parse(b,m)) { std::cerr<<"parse failed\n"; return 1;}
        std::cout << "clusters=" << m.clusters.size() << " descriptors=" << m.descriptors.size()
                  << " strips=" << m.strips.size() << " unsupported=" << m.unsupportedDescriptors << '\n';
        return 0;
    }
    std::vector<uint8_t> b(0x120);
    const auto put=[&](size_t o,uint32_t v){for(int i=0;i<4;i++) b[o+i]=uint8_t(v>>(8*i));};
    put(8,1);
    const std::array<uint32_t,8> sections={0x50,0x50,0x50,0x50,0x70,0x70,0x70,0x70};
    for(size_t i=0;i<8;i++) put(0x24+i*4,sections[i]);
    put(0x50,0x400);put(0x54,1);put(0x58,3);put(0x60,0x30000007);put(0x64,0x70);
    put(0x70,0x6c01c000);put(0x74,0x8003);put(0x78,0x303e4000);put(0x7c,0x412);
    put(0x84,0x69038002);put(0x9c,0x6903800b);put(0xb4,0x65038014);put(0xc4,0x6a03c01d);
    Mesh m;
    assert(native_terrain::parse(b,m));assert(m.strips.size()==1);assert(m.strips[0].positionOffset==0x88);
    assert(m.strips[0].stateOffset==native_terrain::noOffset);assert(m.strips[0].rgbOffset==0xc8);
    put(0x58,4);assert(!native_terrain::parse(b,m));put(0x58,3);
    put(0xc4,0x6a04c01d);assert(!native_terrain::parse(b,m));put(0xc4,0x6a03c01d);
    put(0x64,UINT32_MAX);assert(!native_terrain::parse(b,m));put(0x64,0x70);
    assert(!native_terrain::parse(std::span<const uint8_t>(b).first(0x42),m));
    // One cluster with one group, descriptor and paired lookup-list references.
    std::vector<uint8_t> c(0x250);
    const auto set=[&](size_t o,uint32_t v){for(int i=0;i<4;i++) c[o+i]=uint8_t(v>>(8*i));};
    set(0,1);set(4,1);set(8,1);
    const std::array<uint32_t,8> cs={0x50,0x54,0x60,0x150,0x170,0x174,0x174,0x178};
    for(size_t i=0;i<8;i++) set(0x24+i*4,cs[i]);
    set(0x50,0x54);set(0x54,1);
    set(0x60,uint32_t(-32)); set(0x64,16);set(0x68,48);
    set(0x90,0x150);set(0x94,0x170);set(0x98,0x174);
    for(size_t i=0;i<32;++i) c[0x150+i]=b[0x50+i];
    set(0x164,0x178);
    for(size_t i=0;i<112;++i) c[0x178+i]=b[0x70+i];
    assert(native_terrain::parse(c,m));
    assert(m.groups.size()==1 && m.groups[0].size()==1 && m.groups[0][0]==0);
    assert(m.descriptors[0].clusterIndex==0 && m.clusters[0].packedOrigin[0]==-32);
    assert(m.clusters[0].descriptorCount==1);
    set(0x58,1);assert(!native_terrain::parse(c,m));set(0x58,0);
    set(0x94,0x171);assert(!native_terrain::parse(c,m));
}



