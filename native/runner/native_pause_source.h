#pragma once
// Pause is authored in the update callback before primary render. Preserve its
// source transaction, not a prior framebuffer or GS packets. Explicit slots
// are from 1A3754/2B2F24, source order within each slot is unchanged.
#include "native_story_menu_live.h"
#include "native_title_modal.h"
#include "native_field_blur_scene.h"
#include "native_hud_ot_plan.h"
#include "native_hud_glyph_snapshot.h"
namespace drakengard {
struct NativePauseFrame {
 uint64_t outer{},primary{};uint32_t root{},object{},phase{};float strength{};bool buttons{};
 NativeFieldBlurInput blur{};uint32_t tintAlpha{};std::array<uint32_t,2> glyphAttempts{};
 std::vector<NativeHudSceneSubmission> draws;std::vector<uint32_t> slots;
 bool coherent()const noexcept{
  if(!outer||!primary||!root||!object||phase>2||!std::isfinite(strength)||strength<0||strength>1||tintAlpha>128||!validNativeFieldBlurInput(blur)||draws.size()!=slots.size())return false;
  if(buttons&&(!glyphAttempts[0]||!glyphAttempts[1]))return false;
  size_t icons=0;uint32_t last=155;for(size_t i=0;i<draws.size();++i){const auto& d=draws[i];const auto slot=slots[i];if(d.ordinal!=i||slot<last||!d.archive||!d.contentId)return false;last=slot;
   if(slot==155){if(d.sourceFunction!=0x2e8874u||i!=0||!tintAlpha)return false;}
   else if(slot==156){if(!buttons||d.sourceFunction!=0x2a6708u)return false;}
   else if(slot==162){if(!buttons||d.sourceFunction!=0x2a931cu||d.gameCaller!=0x2b3100u)return false;++icons;}else return false;}
  return icons==size_t(buttons)&&(!tintAlpha||(!slots.empty()&&slots.front()==155));
 }
};
inline bool nativePauseProofEnabled()noexcept{static bool enabled=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_PAUSE_PROOF");return v&&v[0]=='1'&&!v[1];}();return enabled&&nativeRenderExclusive();}
inline bool nativePauseSourceEnabled()noexcept{static bool enabled=[](){auto* v=std::getenv("DRAKENGARD_NATIVE_PAUSE_SOURCE");return v&&v[0]=='1'&&!v[1];}();return enabled&&nativeRenderExclusive();}
inline bool nativePausePrimaryMatches(uint32_t object,uint32_t mode,uint32_t flags,uint32_t kind) noexcept{return object==0x3b4c20u&&mode==3u&&(flags&0x104u)==0x104u&&kind==4;}
inline bool nativePauseTintArgs(std::span<const uint8_t> b,std::span<const uint32_t,32> g,uint32_t& a)noexcept{
 if(g[31]!=0x1a37c8u||g[4]!=155||g[5]||g[6]||g[7]!=640||g[8]!=480||g[9]!=15||g[10]!=13||g[11]!=10||!nativeHudRange(g[29],4,b.size()))return false;a=nativeHudU32(b,g[29]);return a<=128;
}
inline NativeHudSceneSubmission nativePauseTint(uint32_t alpha){auto material=nativeTitleModalNeutralMaterial();const auto& t=material->textures[0];NativeHudSceneSubmission d{};d.sourceFunction=0x2e8874u;d.gameCaller=0x1a37c8u;d.archive=material;d.contentId=material->identities[0];d.rect.destination={0,0,640,480};d.rect.source={0,0,1,1};d.rect.rgbaScale={15.f/128,13.f/128,10.f/128,alpha/128.f};d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=1;d.rect.depth=0xffff;return d;}
inline size_t nativePauseBeforeSlot(const NativeHudOtPlan& order,const NativeHudGlyphSnapshot& glyphs,uint32_t slot)noexcept{
 size_t count=0;for(const auto& item:order.items){if(item.slot>=slot)break;if(item.event.kind==NativeHudOtKind::Sprite)++count;else if(item.event.kind==NativeHudOtKind::Glyph){if(item.event.ordinal>=glyphs.glyphs.size())return SIZE_MAX;if(glyphs.glyphs[item.event.ordinal].packedIndex!=-1)++count;}}return count;
}
class NativePauseCapture {
 uint64_t outer_{};uint32_t sp_{},stage_{},reason_{};bool active_{},returned_{};unsigned reports_{};NativePauseFrame f_{};
 NativeHudBuiltinFont font_;bool tried_{};std::shared_ptr<const NativePauseFrame> joined_;
 static std::span<const uint8_t> bytes(const uint8_t* mem)noexcept{return mem?std::span<const uint8_t>(mem,0x2000000):std::span<const uint8_t>{};}
 static uint32_t root(std::span<const uint8_t> b)noexcept{return nativeHudRange(0x4f9250,4,b.size())?nativeHudU32(b,0x4f9250):0;}
 static bool matches(std::span<const uint8_t> b,uint32_t obj)noexcept{return nativeHudRange(obj,0x8c,b.size())&&nativePausePrimaryMatches(obj,nativeHudU32(b,obj+4),nativeHudU32(b,obj+0x7c),nativeHudU32(b,obj+0x84));}
 bool reject(uint32_t why)noexcept{if(!reason_)reason_=why;return false;}
 bool font(){if(tried_)return bool(font_.archive);tried_=true;auto path=std::getenv("DRAKENGARD_NATIVE_FIELD_BOOT_ELF");if(!path||!*path)return false;std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);auto n=f.tellg();if(!f||n<=0||n>64*1024*1024)return false;std::vector<uint8_t> b(static_cast<size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);return f&&importNativeHudBuiltinFont(b,font_);}
 bool push(NativeHudSceneSubmission d,uint32_t slot){if(f_.draws.size()>=2048)return reject(10);d.ordinal=uint32_t(f_.draws.size());f_.draws.push_back(std::move(d));f_.slots.push_back(slot);return true;}
public:
 bool active()const noexcept{return active_&&!reason_;}
 void outerBegin(uint64_t outer)noexcept{outer_=outer;sp_=stage_=reason_=0;active_=returned_=false;f_={};joined_.reset();}
 void outerEnd()noexcept{outerBegin(0);}
 void begin(const uint8_t* m,uint32_t object,uint32_t sp,uint32_t ra,uint32_t gp)noexcept{if(!nativePauseSourceEnabled()||!outer_||ra!=0x14043cu)return;try{
  auto b=bytes(m);if(active_||returned_||!matches(b,0x3b4c20)||!nativeHudRange(object,8,b.size())||gp<0x2658||gp-0x2658!=object||!root(b)){reject(1);return;}
  f_.outer=outer_;f_.root=root(b);f_.object=object;f_.phase=nativeHudU32(b,object);f_.strength=std::bit_cast<float>(nativeHudU32(b,object+4))*8.f;if(f_.phase>2||!std::isfinite(f_.strength)||f_.strength<0||f_.strength>1){reject(2);return;}sp_=sp;stage_=0;active_=true;
 }catch(...){reject(3);}}
 void blur(uint32_t a0,uint32_t a1,uint32_t a2,float strength)noexcept{if(!active())return;if(stage_!=0||a0!=151||a1||a2!=0x00808080||strength!=f_.strength){reject(4);return;}uint32_t first=0x00808080,second=0x00808080;if(strength&&!nativeLevelZeroBlurColors(strength,a2,first,second)){reject(4);return;}f_.blur={640,480,first,second,0xa0050u,0x01df0000027f0000ull,0};stage_=1;}
 void dim(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{if(!active()||g[31]!=0x1a37c8u)return;try{uint32_t a{};if(stage_!=1||!nativePauseTintArgs(bytes(m),g,a)){reject(5);return;}f_.tintAlpha=a;if(a)push(nativePauseTint(a),155);stage_=2;}catch(...){reject(5);}}
 void buttons(const uint8_t* m,uint32_t obj)noexcept{if(!active())return;auto b=bytes(m);if(stage_!=2||obj!=0x4f9630u||!nativeHudRange(obj,0x1388,b.size())){reject(6);return;}f_.buttons=nativeHudU32(b,obj+0x137c)!=0;stage_=3;}
 void sprite(const uint8_t* m,uint32_t pc,std::span<const uint32_t,32> g)noexcept{if(!active())return;try{auto b=bytes(m);auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,b.size()))return false;v=nativeHudU32(b,p);return true;};NativeHudRectArgs a{};NativeHudTexture src{};uint64_t id{};if(stage_!=3||!f_.buttons||pc!=0x2a931cu||nativeHudOuterCaller(g,word)!=0x2b3100u||!captureNativeHudRectArgs(g,word,a)||a.depth!=0xffff||!readNativeHudGuestTexture(b,a.zimAddress,src)||!nativeHudContentIdentity(b,src,id)){reject(7);return;}auto ar=nativeStoryCopyTexture(b,src,id);if(!ar){reject(7);return;}NativeHudSceneSubmission d{};d.sourceFunction=pc;d.gameCaller=0x2b3100;d.archive=ar;d.contentId=id;if(!decodeNativeHudRect(a,ar->textures[0],d.rect)||!push(std::move(d),162)){reject(7);return;}stage_=4;}catch(...){reject(7);}}
 void glyph(const uint8_t* m,std::span<const uint32_t,32> g)noexcept{if(!active())return;try{auto b=bytes(m);const auto order=nativeStoryReadMapGlyphSlot(b,g);unsigned i=order.wrapperCaller==0x2b3258u?0:order.wrapperCaller==0x2b328cu?1:2;if(stage_!=4||!f_.buttons||order.slot!=156||i>1||(i==0&&f_.glyphAttempts[1])||!font()){reject(8);return;}++f_.glyphAttempts[i];NativeHudGlyphTraceData d{};if(!decodeNativeHudGlyphTrace(b,g,d)||d.font!=NativeHudBuiltinFontVa||d.headerWord!=0x00010136u||d.fontField4!=224||d.nominal!=24||d.bitmapRel!=0x410||d.stride!=288||d.code>=256||d.depth!=0xffffu||d.metric!=font_.records[d.code].metric||d.packedIndex!=font_.records[d.code].packedIndex){reject(8);return;}NativeHudSceneSubmission out;NativeHudGlyphInput in{d.code,g[31],d.destinationX16,d.destinationY16,d.destinationSize,d.depth,d.r,d.g,d.b,d.alpha};auto result=resolveNativeHudGlyph(font_,in,uint32_t(f_.draws.size()),out);if(result==NativeHudGlyphResolve::Skip){if(!d.sentinel)reject(8);return;}if(result!=NativeHudGlyphResolve::Draw||!d.blockValid||!nativeHudRange(d.bitmapBlock,288,b.size())){reject(8);return;}const auto& t=font_.archive->textures[out.entryIndex];if(!nativeHudRange(t.texelOffset,288,font_.archive->bytes.size())||!std::equal(b.begin()+d.bitmapBlock,b.begin()+d.bitmapBlock+288,font_.archive->bytes.begin()+t.texelOffset)||!push(std::move(out),156))reject(8);
 }catch(...){reject(8);}}
 void leave(const uint8_t* m,uint32_t sp,uint32_t ra)noexcept{if(!active_)return;active_=false;if(reason_||ra!=0x14043cu||uint64_t(sp)+0x30!=sp_||root(bytes(m))!=f_.root||stage_!=(f_.buttons?4:3)){reject(9);return;}if(f_.buttons&&(!f_.glyphAttempts[0]||!f_.glyphAttempts[1])){reject(9);return;}returned_=true;}
 std::shared_ptr<const NativePauseFrame> join(const uint8_t* m,uint64_t primary,uint32_t obj)noexcept{joined_.reset();if(!nativePauseSourceEnabled())return {};auto b=bytes(m);const bool owns=matches(b,obj);
 if(nativePauseProofEnabled()&&obj==0x3b4c20u&&nativeHudRange(obj,0x8c,b.size()))std::fprintf(stderr,"[native-pause-owner] frame=%llu outer=%llu active=%u mode=%u flags=%x kind=%u\n",(unsigned long long)primary,(unsigned long long)outer_,unsigned(owns),nativeHudU32(b,obj+4),nativeHudU32(b,obj+0x7c),nativeHudU32(b,obj+0x84));
 if(!owns)return {};try{
  if(!outer_||!returned_||reason_||root(bytes(m))!=f_.root||primary<=outer_){if(reports_++<20||reports_%120==0)std::fprintf(stderr,"[native-pause-source-reject] outer=%llu primary=%llu reason=%u returned=%u root=%x current=%x stage=%u glyphs=%u,%u\n",(unsigned long long)outer_,(unsigned long long)primary,reason_,unsigned(returned_),f_.root,root(bytes(m)),stage_,f_.glyphAttempts[0],f_.glyphAttempts[1]);return {};}
  if(!nativeStoryOrderMapDraws(f_.draws,f_.slots)){reject(10);return {};}std::stable_sort(f_.slots.begin(),f_.slots.end());f_.primary=primary;if(!f_.coherent()){reject(11);return {};}returned_=false;joined_=std::make_shared<const NativePauseFrame>(std::move(f_));if(nativePauseProofEnabled()||reports_++<20||reports_%120==0)std::fprintf(stderr,"[native-pause-source] outer=%llu primary=%llu root=%x phase=%u strength=%f tint=%u buttons=%u glyphs=%u,%u draws=%zu\n",(unsigned long long)outer_,(unsigned long long)primary,joined_->root,joined_->phase,joined_->strength,joined_->tintAlpha,unsigned(joined_->buttons),joined_->glyphAttempts[0],joined_->glyphAttempts[1],joined_->draws.size());return joined_;
 }catch(...){reject(12);return {};}}
 std::shared_ptr<const NativePauseFrame> joined(uint64_t primary)const noexcept{return joined_&&joined_->primary==primary?joined_:nullptr;}
};
inline thread_local NativePauseCapture nativePauseCapture;
}
