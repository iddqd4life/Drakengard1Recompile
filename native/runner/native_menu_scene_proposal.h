#pragma once
// PRIVATE PROPOSAL (not wired into runner). Camera-independent, verified
// mixed-FPK UI capture. No GS framebuffer/packet, no field-render assumption.
#include "native_menu_assets.h"
#include "native_hud_scene.h"
#include "native_hud_glyph_live.h"
#include <array>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>
namespace drakengard {
// Static original draw traversal: fn27935C at 2793a8 calls 27F774, return
// address 2793b0; fn27F774 saves 0x20 bytes, iterates 64 object-list entries,
// invokes vtable+0x10/+0x14 at 27F7C0. Hook 27F7F4 BEFORE delay-slot SP restore.
// This is a candidate until matched live sprite/event coverage is proven.
inline constexpr uint32_t NativeMenuDrawBeginPc=0x27f774,NativeMenuDrawEndPc=0x27f7f4,NativeMenuDrawReturnPc=0x2793b0;
enum class NativeMenuUiKind:uint8_t {Title, MissionSelect, WeaponSelect};
struct NativeMenuUiResource {
    NativeHudArchiveRef archive;
    std::vector<NativeMenuEntry> originalRows;
};
// Import uses the independently verified exact-revision resource parser.
// Sparse nontexture rows are never submitted to the generic HUD sampler.
template<class VerifySha256>
inline std::shared_ptr<const NativeMenuUiResource> importNativeMenuUiResource(uint32_t root,std::vector<uint8_t> bytes,VerifySha256&& verify){
    NativeMenuPack p;if(!importNativeMenuArchive(root,std::move(bytes),std::forward<VerifySha256>(verify),p))return {};
    std::vector<NativeHudTexture> textures(p.entries.size());std::vector<uint64_t> ids(p.entries.size());
    for(size_t i=0;i<p.entries.size();++i)if(p.entries[i].kind==NativeMenuEntryKind::IndexedTexture){textures[i]=*p.entries[i].texture;ids[i]=p.entries[i].contentId;}
    auto archive=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{root,std::move(p.bytes),std::move(textures),std::move(ids)});
    return std::make_shared<const NativeMenuUiResource>(NativeMenuUiResource{std::move(archive),std::move(p.entries)});
}
struct NativeMenuUiSelection {uint32_t rootIndex{},guestFpkBase{};std::optional<uint32_t> row;};
// Caller supplies the active CPU-selected archive and its guest base. Original
// row is authoritative where known; otherwise use unique exact relocated row
// address, metadata and byte equality, NOT cross-archive texture-ID matching.
inline std::optional<uint32_t> resolveNativeMenuUiRow(const NativeMenuUiResource& r,const NativeMenuUiSelection& s,
        std::span<const uint8_t> ram,const NativeHudTexture& guest,uint64_t id) noexcept{
    const auto& a=r.archive;if(!a||s.rootIndex!=a->rootIndex||s.guestFpkBase<0x10000||
       !nativeHudRange(s.guestFpkBase,a->bytes.size(),ram.size())||r.originalRows.size()!=a->textures.size()||a->identities.size()!=a->textures.size())return {};
    auto fpk=ram.subspan(s.guestFpkBase,a->bytes.size());auto disk=std::span<const uint8_t>(a->bytes);
    if(nativeHudU32(fpk,0)!=0x006b7066||nativeHudU32(fpk,8)!=r.originalRows.size()||nativeHudU32(fpk,0xc)!=16||
       nativeHudU32(fpk,0x10)!=nativeHudU32(disk,0x10)||nativeHudU32(fpk,0x14)!=nativeHudU32(disk,0x10)||nativeHudU32(fpk,0x28)!=nativeHudU32(disk,0x28))return {};
    const size_t table=nativeHudU32(disk,0x10);
    auto match=[&](size_t i){if(i>=r.originalRows.size())return false;const auto& e=r.originalRows[i];if(!e.texture||e.kind!=NativeMenuEntryKind::IndexedTexture||e.contentId!=id)return false;
        const auto& t=*e.texture;const size_t row=table+i*16;
        if(!nativeHudRange(row,16,fpk.size())||uint64_t(s.guestFpkBase)+t.entryOffset!=guest.entryOffset||
           (nativeHudU32(fpk,row)!=0&&nativeHudU32(fpk,row)!=guest.entryOffset)||nativeHudU32(fpk,row+4)!=nativeHudU32(disk,row+4)||
           nativeHudU32(fpk,row+8)!=t.entrySize||nativeHudU32(fpk,row+12)!=0x007a696d||guest.width!=t.width||guest.height!=t.height||guest.bitsPerTexel!=t.bitsPerTexel||
           guest.texelBytes!=t.texelBytes||guest.paletteBytes!=t.paletteBytes||guest.texelOffset-guest.entryOffset!=t.texelOffset-t.entryOffset||guest.paletteOffset-guest.entryOffset!=t.paletteOffset-t.entryOffset||
           !nativeHudRange(guest.texelOffset,guest.texelBytes,ram.size())||!nativeHudRange(guest.paletteOffset,guest.paletteBytes,ram.size()))return false;
        return std::equal(ram.begin()+guest.texelOffset,ram.begin()+guest.texelOffset+guest.texelBytes,disk.begin()+t.texelOffset)&&
               std::equal(ram.begin()+guest.paletteOffset,ram.begin()+guest.paletteOffset+guest.paletteBytes,disk.begin()+t.paletteOffset);};
    if(s.row)return match(*s.row)?s.row:std::nullopt;
    std::optional<uint32_t> result;for(size_t i=0;i<r.originalRows.size();++i)if(match(i)){if(result)return {};result=uint32_t(i);}return result;
}
struct NativeMenuUiFrame {
    uint64_t frameId{};NativeMenuUiKind kind{};
    std::array<uint8_t,4> clearRgba{};
    std::shared_ptr<const NativeHudSceneFrame> ordered;
    size_t spriteCount{},glyphAttempts{},unsupportedCount{};
};
struct NativeMenuUiStats {size_t attempted{},captured{},rejected{},unsupported{};};
class NativeMenuUiBridge {
    NativeHudSceneCollector sprites_;NativeHudGlyphLiveBridge glyphs_;NativeHudBuiltinFont font_;
    std::vector<std::shared_ptr<const NativeMenuUiResource>> resources_;
    mutable std::mutex mutex_;std::shared_ptr<const NativeMenuUiFrame> latest_;
    std::thread::id owner_{};uint64_t active_{},lastStarted_{};uint32_t entrySp_{};NativeMenuUiKind kind_{};
    NativeMenuUiStats stats_{};std::optional<std::array<uint8_t,4>> clear_;
    bool poisoned_{},menuCallback_{};
    bool reject() noexcept{poisoned_=true;++stats_.rejected;return false;}
    bool owned() const noexcept{return active_&&owner_==std::this_thread::get_id();}
public:
    // Import once, not during draw. Only independently authenticated resources.
    template<class VerifySha256> bool preload(uint32_t root,std::vector<uint8_t> bytes,VerifySha256&& verify){
        if(active_||resources_.size()>=4)return false;for(const auto& r:resources_)if(r->archive->rootIndex==root)return false;
        auto r=importNativeMenuUiResource(root,std::move(bytes),std::forward<VerifySha256>(verify));if(!r)return false;resources_.push_back(std::move(r));return true;
    }
    bool setFont(std::span<const uint8_t> elf){return !active_&&importNativeHudBuiltinFont(elf,font_);}
    // boundaryCoverageVerified stays false until a live instrumented test
    // confirms this candidate encloses the real draw list and clear stage.
    bool begin(uint64_t frame,uint32_t pc,uint32_t sp,uint32_t ra,NativeMenuUiKind kind,bool boundaryCoverageVerified) noexcept{
        if(!boundaryCoverageVerified||active_||!frame||frame<=lastStarted_||pc!=NativeMenuDrawBeginPc||ra!=NativeMenuDrawReturnPc||!font_.archive)return false;
        // Only title dispatch statically proven; other menu kinds require more
        // verified CPU gates and coverage before activation.
        if(kind!=NativeMenuUiKind::Title)return false;
        try{if(!sprites_.begin(frame))return false;if(!glyphs_.begin(frame)){sprites_.abort(frame);return false;}active_=lastStarted_=frame;owner_=std::this_thread::get_id();entrySp_=sp;kind_=kind;stats_={};clear_.reset();poisoned_=menuCallback_=false;return true;}catch(...){return false;}
    }
    // Title vtable slot and object base verified statically. Field callbacks
    // or unknown/extra draw-producing UI object classes poison this candidate.
    bool markTitleCallback(uint32_t callPc,uint32_t titleObject) noexcept{
        if(!owned())return false;if(callPc!=0x150840||titleObject!=0x504b40||menuCallback_)return reject();menuCallback_=true;return true;
    }
    bool clear(std::array<uint8_t,4> color,bool sourceVerified) noexcept{
        if(!owned())return false;if(!sourceVerified||clear_||stats_.attempted||glyphs_.stats().attempted)return reject();clear_=color;return true;
    }
    void unsupported() noexcept{if(owned()){poisoned_=true;++stats_.unsupported;}}
    bool sprite(uint32_t pc,std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr,const NativeMenuUiSelection& selection,float f12=0,float f13=1) noexcept{
        if(!owned())return false;++stats_.attempted;if(poisoned_||!menuCallback_||!clear_)return reject();
        try{const NativeMenuUiResource* resource=nullptr;for(const auto& p:resources_)if(p->archive->rootIndex==selection.rootIndex){resource=p.get();break;}if(!resource)return reject();
            auto word=[&](uint32_t p,uint32_t& v){if(!nativeHudRange(p,4,ram.size()))return false;v=nativeHudU32(ram,p);return true;};
            NativeHudRectArgs a{};NativeHudAlternateArgs alt{};NativeHudTexture t{};const bool alternate=pc==0x2c04c8||pc==0x2c0c28;
            if(alternate){if(!captureNativeHudAlternateArgs(pc,gpr,word,f12,f13,alt))return reject();a=alt.rect;}
            else if((pc!=0x2a931c&&pc!=0x2a9754)||!captureNativeHudRectArgs(gpr,word,a))return reject();
            uint64_t id=0;if(!readNativeHudGuestTexture(ram,a.zimAddress,t)||!nativeHudContentIdentity(ram,t,id)||a.depth!=0xffffu)return reject();
            auto row=resolveNativeMenuUiRow(*resource,selection,ram,t,id);if(!row)return reject();
            NativeHudSceneSubmission d{};d.ordinal=uint32_t(stats_.captured);d.sourceFunction=pc;d.gameCaller=alternate?nativeHudAlternateOuterCaller(gpr,word):nativeHudOuterCaller(gpr,word);d.archive=resource->archive;d.entryIndex=*row;d.contentId=id;
            const auto& disk=d.archive->textures[*row];bool ok=false;
            if(alternate){NativeHudAlternateQuad q{};ok=decodeNativeHudAlternateQuad(alt,disk,q);if(ok){d.rect=q.rect;d.alternateQuad=true;d.alternateAnchorOffset=q.anchorOffset;d.alternateScaleXY=q.scaleXY;d.alternateAngle=q.angle;d.alternateRotate=q.rotate;}}
            else ok=pc==0x2a931c?decodeNativeHudRect(a,disk,d.rect):decodeNativeHudTransformedRect(a,disk,f12,f13,d.rect);
            if(!ok||!sprites_.add(active_,std::move(d)))return reject();++stats_.captured;return true;
        }catch(...){return reject();}
    }
    bool glyph(std::span<const uint8_t> ram,std::span<const uint32_t,32> gpr) noexcept{
        if(!owned())return false;if(poisoned_||!menuCallback_||!clear_||!glyphs_.capture(active_,stats_.attempted,ram,gpr))return reject();return true;
    }
    bool end(uint32_t pc,uint32_t sp,uint32_t ra,size_t expectedSprites,size_t expectedGlyphs,bool noUnknownDraws) noexcept{
        if(!owned())return false;const auto frame=active_;active_=0;owner_={};
        if(poisoned_||!menuCallback_||!clear_||!noUnknownDraws||pc!=NativeMenuDrawEndPc||ra!=NativeMenuDrawReturnPc||uint64_t(sp)+0x20!=entrySp_||
           expectedSprites!=stats_.attempted||expectedGlyphs!=glyphs_.stats().attempted){sprites_.abort(frame);glyphs_.abort(frame);return false;}
        try{if(!sprites_.end(frame,expectedSprites)||!glyphs_.end(frame,expectedSprites,true)){sprites_.abort(frame);glyphs_.abort(frame);return false;}
            auto base=sprites_.latest();auto g=glyphs_.latest();std::shared_ptr<const NativeHudSceneFrame> merged;
            if(!base||!g||!mergeNativeHudGlyphs(*base,font_,*g,merged))return false;
            auto result=std::make_shared<const NativeMenuUiFrame>(NativeMenuUiFrame{frame,kind_,*clear_,std::move(merged),expectedSprites,expectedGlyphs,stats_.unsupported});
            std::lock_guard lock(mutex_);latest_=std::move(result);return true;
        }catch(...){return false;}
    }
    // Reader must compare frame ID and active menu kind with presenter state;
    // never display a previously published menu on a new invalid candidate.
    std::shared_ptr<const NativeMenuUiFrame> latest(uint64_t current,NativeMenuUiKind kind)const noexcept{
        std::lock_guard lock(mutex_);return latest_&&latest_->frameId==current&&latest_->kind==kind?latest_:nullptr;
    }
};
// Render only a validated current UI frame into the native target. Caller owns
// native clear/context and presentation. Existing HudSceneRenderer accepts the
// exact ordered immutable sprite/glyph submissions, no world camera. This is
// deliberately not a replacement for an unverified loading/movie frame.
template<class ClearNativeColor,class DrawNativeHud>
inline bool presentNativeMenuUi(const NativeMenuUiFrame& frame,uint64_t current,NativeMenuUiKind kind,ClearNativeColor&& clear,DrawNativeHud&& draw){
    if(!current||frame.frameId!=current||frame.kind!=kind||frame.unsupportedCount||!frame.ordered||frame.ordered->frameId!=current||
       frame.ordered->draws.size()<frame.spriteCount||frame.ordered->draws.size()>frame.spriteCount+frame.glyphAttempts)return false;
    if(!clear(frame.clearRgba))return false;return draw(*frame.ordered,640,480);
}
} // namespace drakengard
