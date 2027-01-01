#include "native_terrain_variants.h"
#include <iostream>
#include <vector>
#include <iterator>
#include <stdexcept>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
using namespace native_terrain;
static void check(bool ok){if(!ok)throw std::runtime_error("variant check failed");}
static void append(std::vector<uint8_t>& b,uint32_t w){for(unsigned j=0;j<4;++j)b.push_back(uint8_t(w>>(8*j)));}
static void field(std::vector<uint8_t>& b,uint32_t op,uint32_t addr,uint32_t n,uint32_t stride){
 append(b,(op<<24)|(n<<16)|addr);
 for(uint32_t j=0;j<(n*stride+3)/4;++j)append(b,0x44332211);
}
static void tag(std::vector<uint8_t>& b,uint32_t n){
 append(b,n);append(b,0x303e4000);append(b,0x412);append(b,0);
}
static void synthetic(){
 for(uint32_t type:{2u,0x100u,0x20000u}){
  std::vector<uint8_t> b; uint32_t n=type==0x20000?3:7;
  append(b,0x6c014398);append(b,0);append(b,type==2?0:1);append(b,0);append(b,0);
  append(b,0x11000000);
  if(type==2 || type==0x100)field(b,0x6c,type==2?0xc00d:0xc00c,1,16);
  else {append(b,0x6c01c000);tag(b,0x8000|n);}
  if(type==2){
   field(b,0x69,0x8019,n,6);field(b,0x69,0x8046,n,6);field(b,0x65,0x8073,n,4);field(b,0x6a,0xc0a0,n,3);
  }else if(type==0x100){
   field(b,0x69,0x8017,n,6);field(b,0x65,0x8040,n,4);field(b,0x65,0x8069,n,4);
   field(b,0x6a,0xc092,n,3);field(b,0x6e,0xc0bb,n,4);
  }else{
   field(b,0x69,0x8002,n,6);field(b,0x65,0x800b,n,4);field(b,0x65,0x8014,n,4);
   field(b,0x6a,0xc01d,n,3);field(b,0x6e,0xc026,n,4);
  }
  if(type!=0x20000){
   append(b,0x6c03c000);tag(b,3);tag(b,4);append(b,0x8000);append(b,0);append(b,0);append(b,0);
  }
  append(b,0x14000200);append(b,0x11000000);append(b,0x14000000);
  Mesh m; Descriptor d;d.type=type;d.payloadLength=uint32_t(b.size());d.vertexCount=n;d.triangleCount=type==0x20000?1:3;
  m.descriptors.push_back(d);
  VariantMesh v;check(parseVariants(b,m,v));
  check(v.batches.size()==1 && v.strips.size()==(type==0x20000?1:2));
  check(v.strips[0].vertexCount==3 && v.strips[0].materialOrdinal==0);
  check(v.strips[0].normalOffset!=noOffset?type==2:type!=2);
  if(type!=0x20000)check(v.strips[1].positionOffset==v.strips[0].positionOffset+18 &&
    v.strips[1].uvOffset==v.strips[0].uvOffset+12 && v.strips[1].rgbOffset==v.strips[0].rgbOffset+9);
  if(type!=2)check(v.strips[0].secondaryUvOffset!=noOffset && v.strips[0].rgbaOffset!=noOffset);
  // A malformed count and a truncated payload must not replace the previous output.
  m.descriptors[0].triangleCount++;
  check(!parseVariants(b,m,v) && v.batches.size()==1);
  m.descriptors[0].triangleCount--;
  b.resize(b.size()-13);
  check(!parseVariants(b,m,v));
 }
 std::cout<<"Synthetic KVM type2/type100/type20000 counts, packed offsets and malformed input passed\n";
}
int main(int argc,char** argv){
 try{
  if(argc==1){synthetic();return 0;}
#ifdef _WIN32
  _setmode(_fileno(stdin),_O_BINARY);
#endif
  std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(std::cin),{});
  Mesh mesh;check(parse(bytes,mesh)); VariantMesh variants;
  if(!parseVariants(bytes,mesh,variants)){
   for(size_t i=0;i<mesh.descriptors.size();++i){
    Mesh part;part.descriptors.push_back(mesh.descriptors[i]);
    if(!parseVariants(bytes,part,variants))
      std::cerr<<"Invalid descriptor "<<i<<" type "<<std::hex<<mesh.descriptors[i].type<<std::dec<<"\n";
   }
   return 1;
  }
  for(uint32_t type:{2u,0x100u,0x20000u}){
   uint64_t nd=0,ns=0,nv=0,nt=0,nb=0;
   for(auto& d:mesh.descriptors)if(d.type==type)++nd;
   for(auto& s:variants.strips)if(s.type==type){++ns;nv+=s.vertexCount;nt+=s.vertexCount-2;}
   for(auto& b:variants.batches)if(b.type==type)++nb;
   std::cout<<"type=0x"<<std::hex<<type<<std::dec<<" descriptors="<<nd<<" batches="<<nb<<" strips="<<ns<<" vertices="<<nv<<" triangles="<<nt<<"\n";
  }
  return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}

