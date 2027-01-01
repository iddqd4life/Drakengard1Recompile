#pragma once
#include <cstdint>
#include <string_view>

namespace drakengard {
void* gpuProc(const char* name);

// ALPHA=0x58 (Cs*Ad/128+Cd), COLCLAMP=1, FBA=0, PSMCT32.
// sourceRgba8 is the *already quantized* post-texture/post-fog RGBA byte value.
// Sample the copy taken immediately before this primitive; no fixed GL blend.
inline constexpr std::string_view nativeActorOverlayBlendGlsl = R"GLSL(
vec4 nativeActorOverlayBlendRgba8(ivec4 sourceRgba8, sampler2D previousColor) {
    ivec4 dst = ivec4(round(texelFetch(previousColor, ivec2(gl_FragCoord.xy), 0) * 255.0));
    return vec4(min(ivec3(255), dst.rgb+((sourceRgba8.rgb*dst.a)>>7)),sourceRgba8.a)/255.0;
}
)GLSL";

#if defined(_WIN32)
#define DRAKENGARD_OVERLAY_GL_CALL __stdcall
#else
#define DRAKENGARD_OVERLAY_GL_CALL
#endif
// Context-owned scratch diagnostic for a non-multisample GL_RGBA8 native FBO.
// Copies entire level zero, then the caller binds texture() on its own unit.
// Copy once per ordered triangle where self-overlap is possible. This is a
// correctness tool, not a performance claim. The caller must not sample the
// live FBO texture or cache a scratch name after release().
class NativeActorOverlayColorCopy {
    using U=uint32_t;
    using I=int32_t;
    using Context=void*(DRAKENGARD_OVERLAY_GL_CALL*)();
    using GetInt=void(DRAKENGARD_OVERLAY_GL_CALL*)(U,I*);
    using GenDelete=void(DRAKENGARD_OVERLAY_GL_CALL*)(I,U*);
    using Delete=void(DRAKENGARD_OVERLAY_GL_CALL*)(I,const U*);
    using Bind=void(DRAKENGARD_OVERLAY_GL_CALL*)(U,U);
    using Parameter=void(DRAKENGARD_OVERLAY_GL_CALL*)(U,U,I);
    using LevelParameter=void(DRAKENGARD_OVERLAY_GL_CALL*)(U,I,U,I*);
    using Image=void(DRAKENGARD_OVERLAY_GL_CALL*)(U,I,I,I,I,I,U,U,const void*);
    using Copy=void(DRAKENGARD_OVERLAY_GL_CALL*)(U,U,I,I,I,I,U,U,I,I,I,I,I,I,I);
    using GetError=U(DRAKENGARD_OVERLAY_GL_CALL*)();
    template<class T> static T proc(const char* name) {return reinterpret_cast<T>(gpuProc(name));}
    static void* current() {auto f=proc<Context>("wglGetCurrentContext");return f?f():nullptr;}
    static constexpr U tex2d=0x0de1, rgba8=0x8058, unpack=0x88ec;
    void* owner_{};
    U texture_{};
    I width_{},height_{};
public:
    NativeActorOverlayColorCopy()=default;
    NativeActorOverlayColorCopy(const NativeActorOverlayColorCopy&)=delete;
    NativeActorOverlayColorCopy& operator=(const NativeActorOverlayColorCopy&)=delete;
    ~NativeActorOverlayColorCopy(){release();}
    U texture()const{return texture_;}
    I width()const{return width_;}
    I height()const{return height_;}
    // Explicitly release before destroying/switching away from the owning
    // context. A different/unbound context cannot delete this object safely.
    bool release() {
        if(!texture_)return true;
        if(current()!=owner_)return false;
        auto del=proc<Delete>("glDeleteTextures");
        if(!del)return false;
        del(1,&texture_);texture_=0;width_=height_=0;owner_=nullptr;return true;
    }
    // Requires a clean GL error state on entry. Returns false if the source
    // format/size, current context, GL4.3 copy API or operation is unsupported.
    // Does not alter texture-unit selection, FBO bindings, unpack buffer,
    // viewport/scissor, blend/depth state, or the current 2D texture binding.
    bool copy(U source,I width,I height) {return copyRegion(source,width,height,0,0,width,height);}
    // Same-size scratch storage, only overwrite the requested exact texels.
    // Caller must prove every fragment fetch lies within this region.
    bool copyRegion(U source,I width,I height,I x,I y,I regionW,I regionH) {
        if(width<=0||height<=0||x<0||y<0||regionW<=0||regionH<=0||
           regionW>width||regionH>height||x>width-regionW||y>height-regionH)return false;
        auto ctx=current();
        if(!ctx||(owner_&&ctx!=owner_)||!source||source==texture_||width<=0||height<=0)return false;
        auto get=proc<GetInt>("glGetIntegerv");
        auto gen=proc<GenDelete>("glGenTextures");
        auto bind=proc<Bind>("glBindTexture");
        auto bindBuffer=proc<Bind>("glBindBuffer");
        auto param=proc<Parameter>("glTexParameteri");
        auto level=proc<LevelParameter>("glGetTexLevelParameteriv");
        auto image=proc<Image>("glTexImage2D");
        auto copyImage=proc<Copy>("glCopyImageSubData");
        auto error=proc<GetError>("glGetError");
        if(!get||!gen||!bind||!bindBuffer||!param||!level||!image||!copyImage||!error||error())return false;
        I prev{},unpackPrev{},sourceW{},sourceH{},format{};
        get(0x8069,&prev);get(0x88ef,&unpackPrev);
        bind(tex2d,source);
        level(tex2d,0,0x1000,&sourceW);
        level(tex2d,0,0x1001,&sourceH);
        level(tex2d,0,0x1003,&format);
        bind(tex2d,U(prev));
        if(error()||sourceW!=width||sourceH!=height||format!=I(rgba8))return false;
        if(!texture_) {
            gen(1,&texture_);
            if(!texture_)return false;
            owner_=ctx;
        }
        if(width_!=width||height_!=height) {
            bind(tex2d,texture_);
            bindBuffer(unpack,0);
            image(tex2d,0,I(rgba8),width,height,0,0x1908,0x1401,nullptr);
            param(tex2d,0x2801,0x2600);param(tex2d,0x2800,0x2600);
            param(tex2d,0x813c,0);param(tex2d,0x813d,0);
            bindBuffer(unpack,U(unpackPrev));bind(tex2d,U(prev));
            if(error()){width_=height_=0;return false;}
            width_=width;height_=height;
        }
        copyImage(source,tex2d,0,x,y,0,texture_,tex2d,0,x,y,0,regionW,regionH,1);
        return error()==0;
    }
};
#undef DRAKENGARD_OVERLAY_GL_CALL
}
