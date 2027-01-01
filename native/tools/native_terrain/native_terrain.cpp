#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "gs_gpu_wgl.h"
#include "native_terrain_renderer.h"
#include "native_terrain_variants.h"
#include <GL/gl.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <tuple>
#include <stdexcept>
#include <string>
#include <vector>
#include <fcntl.h>
#include <io.h>

namespace {
constexpr int Size=256, MapSize=1024;
constexpr GLenum Framebuffer=0x8d40, ColorAttachment=0x8ce0, DepthAttachment=0x8d00;
constexpr GLenum Renderbuffer=0x8d41, Depth24=0x81a6, Complete=0x8cd5;
using Renderer=drakengard::native_terrain::Renderer;
using Preview=drakengard::native_terrain::Preview;
[[noreturn]] void fail(const char* message){throw std::runtime_error(message);}
template<class T> T gl(const char* name) {
    auto p=reinterpret_cast<T>(drakengard::gpuProc(name));
    if (!p) throw std::runtime_error(name);
    return p;
}
struct Target {
    using Generate=void(APIENTRY*)(GLsizei,GLuint*);
    using Bind=void(APIENTRY*)(GLenum,GLuint);
    using Delete=void(APIENTRY*)(GLsizei,const GLuint*);
    using AttachTexture=void(APIENTRY*)(GLenum,GLenum,GLenum,GLuint,GLint);
    using AttachRenderbuffer=void(APIENTRY*)(GLenum,GLenum,GLenum,GLuint);
    using Storage=void(APIENTRY*)(GLenum,GLenum,GLsizei,GLsizei);
    using Status=GLenum(APIENTRY*)(GLenum);
    GLuint fbo{}, color{}, depth{};
    int width,height;
    Generate genFbo=gl<Generate>("glGenFramebuffers");
    Generate genRbo=gl<Generate>("glGenRenderbuffers");
    Bind bindFbo=gl<Bind>("glBindFramebuffer");
    Bind bindRbo=gl<Bind>("glBindRenderbuffer");
    Delete deleteFbo=gl<Delete>("glDeleteFramebuffers");
    Delete deleteRbo=gl<Delete>("glDeleteRenderbuffers");
    AttachTexture attachTexture=gl<AttachTexture>("glFramebufferTexture2D");
    AttachRenderbuffer attachDepth=gl<AttachRenderbuffer>("glFramebufferRenderbuffer");
    Storage storage=gl<Storage>("glRenderbufferStorage");
    Status status=gl<Status>("glCheckFramebufferStatus");
    explicit Target(int pixels=Size):Target(pixels,pixels){}
    Target(int w,int h):width(w),height(h) {
        genFbo(1,&fbo); bindFbo(Framebuffer,fbo);
        glGenTextures(1,&color); glBindTexture(GL_TEXTURE_2D,color);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,width,height,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        attachTexture(Framebuffer,ColorAttachment,GL_TEXTURE_2D,color,0);
        genRbo(1,&depth); bindRbo(Renderbuffer,depth); storage(Renderbuffer,Depth24,width,height);
        attachDepth(Framebuffer,DepthAttachment,Renderbuffer,depth);
        if (status(Framebuffer)!=Complete) fail("Terrain FBO incomplete");
    }
    ~Target(){deleteRbo(1,&depth);glDeleteTextures(1,&color);deleteFbo(1,&fbo);}
    std::vector<uint8_t> draw(Renderer& r,const std::array<float,16>& matrix,Preview mode=Preview::Rgb,
                              const std::vector<uint32_t>* selection=nullptr,
                              const drakengard::native_terrain::Perspective* perspective=nullptr) {
        clear();
        if (perspective && selection) r.drawDescriptorsProjected(fbo,width,height,*perspective,*selection,mode);
        else if (selection) r.drawDescriptors(fbo,width,height,matrix,*selection,mode);
        else r.draw(fbo,width,height,matrix,mode);
        return read();
    }
    void clear(){
        bindFbo(Framebuffer,fbo); glDepthMask(GL_TRUE);
        glClearColor(0,0,0,1); glClearDepth(1); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    }
    std::vector<uint8_t> read(){
        bindFbo(Framebuffer,fbo);
        std::vector<uint8_t> pixels(size_t(width)*height*4);
        glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        if (glGetError()!=GL_NO_ERROR) fail("Terrain pixel readback failed");
        return pixels;
    }
};
void put32(std::vector<uint8_t>& b,size_t at,uint32_t v){
    for (unsigned i=0;i<4;++i)b.at(at+i)=uint8_t(v>>(8*i));
}
void append32(std::vector<uint8_t>& b,uint32_t v){
    size_t at=b.size();b.resize(at+4);put32(b,at,v);
}
void append16(std::vector<uint8_t>& b,int16_t v){
    const auto u=static_cast<uint16_t>(v);b.push_back(uint8_t(u));b.push_back(uint8_t(u>>8));
}
void pad4(std::vector<uint8_t>& b){while(b.size()%4)b.push_back(0);}
std::vector<uint8_t> synthetic(bool secondOrdinary=false) {
    // Two type 0x400 descriptors, one strip each. Raw layout matches the
    // verified importer; transforms and attributes are entirely synthetic.
    std::vector<uint8_t> b(0x90);
    put32(b,8,2);
    const std::array<uint32_t,8> sections{0x50,0x50,0x50,0x50,0x90,0x90,0x90,0x90};
    for(size_t i=0;i<8;++i)put32(b,0x24+i*4,sections[i]);
    for(int strip=0;strip<2;++strip){
        const size_t descriptor=0x50+strip*32, payload=b.size();
        const bool batch=secondOrdinary && strip==1;
        put32(b,descriptor,batch?2:0x400);put32(b,descriptor+4,1);put32(b,descriptor+8,3);
        put32(b,descriptor+20,static_cast<uint32_t>(payload));
        if(batch) {
            append32(b,0x6c014398); for(int i=0;i<4;++i)append32(b,0);
            append32(b,0x11000000);
        } else {
            append32(b,0x6c01c000); append32(b,0x8003);
            append32(b,0x303e4000);append32(b,0x412);append32(b,strip?4096:0);
        }
        if(strip && !batch){
            append32(b,0x6c018001);
            for(int i=0;i<4;++i)append32(b,0); // preserved state, not interpreted
        }
        append32(b,batch?0x69038019:0x69038002);
        const int center=strip?400:-400;
        const std::array<std::array<int,3>,3> pos{{{center-300,-500,0},{center+300,-500,0},{center,500,0}}};
        for(const auto& v:pos)for(int c:v)append16(b,static_cast<int16_t>(c));pad4(b);
        append32(b,batch?0x69038046:0x6903800b);
        for(int i=0;i<3;++i) {append16(b,strip?0:-1000);append16(b,strip?-1000:0);append16(b,0);}pad4(b);
        append32(b,batch?0x65038073:0x65038014);
        for(int i=0;i<3;++i) {append16(b,strip?16384:-16384);append16(b,strip?-16384:16384);}pad4(b);
        append32(b,batch?0x6a03c0a0:0x6a03c01d);
        for(int i=0;i<3;++i) {b.push_back(strip?0:255);b.push_back(strip?255:0);b.push_back(0);}pad4(b);
        if(batch){
            append32(b,0x6c02c000); append32(b,3); append32(b,0x303e4000);
            append32(b,0x412);append32(b,4096);
            append32(b,0x8000);for(int i=0;i<3;++i)append32(b,0);
            append32(b,0x14000200);
        }
        while((b.size()-payload)%16)b.push_back(0);
        put32(b,descriptor+16,0x30000000u|static_cast<uint32_t>((b.size()-payload)/16));
    }
    return b;
}
void checkPixel(const std::vector<uint8_t>& image,int x,int y,std::array<int,3> expected){
    const size_t off=(size_t(y)*Size+x)*4;
    for(size_t i=0;i<3;++i)
        if (std::abs(int(image.at(off+i))-expected[i])>2)
            throw std::runtime_error("Terrain pixel mismatch at "+std::to_string(x)+","+std::to_string(y)+
                                     " expected channel "+std::to_string(expected[i])+
                                     " got "+std::to_string(image[off+i]));
}
void selfTest() {
    auto bytes=synthetic();
    native_terrain::Mesh mesh;
    if(!native_terrain::parse(bytes,mesh) || mesh.strips.size()!=2 || mesh.unsupportedDescriptors!=0 ||
       mesh.strips[0].stateOffset!=native_terrain::noOffset || mesh.strips[1].stateOffset==native_terrain::noOffset)
        fail("Synthetic KVM parse failed");
    drakengard::runGpuTask([&]{
        drakengard::GpuContextScope ctx;
        Renderer renderer;
        renderer.setResource(bytes,mesh.strips);
        // Upload owns a GPU snapshot, not an alias of transient source RAM.
        bytes[mesh.strips[0].rgbOffset]=0;
        Target target;
        std::array<float,16> matrix{.001f,0,0,0, 0,.001f,0,0, 0,0,.001f,0, 0,0,0,1};
        const auto rgb=target.draw(renderer,matrix);
        checkPixel(rgb,77,115,{255,0,0}); checkPixel(rgb,179,115,{0,255,0});
        // Verified subset submissions share the original metadata addressing
        // and resident immutable resource, not a repacked mesh.
        const std::vector<uint32_t> left{0},right{1},empty;
        const auto leftOnly=target.draw(renderer,matrix,Preview::Rgb,&left);
        checkPixel(leftOnly,77,115,{255,0,0});checkPixel(leftOnly,179,115,{0,0,0});
        const auto rightOnly=target.draw(renderer,matrix,Preview::Rgb,&right);
        checkPixel(rightOnly,77,115,{0,0,0});checkPixel(rightOnly,179,115,{0,255,0});
        const auto none=target.draw(renderer,matrix,Preview::Rgb,&empty);
        for(size_t i=0;i<none.size();i+=4)
            if(none[i]||none[i+1]||none[i+2])fail("Empty descriptor selection rendered geometry");
        const std::vector<uint32_t> invalidIds{99};
        bool rejectedId=false;
        try {target.draw(renderer,matrix,Preview::Rgb,&invalidIds);} catch(const std::runtime_error&){rejectedId=true;}
        if(!rejectedId||renderer.uploads()!=1)fail("Invalid descriptor selection accepted");
        const auto normals=target.draw(renderer,matrix,Preview::Normal);
        checkPixel(normals,77,115,{0,128,128});checkPixel(normals,179,115,{128,0,128});
        const auto uv=target.draw(renderer,matrix,Preview::Uv);
        checkPixel(uv,77,115,{64,191,0});checkPixel(uv,179,115,{191,64,0});
        matrix[12]=.4f;
        const auto translated=target.draw(renderer,matrix);
        checkPixel(translated,77,115,{0,0,0});checkPixel(translated,128,115,{255,0,0});
        checkPixel(translated,230,115,{0,255,0});
        matrix[12]=3;
        const auto clipped=target.draw(renderer,matrix);
        for(size_t i=0;i<clipped.size();i+=4)
            if(clipped[i]||clipped[i+1]||clipped[i+2])fail("GPU clipping failed");
        if(renderer.uploads()!=1)fail("Per-frame terrain resource upload");

        auto invalid=mesh.strips;
        invalid[0].positionOffset=UINT32_MAX;
        bool rejected=false;
        try {renderer.setResource(bytes,invalid);} catch(const std::runtime_error&){rejected=true;}
        if(!rejected || renderer.uploads()!=1)fail("Invalid terrain resource was accepted");
        matrix[12]=0;
        if(target.draw(renderer,matrix)!=rgb)fail("Validation lost the resident resource");

        // Synthetic cluster origins have opposite signs and should move the
        // strips independently, using precisely (packed + origin)/16.
        bytes[mesh.strips[0].rgbOffset]=255;
        const std::array<std::array<int32_t,3>,2> origins{{{400,0,0},{-800,0,0}}};
        renderer.setResource(bytes,mesh.strips,origins);
        matrix[0]=matrix[5]=matrix[10]=.016f;
        const auto world=target.draw(renderer,matrix);
        checkPixel(world,128,115,{255,0,0});checkPixel(world,77,115,{0,255,0});
        if(renderer.uploads()!=2)fail("World terrain upload count");
        using drakengard::native_terrain::Perspective;
        Perspective perspective{{2.048f,0,0,0, 0,-2.048f,0,0, 0,0,1,0,
                                 128,128,262144,1}, {1,1,1}, {0,0}, {256,256}};
        const std::vector<uint32_t> both{0,1};
        const auto projected=target.draw(renderer,matrix,Preview::Rgb,&both,&perspective);
        checkPixel(projected,128,115,{255,0,0});checkPixel(projected,77,115,{0,255,0});
        // Verified formula scales the local coordinate, not the cluster origin.
        perspective.mapScale[0]=2.0f;
        const auto scaled=target.draw(renderer,matrix,Preview::Rgb,&left,&perspective);
        checkPixel(scaled,77,115,{255,0,0});checkPixel(scaled,205,115,{0,0,0});
        if(renderer.uploads()!=2)fail("Perspective re-uploaded terrain resource");

        auto mixedBytes=synthetic(true);
        native_terrain::Mesh mixed;native_terrain::VariantMesh variants;
        if(!native_terrain::parse(mixedBytes,mixed) || !native_terrain::parseVariants(mixedBytes,mixed,variants) ||
           mixed.strips.size()!=1 || variants.strips.size()!=1 || variants.strips[0].type!=2)
            fail("Mixed type400/type2 immutable mesh parse failed");
        auto ordinary=native_terrain::ordinaryStrips(mixed,variants);
        renderer.setResource(mixedBytes,ordinary);
        const std::array<float,16> mixedMatrix{.001f,0,0,0,0,.001f,0,0,0,0,.001f,0,0,0,0,1};
        if(target.draw(renderer,mixedMatrix,Preview::Rgb,&both)!=rgb)
            fail("Native type2 packed batch draw differs from equivalent type400 geometry");
        if(renderer.uploads()!=3)fail("Mixed geometry uploaded incorrectly");
        // Synthetic indexed terrain sample: discontiguous raw texel chunks,
        // low/high nibble order, 8-bit CSM1 swap, negative repeat and clamp.
        auto textured=synthetic();native_terrain::Mesh texturedMesh;
        if(!native_terrain::parse(textured,texturedMesh))fail("Textured fixture parse failed");
        const auto uvAt=[&](size_t strip,int16_t u,int16_t v){
            for(size_t j=0;j<3;++j) {
                size_t at=texturedMesh.strips[strip].uvOffset+j*4;
                textured[at]=uint8_t(u);textured[at+1]=uint8_t(uint16_t(u)>>8);
                textured[at+2]=uint8_t(v);textured[at+3]=uint8_t(uint16_t(v)>>8);
            }
        };
        uvAt(0,-512,3072);uvAt(1,-512,3072);
        using Format=native_terrain::TextureFormat;
        using Binding=drakengard::native_terrain::MaterialBinding;
        std::array<Binding,2> bindings{};
        auto& four=bindings[0];auto& eight=bindings[1];
        four.texture.width=eight.texture.width=4;
        four.texture.height=eight.texture.height=2;
        four.texture.format=Format::Index4;eight.texture.format=Format::Index8;
        four.palette.format=eight.palette.format=Format::Rgba32Palette;
        four.palette.width=8;four.palette.height=2;
        eight.palette.width=eight.palette.height=16;
        const auto appendBytes=[&](std::initializer_list<uint8_t> v){
            native_terrain::TextureChunk c{uint32_t(textured.size()),uint32_t(v.size())};
            textured.insert(textured.end(),v);return c;
        };
        four.texture.chunks.push_back(appendBytes({0x21,0x43}));
        appendBytes({0xff,0xff}); // deliberate source gap, must not be sampled
        four.texture.chunks.push_back(appendBytes({0x65,0xa7}));
        eight.texture.chunks.push_back(appendBytes({1,2,3,4,5,6,7,8}));
        const auto palette=[&](Binding& b,uint32_t entries){
            native_terrain::TextureChunk c{uint32_t(textured.size()),entries*4};
            textured.resize(textured.size()+c.size);
            b.palette.chunks.push_back(c);return c.offset;
        };
        const auto pal4=palette(four,16),pal8=palette(eight,256);
        const auto rgba=[&](uint32_t base,uint32_t idx,std::array<uint8_t,4> c){
            std::copy(c.begin(),c.end(),textured.begin()+base+idx*4);
        };
        rgba(pal4,10,{201,91,23,128});rgba(pal4,5,{43,71,201,128});
        rgba(pal4,2,{20,40,60,128});rgba(pal4,3,{40,80,120,128});
        rgba(pal8,16,{17,231,53,128});
        const std::array<uint32_t,2> materialIds{0,1};
        renderer.setResource(textured,texturedMesh.strips,{},bindings,materialIds);
        const auto indexed=target.draw(renderer,mixedMatrix,Preview::Texture,&both);
        checkPixel(indexed,77,115,{201,91,23}); // wrapped p7 high nibble index10
        checkPixel(indexed,179,115,{17,231,53}); // wrapped p7 index8 -> CLUT16
        if(indexed[(size_t(115)*Size+77)*4+3]!=128)fail("Palette alpha changed");
        const auto modulated=target.draw(renderer,mixedMatrix,Preview::PlainModulate,&both);
        checkPixel(modulated,77,115,{255,0,0});checkPixel(modulated,179,115,{0,255,0});
        if(renderer.uploads()!=4)fail("Texture draw re-uploaded material resources");
        four.clampU=true;
        renderer.setResource(textured,texturedMesh.strips,{},bindings,materialIds);
        const auto clamped=target.draw(renderer,mixedMatrix,Preview::Texture,&left);
        checkPixel(clamped,77,115,{43,71,201});
        four.linearFilter=true;
        uvAt(0,2048,1024); // exactly half between texel centers 1 and 2, row 0
        renderer.setResource(textured,texturedMesh.strips,{},bindings,materialIds);
        const auto linear=target.draw(renderer,mixedMatrix,Preview::Texture,&left);
        checkPixel(linear,77,115,{30,60,90});
        // Unbound material draw fails rather than silently showing untextured pixels.
        const std::array<uint32_t,2> missing{0,UINT32_MAX};
        renderer.setResource(textured,texturedMesh.strips,{},bindings,missing);
        bool missingRejected=false;
        try {target.draw(renderer,mixedMatrix,Preview::Texture,&right);}catch(const std::runtime_error&){missingRejected=true;}
        if(!missingRejected)fail("Unbound terrain material drew");
        auto invalidBindings=bindings;invalidBindings[0].texture.chunks[0].offset=UINT32_MAX;
        bool rangeRejected=false;
        try{renderer.setResource(textured,texturedMesh.strips,{},invalidBindings,materialIds);}
        catch(const std::runtime_error&){rangeRejected=true;}
        if(!rangeRejected || renderer.uploads()!=7 ||
           target.draw(renderer,mixedMatrix,Preview::Texture,&left)!=linear)
            fail("Invalid terrain texture lost resident material data");

        // Explicit new shading path: original plain vertex RGB bytes,
        // fog factor quantized at the vertex and integer color blend.
        four.linearFilter=false;rgba(pal4,3,{40,80,120,64});
        const std::array<std::array<int32_t,3>,2> textureOrigins{{{0,0,0},{0,0,0}}};
        renderer.setResource(textured,texturedMesh.strips,textureOrigins,bindings,materialIds);
        Perspective fogView{{2.048f,0,0,0,0,-2.048f,0,0,0,0,1,0,
                             128,128,100,1},{1,1,1},{0,0},{256,256}};
        fogView.fog={0,2,{100,120,140}}; // H.w=1 => F=int(127.5)=127
        auto nearestFog=target.draw(renderer,mixedMatrix,Preview::PlainModulateFog,&left,&fogView);
        checkPixel(nearestFog,77,115,{89,60,70});
        const auto linearFog=target.draw(renderer,mixedMatrix,Preview::PlainModulateFogLinearApprox,&left,&fogView);
        checkPixel(linearFog,77,115,{79,60,70});
        if(renderer.uploads()!=8)fail("Fog/filter update re-uploaded material resources");

        // Pass2 RGB-only blend: source alpha64 -> factor1/2, destination
        // alpha and depth untouched, caller GL color/blend state restored.
        target.bindFbo(Framebuffer,target.fbo);glDepthMask(GL_TRUE);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        glClearColor(20.0f/255,40.0f/255,60.0f/255,159.0f/255);
        glClearDepth(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::RgbOnlyBlend);
        const auto blended=target.read();
        checkPixel(blended,77,115,{55,50,65});
        if(blended[(size_t(115)*Size+77)*4+3]!=159)fail("RGB-only blend wrote destination alpha");
        float depthAfter=0;glReadPixels(77,115,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depthAfter);
        if(depthAfter!=1.0f)fail("RGB-only blend wrote depth");
        std::array<GLboolean,4> mask{};
        glGetBooleanv(GL_COLOR_WRITEMASK,mask.data());
        if(mask!=std::array<GLboolean,4>{GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE} || glIsEnabled(GL_BLEND))
            fail("RGB-only blend failed to restore caller GL state");
        if(renderer.uploads()!=8)fail("Blend state changed immutable terrain resource generation");

        // Secondary dual layer: original RGBA stride and missing normal,
        // noperspective alpha64 * texture alpha64 >> 7 = 32 (blend=1/4).
        auto dualStrips=texturedMesh.strips;
        dualStrips[0].vectorOffset=UINT32_MAX;
        dualStrips[0].rgbOffset=static_cast<uint32_t>(textured.size());
        for(int i=0;i<3;++i)textured.insert(textured.end(),{255,0,0,64});
        const std::array<uint8_t,2> rgbaStrides{4,3};
        renderer.setResource(textured,dualStrips,textureOrigins,bindings,materialIds,rgbaStrides);
        const auto resetBlendTarget=[&]{
            target.bindFbo(Framebuffer,target.fbo);glDepthMask(GL_TRUE);
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
            glClearColor(20.0f/255,40.0f/255,60.0f/255,159.0f/255);
            glClearDepth(1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        };
        resetBlendTarget();
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::RgbOnlyBlend);
        const auto dualSecondary=target.read();
        checkPixel(dualSecondary,77,115,{37,45,63});
        if(dualSecondary[(size_t(115)*Size+77)*4+3]!=159)fail("Dual secondary wrote destination alpha");
        glReadPixels(77,115,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depthAfter);
        if(depthAfter!=1.0f)fail("Dual secondary wrote depth");

        // Primary FB_ONLY split: alpha32 fails a ref of 122, writes raw
        // source alpha through dual-source blending, but does not touch Z.
        // Accepted alpha with ref16 writes Z and preserves source alpha.
        resetBlendTarget();fogView.alphaReference=122;
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::BlendDepthFailColor);
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::BlendDepthPass);
        auto failedAlpha=target.read();checkPixel(failedAlpha,77,115,{37,45,63});
        if(failedAlpha[(size_t(115)*Size+77)*4+3]!=32)fail("Primary failure did not preserve source alpha byte");
        glReadPixels(77,115,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depthAfter);
        if(depthAfter!=1.0f)fail("Primary alpha failure wrote depth");
        resetBlendTarget();fogView.alphaReference=16;
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::BlendDepthFailColor);
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::BlendDepthPass);
        auto passedAlpha=target.read();checkPixel(passedAlpha,77,115,{37,45,63});
        if(passedAlpha[(size_t(115)*Size+77)*4+3]!=32)fail("Primary alpha pass changed source alpha byte");
        glReadPixels(77,115,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&depthAfter);
        if(std::abs(depthAfter-(1.0f-100.0f/65535.0f))>0.00001f)fail("Primary alpha pass did not write native depth");
        if(renderer.uploads()!=9)fail("Dual layer/alpha reference changed immutable upload generation");

        // Optional geometry-stage clipping: all-positive triangles retain
        // source attributes, while negative-W crossings are clipped before
        // fog/Z quantization instead of interpolating invalid wrapped depth.
        using drakengard::native_terrain::ClipMode;
        target.clear();
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,fogView,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::OpaqueDiagnostic,
            ClipMode::HomogeneousGpuDiagnostic);
        checkPixel(target.read(),77,115,{89,60,70});
        Perspective crossing{{8.533333f,0,0,0,-6.144f,-6.72f,0,-.048f,0,0,0,0,
                             277.333333f,190,200,.5f},{1,1,1},{0,0},{256,256}};
        crossing.fog={.5f,2,{0,0,180}};
        // Left source triangle H.w=(2,2,-1), with a bottom guardband clip.
        target.clear();
        renderer.drawDescriptorsProjected(target.fbo,Size,Size,crossing,left,Preview::PlainModulateFog,
            drakengard::native_terrain::DepthMode::SharedOrdinary16,drakengard::native_terrain::AlphaMode::OpaqueDiagnostic,
            ClipMode::HomogeneousGpuDiagnostic);
        const auto clippedCrossing=target.read();
        const size_t crossingPixel=(size_t(30)*Size+128)*4;
        std::cout<<"crossing pixel "<<int(clippedCrossing[crossingPixel])<<","<<int(clippedCrossing[crossingPixel+1])<<","<<int(clippedCrossing[crossingPixel+2])<<"\n";
        if(clippedCrossing[crossingPixel]<5 || clippedCrossing[crossingPixel+2]<100 ||
           clippedCrossing[crossingPixel+2]>150)fail("Native clipped triangle lost valid fogged texture");
        if(renderer.uploads()!=9)fail("Clip program selection re-uploaded immutable terrain resources");

    });
    std::cout<<"Native KVM parser -> GPU packed strips, signed position/vector/UV, RGB, camera transform, "
             <<"clipping, signed Q4 cluster origins, explicit perspective, type2 batch geometry, descriptor subsets, packed indexed material sampling, integer fog/plain color, RGB-only alpha/no-depth writes, packed dual RGBA/alpha partition, optional GPU homogeneous clipping and immutable upload passed\n";
}

