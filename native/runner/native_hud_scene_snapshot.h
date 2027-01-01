#pragma once
#include "native_hud_scene.h"
#include <bit>
#include <cstring>
#include <limits>

namespace drakengard {
namespace native_hud_snapshot_detail {
inline constexpr std::array<uint8_t,8> magic{'D','1','H','U','D','S','N','5'};
inline uint64_t digest(std::span<const uint8_t> v) noexcept {
    uint64_t h=14695981039346656037ull;for(auto b:v){h^=b;h*=1099511628211ull;}return h;
}
inline void put(std::vector<uint8_t>& b,uint64_t x,size_t n){for(size_t i=0;i<n;++i)b.push_back(uint8_t(x>>(8*i)));}
inline bool get(std::span<const uint8_t> b,size_t& pos,uint64_t& x,size_t n){
    if(pos>b.size()||n>b.size()-pos)return false;x=0;for(size_t i=0;i<n;++i)x|=uint64_t(b[pos++])<<(8*i);return true;
}
inline bool validRect(const NativeHudRect& r,const NativeHudTexture& t) noexcept {
    for(auto a:{r.destination,r.source,r.rgbaScale,r.transform})for(float v:a)if(!std::isfinite(v))return false;
    return r.destination[2]>0&&r.destination[3]>0&&r.source[2]>0&&r.source[3]>0&&
        r.texture==std::array<uint32_t,4>{t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width}&&r.textureHeight==t.height;
}
}
// Only draw metadata and content IDs. Original texture bytes must be supplied
// via independently validated local archive import when replaying a snapshot.
inline bool encodeNativeHudSceneSnapshot(const NativeHudSceneFrame& frame,std::vector<uint8_t>& output) noexcept {
    using namespace native_hud_snapshot_detail;
    if(!frame.frameId||frame.draws.size()>8192)return false;
    try{
        std::vector<uint8_t> b(magic.begin(),magic.end());const bool magicVersion=std::any_of(frame.draws.begin(),frame.draws.end(),[](const auto& d){return d.magicCoreWidth!=NativeHudMagicNoCore;});const bool chargeVersion=std::any_of(frame.draws.begin(),frame.draws.end(),[](const auto& d){return d.magicChargeWidthAfter!=NativeHudMagicNoCore;});b[7]=chargeVersion?'7':magicVersion?'6':'4';put(b,frame.frameId,8);put(b,frame.draws.size(),4);
        for(size_t i=0;i<frame.draws.size();++i){const auto& d=frame.draws[i];
            if(d.ordinal!=i||!d.archive||d.entryIndex>=d.archive->textures.size()||d.entryIndex>=d.archive->identities.size()||
               d.contentId!=d.archive->identities[d.entryIndex]||!validRect(d.rect,d.archive->textures[d.entryIndex])||!nativeHudMagicCoreMetadata(d))return false;
            for(uint32_t x:{d.ordinal,d.sourceFunction,d.gameCaller,d.archive->rootIndex,d.entryIndex,d.rect.depth})put(b,x,4);
            put(b,d.contentId,8);put(b,digest(d.archive->bytes),8);
            // Only the two confirmed source slots/callers carry bounded
            // private CPU material versions. Original resources remain strict.
            const bool counterDelta=d.archive->rootIndex==1028&&d.entryIndex==44&&d.contentId!=0x729e7796f74cde6full;
            const bool digitDelta=d.archive->rootIndex==1028&&d.entryIndex==NativeHudDigitIndex&&d.contentId!=NativeHudDigitOriginalIdentity;
            const auto& t=d.archive->textures[d.entryIndex];
            if(counterDelta&&(d.sourceFunction!=0x2c04c8||d.gameCaller!=0x2be370||t.texelBytes!=1840||t.paletteBytes!=64||
               !nativeHudRange(t.texelOffset,1840,d.archive->bytes.size())||!nativeHudRange(t.paletteOffset,64,d.archive->bytes.size())))return false;
            if(digitDelta&&(!nativeHudDigitCaller(d.sourceFunction,d.gameCaller)||!nativeHudDigitTextureLayout(d.archive)))return false;
            if(digitDelta&&!magicVersion&&!chargeVersion)b[7]='5'; // preserve exact v4 bytes when no new slot delta is needed
            const uint32_t texelDelta=counterDelta?1840u:digitDelta?NativeHudDigitTexelBytes:0u;
            put(b,texelDelta?texelDelta+64u:0u,4);
            if(texelDelta){auto bytes=std::span<const uint8_t>(d.archive->bytes);auto texels=bytes.subspan(t.texelOffset,texelDelta);auto palette=bytes.subspan(t.paletteOffset,64);
                b.insert(b.end(),texels.begin(),texels.end());b.insert(b.end(),palette.begin(),palette.end());}
            for(auto a:{d.rect.destination,d.rect.source,d.rect.rgbaScale,d.rect.transform})for(float v:a)put(b,std::bit_cast<uint32_t>(v),4);
            put(b,uint32_t(d.alternateQuad)|(uint32_t(d.alternateRotate)<<1),4);
            for(float v:{d.alternateAnchorOffset[0],d.alternateAnchorOffset[1],d.alternateScaleXY[0],d.alternateScaleXY[1],d.alternateAngle}){if(!std::isfinite(v))return false;put(b,std::bit_cast<uint32_t>(v),4);}
            if(magicVersion||chargeVersion)put(b,d.magicCoreWidth,4);if(chargeVersion)put(b,d.magicChargeWidthAfter,4);
        }
        put(b,digest(b),8);output=std::move(b);return true;
    }catch(...){return false;}
}
inline bool decodeNativeHudSceneSnapshot(std::span<const uint8_t> b,std::span<const NativeHudArchiveRef> archives,
                                        std::shared_ptr<const NativeHudSceneFrame>& output) noexcept {
    using namespace native_hud_snapshot_detail;
    if(b.size()<28||archives.size()>32||!std::equal(magic.begin(),magic.begin()+7,b.begin())||(b[7]<'1'||b[7]>'7'))return false;
    const bool chargeVersion=b[7]=='7',magicVersion=b[7]=='6'||chargeVersion,digitVersion=b[7]=='5'||magicVersion,materialVersion=b[7]=='4'||digitVersion,paletteVersion=b[7]=='3',alternateVersion=b[7]!='1';
    const size_t recordSize=materialVersion?132+(magicVersion?4:0)+(chargeVersion?4:0):paletteVersion?196:alternateVersion?128:104;
    if(b.size()>28+8192*(materialVersion?recordSize+(digitVersion?1984:1904):recordSize))return false;
    try{
        size_t pos=8;uint64_t frame{},count{};
        if(!get(b,pos,frame,8)||!get(b,pos,count,4)||!frame||count>8192||(materialVersion?b.size()<28+count*recordSize:b.size()!=28+count*recordSize))return false;
        size_t footer=b.size()-8;uint64_t hash{};if(!get(b,footer,hash,8)||hash!=digest(b.first(b.size()-8)))return false;
        std::vector<std::pair<NativeHudArchiveRef,uint64_t>> checked;
        for(const auto& a:archives)if(a)checked.emplace_back(a,digest(a->bytes));
        NativeHudSceneCollector collector;if(!collector.begin(frame))return false;
        for(size_t i=0;i<count;++i){
            std::array<uint32_t,6> p{};uint64_t x{},content{},archiveHash{};
            for(auto& u:p){if(!get(b,pos,x,4))return false;u=uint32_t(x);}
            if(p[0]!=i||!get(b,pos,content,8)||!get(b,pos,archiveHash,8))return false;
            uint64_t deltaSize=0;std::span<const uint8_t> texels,palette;
            if(materialVersion){
                if(!get(b,pos,deltaSize,4)||(deltaSize!=0&&deltaSize!=1904&&(!digitVersion||deltaSize!=1984))||pos>b.size()-8||deltaSize>b.size()-8-pos)return false;
                if(deltaSize){const size_t texelSize=size_t(deltaSize)-64;texels=b.subspan(pos,texelSize);palette=b.subspan(pos+texelSize,64);pos+=size_t(deltaSize);}
            }else if(paletteVersion){
                if(!get(b,pos,deltaSize,4)||(deltaSize!=0&&deltaSize!=64)||pos>b.size()-8||64>b.size()-8-pos)return false;
                auto p=b.subspan(pos,64);pos+=64;if(deltaSize)palette=p;else if(std::any_of(p.begin(),p.end(),[](uint8_t v){return v!=0;}))return false;
            }
            const bool counterDelta=deltaSize&&(p[3]==1028&&p[4]==44&&p[1]==0x2c04c8&&p[2]==0x2be370&&content!=0x729e7796f74cde6full)&&((materialVersion&&deltaSize==1904)||(paletteVersion&&deltaSize==64));
            const bool digitDelta=deltaSize&&digitVersion&&deltaSize==1984&&p[3]==1028&&p[4]==NativeHudDigitIndex&&nativeHudDigitCaller(p[1],p[2])&&content!=NativeHudDigitOriginalIdentity;
            if(deltaSize&&!counterDelta&&!digitDelta)return false;
            if(digitVersion&&p[3]==1028&&((p[4]==44&&content!=0x729e7796f74cde6full&&!counterDelta)||(p[4]==NativeHudDigitIndex&&content!=NativeHudDigitOriginalIdentity&&!digitDelta)))return false;
            NativeHudArchiveRef archive;
            for(const auto& [a,h]:checked)if(a->rootIndex==p[3]&&h==archiveHash){if(archive&&archive!=a)return false;archive=a;}
            if(!archive&&deltaSize){
                for(const auto& original:archives)if(original&&original->rootIndex==1028){
                    auto variant=digitDelta?nativeHudDigitTextureVariant(original,texels,palette):materialVersion?nativeHudCounterTextureVariant(original,texels,palette):nativeHudCounterPaletteVariant(original,palette);
                    if(variant&&digest(variant->bytes)==archiveHash){archive=std::move(variant);break;}
                }
                if(archive){if(checked.size()>=64)return false;checked.emplace_back(archive,archiveHash);}
            }
            // A supplied version must match exactly the resolved immutable data.
            if(archive&&deltaSize){if(p[4]>=archive->textures.size())return false;const auto& t=archive->textures[p[4]];if(digitDelta&&!nativeHudDigitTextureLayout(archive))return false;
                if(!nativeHudRange(t.paletteOffset,64,archive->bytes.size())||!std::equal(palette.begin(),palette.end(),archive->bytes.begin()+t.paletteOffset))return false;
                if(materialVersion&&(texels.size()!=t.texelBytes||!nativeHudRange(t.texelOffset,texels.size(),archive->bytes.size())||!std::equal(texels.begin(),texels.end(),archive->bytes.begin()+t.texelOffset)))return false;
            }
            if(!archive||p[4]>=archive->textures.size()||p[4]>=archive->identities.size()||content!=archive->identities[p[4]])return false;
            const auto& t=archive->textures[p[4]];NativeHudSceneSubmission d{};
            d.ordinal=p[0];d.sourceFunction=p[1];d.gameCaller=p[2];d.archive=std::move(archive);d.entryIndex=p[4];d.rect.depth=p[5];d.contentId=content;
            for(auto* a:{&d.rect.destination,&d.rect.source,&d.rect.rgbaScale,&d.rect.transform})for(float& v:*a){if(!get(b,pos,x,4))return false;v=std::bit_cast<float>(uint32_t(x));}
            if(alternateVersion){if(!get(b,pos,x,4)||x>3)return false;d.alternateQuad=(x&1)!=0;d.alternateRotate=(x&2)!=0;
                for(float* v:{&d.alternateAnchorOffset[0],&d.alternateAnchorOffset[1],&d.alternateScaleXY[0],&d.alternateScaleXY[1],&d.alternateAngle}){if(!get(b,pos,x,4))return false;*v=std::bit_cast<float>(uint32_t(x));if(!std::isfinite(*v))return false;}}
            if(magicVersion){if(!get(b,pos,x,4))return false;d.magicCoreWidth=uint32_t(x);}if(chargeVersion){if(!get(b,pos,x,4))return false;d.magicChargeWidthAfter=uint32_t(x);}
            d.rect.texture={t.texelOffset,t.paletteOffset,t.bitsPerTexel,t.width};d.rect.textureHeight=t.height;
            if(!validRect(d.rect,t)||!collector.add(frame,std::move(d)))return false;
        }
        if(pos!=b.size()-8||!collector.end(frame,count))return false;
        output=collector.latest();return !!output;
    }catch(...){return false;}
}
}
