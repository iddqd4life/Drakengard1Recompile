#include "../native/runner/native_terrain_instances.h"
#include <cassert>
#include <iostream>
#include <iterator>
#include <map>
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
        if(b.size()<4)return 1;
        size_t length=read32(b,0);
        if(!fits(4,length,b.size()))return 1;
        Mesh mesh;
        if(!parse(std::span<const uint8_t>(b).subspan(4,length),mesh))return 2;
        std::vector<InstancePlacement> instances;
        if(!parseInstancePlacements(std::span<const uint8_t>(b).subspan(4+length),mesh,instances))return 3;
        std::map<uint32_t,size_t> counts;
        for(const auto& p:instances)++counts[p.group];
        std::cout<<"instances="<<instances.size()<<" groups="<<counts.size()<<" counts=";
        for(auto [id,n]:counts)std::cout<<id<<":"<<n<<",";
        std::cout<<'\n';return 0;
    }
    Mesh mesh;mesh.groups={{0},{1}};
    std::vector<uint8_t> b(100);
    const auto put=[&](size_t o,uint32_t v){for(int i=0;i<4;i++)b[o+i]=uint8_t(v>>(i*8));};
    put(0,1);b[4]='a';b[36]='b';put(68,1);put(72,std::bit_cast<uint32_t>(-1.0f));
    std::vector<InstancePlacement> result;
    assert(parseInstancePlacements(b,mesh,result));
    assert(result.size()==1 && result[0].group==1 && result[0].resourceName[0]=='a' && result[0].parameters[0]==-1.0f);
    InstancePlacement placed;placed.parameters={0.0f,1.57079632679f,0.0f,10.0f,20.0f,30.0f,1.0f};
    std::array<float,16> matrix{};
    assert(ordinaryInstanceTransform(placed,matrix));
    assert(std::abs(matrix[0])<1e-6f && std::abs(matrix[2]+1.0f)<1e-6f && matrix[8]==1.0f);
    assert(matrix[12]==10.0f && matrix[13]==20.0f && matrix[14]==30.0f && matrix[15]==1.0f);
    placed.resourceName={'o','b','j','_'};assert(!ordinaryInstanceTransform(placed,matrix));
    put(68,2);assert(!parseInstancePlacements(b,mesh,result));put(68,1);
    put(72,0x7f800000);assert(!parseInstancePlacements(b,mesh,result));
    assert(!parseInstancePlacements(std::span<const uint8_t>(b).first(99),mesh,result));
}