void writePpm(const std::filesystem::path& path,const std::vector<uint8_t>& pixels,int width,int height){
    std::ofstream out(path,std::ios::binary);
    if(!out)fail("Cannot open terrain diagnostic output");
    out<<"P6\n"<<width<<' '<<height<<"\n255\n";
    for(int y=height-1;y>=0;--y)for(int x=0;x<width;++x)
        out.write(reinterpret_cast<const char*>(pixels.data()+(size_t(y)*width+x)*4),3);
    if(!out)fail("Cannot save terrain diagnostic output");
}
void validateUpload(std::vector<uint8_t> bytes) {
    native_terrain::Mesh mesh;
    if(!native_terrain::parse(bytes,mesh)||mesh.strips.empty())fail("Packed KVM resource rejected");
    if(mesh.unsupportedDescriptors!=0)fail("KVM contains unsupported descriptors; refusing partial output");
    drakengard::runGpuTask([&]{
        drakengard::GpuContextScope ctx;
        Renderer renderer; renderer.setResource(bytes,mesh.strips);
        if(renderer.uploads()!=1)fail("KVM resource upload count mismatch");
    });
    uint64_t vertices=0;
    for(const auto& strip:mesh.strips)vertices+=strip.vertexCount;
    std::cout<<"Native KVM uploaded without rendering: bytes="<<bytes.size()<<" descriptors="
             <<mesh.descriptors.size()<<" strips="<<mesh.strips.size()<<" vertices="<<vertices<<'\n';
}
void renderMesh(std::vector<uint8_t> bytes,const std::filesystem::path& matrixPath,
                const std::filesystem::path& output,bool world=false,bool visualOnly=false){
    native_terrain::Mesh mesh;
    if(!native_terrain::parse(bytes,mesh)||mesh.strips.empty())fail("Packed KVM resource rejected");
    if(mesh.unsupportedDescriptors!=0 && !visualOnly)
        fail("KVM contains unsupported descriptors; refusing partial output");
    std::vector<std::array<int32_t,3>> origins;
    if(world){
        origins.reserve(mesh.strips.size());
        for(const auto& strip:mesh.strips){
            if(strip.descriptor>=mesh.descriptors.size())fail("Terrain strip has no descriptor");
            const auto cluster=mesh.descriptors[strip.descriptor].clusterIndex;
            if(cluster>=mesh.clusters.size())fail("Terrain descriptor has no verified cluster origin");
            origins.push_back(mesh.clusters[cluster].packedOrigin);
        }
    }
    std::array<float,16> matrix{};
    std::ifstream in(matrixPath);
    for(auto& x:matrix)if(!(in>>x))fail("Need 16 explicit column-major clip matrix values");
    std::string trailing;
    if(in>>trailing)fail("Unexpected extra clip matrix input");
    std::vector<uint8_t> result;
    drakengard::runGpuTask([&]{
        drakengard::GpuContextScope ctx;
        Renderer renderer; renderer.setResource(bytes,mesh.strips,origins);
        Target target(MapSize);result=target.draw(renderer,matrix);
    });
    writePpm(output,result,MapSize,MapSize);
    uint64_t vertices=0;
    for(const auto& strip:mesh.strips)vertices+=strip.vertexCount;
    size_t nonblack=0;
    for(size_t p=0;p<result.size();p+=4)nonblack+=bool(result[p]||result[p+1]||result[p+2]);
    std::cout<<"Native terrain RGB-only diagnostic: descriptors="<<mesh.descriptors.size()
             <<" supported="<<(mesh.descriptors.size()-mesh.unsupportedDescriptors)
             <<" unsupported="<<mesh.unsupportedDescriptors
             <<" strips="<<mesh.strips.size()<<" vertices="<<vertices
             <<" worldQ4="<<world<<" visual_only="<<visualOnly<<" nonblack_pixels="<<nonblack
             <<" (explicit supplied transform; no gameplay/material fidelity claim)\n";
}
// Partial actual-camera geometry diagnostic. Input contains only observed
// source selections from one named trace cohort. It is not a full scene replay.
void renderObserved(std::vector<uint8_t> bytes,const std::filesystem::path& selectionPath,
                    const std::filesystem::path& output,bool type2Verified,bool approximateTexture=false){
    native_terrain::Mesh mesh;native_terrain::VariantMesh variants;
    if(!native_terrain::parse(bytes,mesh) || !native_terrain::parseVariants(bytes,mesh,variants))
        fail("Observed KVM resource parse rejected");
    int width=0,height=0;uint32_t count=0;
    drakengard::native_terrain::Perspective view{};
    std::ifstream in(selectionPath); if(!(in>>width>>height) || width<1 || height<1 || width>4096 || height>4096)
        fail("Observed target dimensions invalid");
    for(auto& x:view.projection)if(!(in>>x))fail("Need 16 explicit observed projection values");
    for(auto& x:view.mapScale)if(!(in>>x))fail("Need observed three-axis map scale");
    for(auto& x:view.viewportOrigin)if(!(in>>x))fail("Need observed viewport origin");
    for(auto& x:view.viewportSize)if(!(in>>x))fail("Need observed viewport size");
    if(!(in>>count) || !count || count>8192)fail("Observed descriptor count invalid");
    std::vector<uint32_t> selected;
    uint32_t skippedType2=0,skippedDual=0;
    std::map<uint32_t,std::pair<uint32_t,uint32_t>> listOffsets;
    for(uint32_t i=0;i<count;++i){
        uint32_t descriptor=0,cluster=0,pass=0,lod=0,listA=0,listB=0;
        std::array<int32_t,3> origin{};
        if(!(in>>descriptor>>cluster>>pass>>lod>>listA>>listB>>origin[0]>>origin[1]>>origin[2]))
            fail("Incomplete observed descriptor record");
        if(descriptor>=mesh.descriptors.size() || cluster>=mesh.clusters.size() || pass>=3 || lod>=4)
            fail("Observed descriptor bounds invalid");
        const auto& d=mesh.descriptors[descriptor];const auto& c=mesh.clusters[cluster];
        const size_t slot=3*(pass*4+lod);
        if(c.referenceWords[slot]!=mesh.sections[3]+32*descriptor ||
           c.referenceWords[slot+1]!=listA || c.referenceWords[slot+2]!=listB ||
           c.packedOrigin!=origin || d.clusterIndex!=cluster)
            fail("Observed descriptor triple/origin does not match local KVM");
        if(d.type==0x400 || (d.type==2 && type2Verified)){
            selected.push_back(descriptor);
            const auto lists=std::pair{listA,listB};
            const auto [it,inserted]=listOffsets.emplace(descriptor,lists);
            if(!inserted && it->second!=lists)fail("Observed material lists ambiguous within descriptor");
        }
        else if(d.type==2)++skippedType2;
        else if(d.type==0x100 || d.type==0x20000)++skippedDual;
        else fail("Observed descriptor format not verified");
    }
    std::string trailing;if(in>>trailing)fail("Unexpected extra observed descriptor input");
    if(selected.empty())fail("No verified projection variants in observed cohort");
    const auto strips=type2Verified?native_terrain::ordinaryStrips(mesh,variants):mesh.strips;
    std::vector<std::array<int32_t,3>> origins;
    origins.reserve(strips.size());
    for(const auto& strip:strips) {
        const auto cluster=mesh.descriptors[strip.descriptor].clusterIndex;
        if(cluster>=mesh.clusters.size())fail("Missing imported cluster origin");
        origins.push_back(mesh.clusters[cluster].packedOrigin);
    }
    using Binding=drakengard::native_terrain::MaterialBinding;
    using Format=native_terrain::TextureFormat;
    std::vector<Binding> bindings;
    std::vector<uint32_t> materialIds(strips.size(),UINT32_MAX);
    uint32_t skippedReserved=0;
    if(approximateTexture){
        std::map<std::pair<uint32_t,uint32_t>,uint32_t> pairs;
        std::map<uint32_t,bool> rejected;
        for(size_t i=0;i<strips.size();++i){
            const auto& strip=strips[i];
            const auto lists=listOffsets.find(strip.descriptor);
            if(lists==listOffsets.end())continue;
            const auto [a,b]=lists->second;
            const auto ordinal=strip.materialOrdinal;
            if(ordinal>=uint32_t(bytes[a])+bytes[a+1] || ordinal>=uint32_t(bytes[b])+bytes[b+1])
                fail("Observed material ordinal outside verified texture/palette lists");
            auto pair=std::pair{uint32_t(native_terrain::read16(bytes,a+2+ordinal*2)),
                                uint32_t(native_terrain::read16(bytes,b+2+ordinal*2))};
            if(const auto it=pairs.find(pair);it!=pairs.end()){
                if(it->second==UINT32_MAX)rejected[strip.descriptor]=true;
                materialIds[i]=it->second;continue;
            }
            Binding binding;
            if(!native_terrain::parseTextureResource(bytes,mesh,pair.first,false,binding.texture) ||
               !native_terrain::parseTextureResource(bytes,mesh,pair.second,true,binding.palette))
                fail("Observed indexed texture/palette resource invalid");
            if(binding.texture.format==Format::Reserved || binding.palette.format==Format::Reserved){
                pairs.emplace(pair,UINT32_MAX);rejected[strip.descriptor]=true;continue;
            }
            // Explicit texture-only diagnostic assumption: nearest filter,
            // repeat addressing. No real filter, alpha/depth or lighting parity.
            binding.linearFilter=false;binding.clampU=false;binding.clampV=false;
            uint32_t id=static_cast<uint32_t>(bindings.size());
            pairs.emplace(pair,id);materialIds[i]=id;bindings.push_back(std::move(binding));
        }
        selected.erase(std::remove_if(selected.begin(),selected.end(),[&](uint32_t id){
            if(!rejected[id])return false;++skippedReserved;return true;
        }),selected.end());
        if(selected.empty() || bindings.empty())fail("No verified nonreserved materials in observed selection");
    }
    std::vector<uint8_t> result;
    drakengard::runGpuTask([&]{
        drakengard::GpuContextScope ctx;
        Renderer renderer; renderer.setResource(bytes,strips,origins,bindings,materialIds);
        Target target(width,height);target.clear();
        renderer.drawDescriptorsProjected(target.fbo,width,height,view,selected,
            approximateTexture?Preview::Texture:Preview::Rgb);
        result=target.read();
    });
    writePpm(output,result,width,height);
    size_t nonblack=0;for(size_t p=0;p<result.size();p+=4)nonblack+=bool(result[p]||result[p+1]||result[p+2]);
    std::cout<<"Observed KVM cohort "<<(approximateTexture?"texture-only APPROX nearest-repeat":"geometry-only")<<" diagnostic: selected="<<count<<" drawn="<<selected.size()
             <<" skipped_unverified_type2="<<skippedType2<<" skipped_dual_material="<<skippedDual<<" skipped_reserved="<<skippedReserved<<" material_pairs="<<bindings.size()
             <<" nonblack_pixels="<<nonblack<<" target="<<width<<'x'<<height
             <<" (not frame-exact; material/fog/alpha/lighting unresolved)\n";
}
// Ordered coherent capture. Resource bundle contains original immutable KVM
// bytes only; fixture is prepared by the strict capture-log validator.
void renderCaptured(std::span<const uint8_t> bundle,const std::filesystem::path& selectionPath,
                    const std::filesystem::path& output,bool approximateTexture,bool validateOnly=false){
    using Binding=drakengard::native_terrain::MaterialBinding;
    using Format=native_terrain::TextureFormat;
    using Perspective=drakengard::native_terrain::Perspective;
    struct Resource {
        std::span<const uint8_t> bytes;
        native_terrain::Mesh mesh;
        native_terrain::VariantMesh variants;
        std::vector<native_terrain::Strip> ordinary, selected;
        std::vector<std::array<int32_t,3>> origins;
        std::vector<Binding> bindings;
        std::vector<uint32_t> materialIds;
        // A descriptor can be selected with distinct texture lists. Alias
        // metadata by exact triple; raw packed mesh/texture bytes stay resident.
        std::map<std::tuple<uint32_t,uint32_t,uint32_t>,uint32_t> virtualIds;
        std::map<std::pair<uint32_t,uint32_t>,uint32_t> materialPairs;
    };
    struct Draw {uint32_t resource{},virtualId{};uint64_t cameraSequence{};};
    std::ifstream in(selectionPath);
    std::string magic;uint64_t frame=0;uint32_t resourceCount=0,cameraCount=0,drawCount=0;
    int width=0,height=0;
    if(!(in>>magic>>frame>>width>>height>>resourceCount>>cameraCount>>drawCount) ||
       magic!="NATIVE_TERRAIN_CAPTURE_V1" || !frame || width<=0 || height<=0 ||
       width>4096 || height>4096 || resourceCount<1 || resourceCount>16 ||
       cameraCount<1 || cameraCount>1024 || drawCount<1 || drawCount>8192)
        fail("Invalid ordered terrain capture header");
    std::array<float,2> viewportOrigin{},viewportSize{};
    for(auto& x:viewportOrigin)if(!(in>>x))fail("Need exact capture viewport origin");
    for(auto& x:viewportSize)if(!(in>>x))fail("Need exact capture viewport size");
    std::map<uint64_t,Perspective> cameras;
    for(uint32_t i=0;i<cameraCount;++i){
        uint64_t seq=0;Perspective camera{};
        if(!(in>>seq) || !seq)fail("Invalid capture camera sequence");
        for(auto& x:camera.projection)if(!(in>>x) || !std::isfinite(x))fail("Invalid capture projection matrix");
        camera.mapScale={1,1,1}; // verified ordinary setup
        camera.viewportOrigin=viewportOrigin;camera.viewportSize=viewportSize;
        if(!cameras.emplace(seq,camera).second)fail("Duplicate capture camera sequence");
    }
    if(bundle.size()<4 || native_terrain::read32(bundle,0)!=resourceCount)fail("Capture resource count mismatch");
    std::vector<Resource> resources(resourceCount);
    size_t cursor=4;
    for(auto& resource:resources){
        if(!native_terrain::fits(cursor,4,bundle.size()))fail("Truncated capture resource length");
        const auto size=native_terrain::read32(bundle,cursor);cursor+=4;
        if(!size || !native_terrain::fits(cursor,size,bundle.size()))fail("Truncated capture resource bytes");
        resource.bytes=bundle.subspan(cursor,size);cursor+=size;
        if(!native_terrain::parse(resource.bytes,resource.mesh) ||
           !native_terrain::parseVariants(resource.bytes,resource.mesh,resource.variants))
            fail("Capture original KVM import rejected");
        resource.ordinary=native_terrain::ordinaryStrips(resource.mesh,resource.variants);
    }
    if(cursor!=bundle.size())fail("Unexpected capture resource bytes");
    const auto materialId=[&](Resource& r,uint32_t a,uint32_t b,uint32_t ordinal){
        if(ordinal>=uint32_t(r.bytes[a])+r.bytes[a+1] ||
           ordinal>=uint32_t(r.bytes[b])+r.bytes[b+1])fail("Captured material ordinal outside verified lists");
        const auto pair=std::pair{uint32_t(native_terrain::read16(r.bytes,a+2+ordinal*2)),
                                  uint32_t(native_terrain::read16(r.bytes,b+2+ordinal*2))};
        if(const auto it=r.materialPairs.find(pair);it!=r.materialPairs.end())return it->second;
        Binding binding;
        if(!native_terrain::parseTextureResource(r.bytes,r.mesh,pair.first,false,binding.texture) ||
           !native_terrain::parseTextureResource(r.bytes,r.mesh,pair.second,true,binding.palette))
            fail("Captured indexed texture/palette resource invalid");
        uint32_t id=UINT32_MAX;
        if(binding.texture.format!=Format::Reserved && binding.palette.format!=Format::Reserved){
            id=static_cast<uint32_t>(r.bindings.size());r.bindings.push_back(std::move(binding));
        }
        // Diagnostic approximation explicitly nearest-repeat; missing real
        // filter/fog/alpha/lighting state is never represented as verified.
        r.materialPairs.emplace(pair,id);return id;
    };
    std::vector<Draw> draws;
    uint32_t dual=0,reserved=0;
    uint64_t previousDrawSeq=0;
    for(uint32_t i=0;i<drawCount;++i){
        uint64_t seq=0,cam=0;
        uint32_t resource=0,descriptor=0,cluster=0,pass=0,lod=0,a=0,b=0,type=0,ca=0,cb=0;
        std::array<int32_t,3> origin{};
        if(!(in>>seq>>cam>>resource>>descriptor>>cluster>>pass>>lod>>a>>b>>type>>ca>>cb>>origin[0]>>origin[1]>>origin[2]))
            fail("Incomplete ordered capture draw record");
        if(seq<=previousDrawSeq || !cameras.contains(cam) || cam>=seq || resource>=resources.size())
            fail("Ordered capture sequence/resource invalid");
        previousDrawSeq=seq;
        auto& r=resources[resource];const auto& mesh=r.mesh;
        if(descriptor>=mesh.descriptors.size() || cluster>=mesh.clusters.size() || pass>=3 || lod>=4)
            fail("Captured descriptor bounds invalid");
        const auto& d=mesh.descriptors[descriptor];const auto& c=mesh.clusters[cluster];
        const size_t slot=3*(pass*4+lod);
        if(c.referenceWords[slot]!=mesh.sections[3]+32*descriptor ||
           c.referenceWords[slot+1]!=a || c.referenceWords[slot+2]!=b ||
           c.packedOrigin!=origin || d.clusterIndex!=cluster || d.type!=type ||
           !native_terrain::fits(a,2,r.bytes.size()) || r.bytes[a]!=ca || r.bytes[a+1]!=cb)
            fail("Captured descriptor triple/type/count/origin does not match local KVM");
        if(type==0x100 || type==0x20000){++dual;continue;}
        if(type!=2 && type!=0x400)fail("Captured descriptor format unknown");
        const auto key=std::tuple{descriptor,a,b};
        if(const auto existing=r.virtualIds.find(key);existing!=r.virtualIds.end()){
            if(existing->second==UINT32_MAX){++reserved;continue;}
            draws.push_back({resource,existing->second,cam});continue;
        }
        const uint32_t virtualId=static_cast<uint32_t>(r.virtualIds.size());
        const auto first=std::lower_bound(r.ordinary.begin(),r.ordinary.end(),descriptor,
            [](const native_terrain::Strip& s,uint32_t id){return s.descriptor<id;});
        const auto last=std::upper_bound(first,r.ordinary.end(),descriptor,
            [](uint32_t id,const native_terrain::Strip& s){return id<s.descriptor;});
        if(first==last)fail("Captured ordinary descriptor contains no verified strips");
        std::vector<uint32_t> ids;
        bool missing=false;
        for(auto strip=first;strip!=last;++strip){
            const auto id=approximateTexture?materialId(r,a,b,strip->materialOrdinal):UINT32_MAX;
            ids.push_back(id);missing|=approximateTexture && id==UINT32_MAX;
        }
        if(missing){r.virtualIds.emplace(key,UINT32_MAX);++reserved;continue;}
        size_t k=0;
        for(auto strip=first;strip!=last;++strip){
            auto alias=*strip;alias.descriptor=virtualId;r.selected.push_back(alias);
            r.origins.push_back(origin);r.materialIds.push_back(ids[k++]);
        }
        r.virtualIds.emplace(key,virtualId);draws.push_back({resource,virtualId,cam});
    }
    std::string trailing;if(in>>trailing)fail("Unexpected ordered capture input");
    if(draws.empty())fail("No verified ordinary draws in ordered capture");
    if(validateOnly){
        std::cout<<"Ordered capture "<<frame<<" CPU import validation: all_draws="<<drawCount
                 <<" ordinary="<<draws.size()<<" skipped_dual="<<dual<<" resources="<<resourceCount
                 <<" cameras="<<cameraCount<<" (no GPU rendering)\n";return;
    }
    std::vector<uint8_t> result;
    drakengard::runGpuTask([&]{
        drakengard::GpuContextScope ctx;
        std::vector<std::unique_ptr<Renderer>> resident(resources.size());
        for(size_t i=0;i<resources.size();++i){
            auto& r=resources[i];if(r.selected.empty())continue;
            resident[i]=std::make_unique<Renderer>();
            resident[i]->setResource(r.bytes,r.selected,r.origins,r.bindings,r.materialIds);
        }
        Target target(width,height);target.clear();
        // Keep logged order across assets/instances and camera changes; each
        // frame matrix is explicitly captured. Consecutive same-state records
        // may share one native multi-draw submission without reordering.
        for(size_t i=0;i<draws.size();){
            const auto resource=draws[i].resource;
            const auto camera=draws[i].cameraSequence;
            std::vector<uint32_t> ids;
            do{ids.push_back(draws[i++].virtualId);}
            while(i<draws.size() && draws[i].resource==resource && draws[i].cameraSequence==camera);
            resident[resource]->drawDescriptorsProjected(target.fbo,width,height,cameras.at(camera),ids,
                approximateTexture?Preview::Texture:Preview::Rgb);
        }
        result=target.read();
    });
    writePpm(output,result,width,height);
    size_t nonblack=0;for(size_t p=0;p<result.size();p+=4)nonblack+=bool(result[p]||result[p+1]||result[p+2]);
    std::cout<<"Ordered capture "<<frame<<" "<<(approximateTexture?"texture-only APPROX nearest-repeat":"geometry-only")
             <<" validated_draws="<<drawCount<<" rendered="<<draws.size()<<" skipped_dual="<<dual
             <<" skipped_reserved="<<reserved<<" cameras="<<cameraCount<<" resources="<<resourceCount
             <<" nonblack_pixels="<<nonblack<<" target="<<width<<'x'<<height
             <<" (partial native terrain; no scene-equivalence claim)\n";
}
}
int main(int argc,char** argv){
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
    try {
        if(!(argc==4&&std::string_view(argv[1])=="--capture-validate-stdin"))drakengard::initializeRasterDevice();
        if(argc==2&&std::string_view(argv[1])=="--self-test"){selfTest();return 0;}
        if(argc==2&&std::string_view(argv[1])=="--validate-stdin"){
            _setmode(_fileno(stdin),_O_BINARY);
            std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(std::cin),{}};
            validateUpload(std::move(bytes));return 0;
        }
        if(argc==4){
            const std::string_view mode(argv[1]);
            if(mode=="--capture-ordinary-stdin"||mode=="--capture-ordinary-texture-approx-stdin"||mode=="--capture-validate-stdin"){
                _setmode(_fileno(stdin),_O_BINARY);
                std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(std::cin),{}};
                renderCaptured(bytes,argv[2],argv[3],mode=="--capture-ordinary-texture-approx-stdin",mode=="--capture-validate-stdin");return 0;
            }
            if(mode=="--observed-type400-stdin"||mode=="--observed-ordinary-stdin"||mode=="--observed-ordinary-texture-approx-stdin"){
                _setmode(_fileno(stdin),_O_BINARY);
                std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(std::cin),{}};
                renderObserved(std::move(bytes),argv[2],argv[3],mode!="--observed-type400-stdin",mode=="--observed-ordinary-texture-approx-stdin");return 0;
            }
            if(mode=="--stdin"||mode=="--world-stdin"||mode=="--world-visual-only-stdin"){
                _setmode(_fileno(stdin),_O_BINARY);
                std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(std::cin),{}};
                const bool world=mode!="--stdin";
                const bool visualOnly=mode=="--world-visual-only-stdin";
                renderMesh(std::move(bytes),argv[2],argv[3],world,visualOnly);return 0;
            }
        }
        if(argc==5&&std::string_view(argv[1])=="--mesh"){
            std::ifstream file(argv[2],std::ios::binary);
            if(!file)fail("Cannot open supplied mesh resource");
            std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(file),{}};
            renderMesh(std::move(bytes),argv[3],argv[4]);return 0;
        }
        std::cerr<<"usage: native_terrain --self-test | --validate-stdin | --stdin <clip-matrix.txt> <output.ppm> | --world-stdin <clip-matrix.txt> <output.ppm> | --world-visual-only-stdin <clip-matrix.txt> <output.ppm> | --mesh <local-kvm> <clip-matrix.txt> <output.ppm>\n";
        return 2;
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}

