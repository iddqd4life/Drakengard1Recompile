#include "../native/runner/native_terrain_dual.h"
#include <cassert>
#include <iostream>
#include <iterator>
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
        Mesh mesh;VariantMesh variants;
        if(!parse(b,mesh) || !parseVariants(b,mesh,variants))return 1;
        size_t count=0,same=0;
        for(const auto& c:mesh.clusters) for(size_t slot=0;slot<12;++slot) {
            uint32_t o=c.referenceWords[slot*3];
            if(!o)continue;
            uint32_t di=(o-mesh.sections[3])/32;
            auto type=mesh.descriptors[di].type;
            if(type!=0x100 && type!=0x20000)continue;
            for(const auto& strip:variants.strips)if(strip.descriptor==di) {
                DualMaterialBinding pair;
                if(!resolveDualMaterial(b,mesh,strip,c.referenceWords[slot*3+1],c.referenceWords[slot*3+2],pair))
                    {std::cerr<<"rejected descriptor="<<di<<" slot="<<slot<<" material="<<strip.materialOrdinal<<" listA="<<c.referenceWords[slot*3+1]<<"\n";return 2;}
                ++count;
                if(pair.primary.textureIndex==pair.secondary.textureIndex && pair.primary.paletteIndex==pair.secondary.paletteIndex)
                    ++same;
            }
        }
        std::cout<<"dual selected-strip bindings="<<count<<" same-material="<<same<<'\n';return 0;
    }
    Mesh mesh;mesh.headerCounts[3]=mesh.headerCounts[4]=64;
    mesh.sections[4]=0x20;mesh.sections[5]=0x30;mesh.sections[6]=0x40;mesh.sections[7]=0x50;
    Descriptor d;d.type=0x100;d.payloadOffset=0x60;d.payloadLength=0x20;mesh.descriptors.push_back(d);
    std::vector<uint8_t> b(0x80);
    b[0x20]=3;b[0x22]=42;b[0x24]=43;b[0x26]=20;
    b[0x40]=3;b[0x42]=42;b[0x44]=43;b[0x46]=20;
    b[0x60]=2;b[0x64]=1;
    VariantStrip s;s.type=0x100;s.vertexCount=3;s.materialOrdinal=2;s.materialHeaderOffset=0x60;
    DualMaterialBinding binding;
    assert(resolveDualMaterial(b,mesh,s,0x20,0x40,binding));
    assert(binding.primaryOrdinal==2 && binding.secondaryOrdinal==1 &&
           binding.primary.textureIndex==20 && binding.secondary.textureIndex==43);
    b[0x64]=3;assert(!resolveDualMaterial(b,mesh,s,0x20,0x40,binding));b[0x64]=1;
    auto first=dualPrimaryPass(0,122,128),firstFail=dualPrimaryPass(0,122,122);
    auto second=dualSecondaryPass(64),pass2=dualPrimaryPass(2,122,255);
    assert(first.test==0x517ad && first.alpha==0x8000000044ull && first.writesDepth);
    assert(firstFail.writesRgb && firstFail.writesAlpha && !firstFail.writesDepth);
    assert(second.test==0x53001 && second.writesRgb && !second.writesAlpha && !second.writesDepth);
    assert(pass2.test==0x53001 && !pass2.writesAlpha && !pass2.writesDepth);
    assert(dualModulate(128,128)==128 && dualModulate(255,255)==255);
    assert(dualBlend(200,100,64)==150 && dualBlend(100,200,64)==150 &&
           dualBlend(0,1,1)==0 && dualBlend(255,0,0)==0);
}


