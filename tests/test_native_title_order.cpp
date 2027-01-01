#include "native_title_ui_candidate.h"
#include "native_hud_title_sampling.h"
#include <cstdio>
#include <cstdlib>
using namespace drakengard;
static_assert(NativeTitleSpritesTransition[2].caller==0x2e1c14 && NativeTitleSpritesTransition[2].row==52);
static_assert(NativeTitleSpritesTransition[3].caller==0x2e1d00 && NativeTitleSpritesTransition[3].row==121);
static_assert(NativeTitleSprites8[2].caller==0x2e1ca8 && NativeTitleSprites8[3].row==120);
static_assert(NativeTitleSprites6[2].caller==0x2e1c14 && NativeTitleSprites6[2].row==0);
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed at line %d: %s\n",__LINE__,#x); std::abort(); } } while (false)

static constexpr uint32_t spriteProducer=0x2e190c, spritePc=0x2e1f88, spriteAddr=0x4f94c0;
static constexpr uint32_t textProducer=0x2bf9c8, textPc=0x2bfdf0, textAddr=0x4f94c4;
static constexpr uint32_t footProducer=0x2dca38, footPc=0x2dcd74, footAddr=0x4f94e4;

static void exerciseOrder(unsigned sub, const NativeTitleSpriteSource* sprites, size_t count, size_t glyphs,uint8_t mode=255,uint32_t row=52) {
    NativeTitleOrder order;
    order.selectSubstate(uint8_t(sub));
    for (size_t i=0;i<count;++i) {auto s=sprites[i]; if(i==2&&mode<=2){CHECK(order.selectPressRow(row,mode));s.row=row;} CHECK(order.sprite(s));}
    CHECK(order.seal(spriteProducer,spritePc,spriteAddr));
    for (size_t i=0;i<16;++i) {
        CHECK(order.glyph(0x2a6c7c,false));
        CHECK(order.seal(textProducer,textPc,textAddr));
    }
    for (size_t i=16;i<glyphs;++i) CHECK(order.glyph(0x2a6c7c,i<54));
    CHECK(order.seal(footProducer,footPc,footAddr));
    CHECK(order.complete());
    CHECK(order.sprites()==count && order.glyphAttempts()==glyphs && order.textSeals()==17);
    CHECK(order.sentinels()==38);
    CHECK(!order.glyph(0x2a6c7c,false));
    CHECK(!order.complete());
}

static NativeHudArchiveRef archive(uint32_t root, size_t count) {
    return std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{
        root,{},std::vector<NativeHudTexture>(count),std::vector<uint64_t>(count,1)});
}
static NativeTitleUiFrame makeFrame(unsigned sub,const NativeTitleSpriteSource* sprites,size_t count,size_t glyphs) {
    NativeTitleUiFrame f{};
    f.frameId=42; f.substate=uint8_t(sub); f.sprites=count; f.glyphAttempts=glyphs; f.sentinels=38; f.textSeals=17;
    f.clear={1,640,480,0x3f80000080000000ull};
    f.clearProof={42,1,1,NativeTitleManager,0x28ba40,0x28c004,true,true,f.clear};
    auto frame=std::make_shared<NativeHudSceneFrame>(); frame->frameId=42;
    auto title=archive(NativeTitleRoot,125),font=archive(NativeHudBuiltinFontRootIndex,1);
    for(size_t i=0;i<count+glyphs-38;++i) {
        NativeHudSceneSubmission d{}; d.ordinal=uint32_t(i); d.rect.depth=0xffff; d.contentId=1;
        if(i<count) {d.archive=title;d.sourceFunction=sprites[i].function;d.gameCaller=sprites[i].caller;d.entryIndex=sprites[i].row;}
        else {d.archive=font;d.sourceFunction=0x2a6708;}
        frame->draws.push_back(d);
    }
    f.ordered=frame; return f;
}
static NativeTitleUiFrame withDraws(const NativeTitleUiFrame& f, std::shared_ptr<NativeHudSceneFrame> draws) {
    auto copy=f; copy.ordered=draws; return copy;
}
static void exerciseTransitionSampling() {
    std::vector<uint8_t> bytes(64);
    constexpr uint64_t tex0=(uint64_t(20)<<20)|(uint64_t(2)<<26)|(uint64_t(2)<<30)|(uint64_t(1)<<34);
    for(unsigned i=0;i<8;++i) bytes[0x38+i]=uint8_t(tex0>>(8*i));
    std::vector<NativeHudTexture> textures(53);
    textures[52].width=4; textures[52].height=4; textures[52].bitsPerTexel=4;
    NativeHudSceneSubmission d{};
    d.archive=std::make_shared<const NativeHudSceneArchive>(NativeHudSceneArchive{
        NativeTitleRoot,std::move(bytes),std::move(textures),std::vector<uint64_t>(53,1)});
    d.sourceFunction=0x2a931c; d.gameCaller=0x2e1c14; d.entryIndex=52; d.contentId=1;
    d.rect.depth=0xffff; d.rect.source={0,0,4,4};
    NativeHudTitleSampling spec{};
    CHECK(nativeHudTitleSamplingSpec(d,spec)); CHECK(spec.maskX==3 && spec.maskY==3);
    d.gameCaller=0x2e1ba4; CHECK(!nativeHudTitleSamplingSpec(d,spec));
    d.gameCaller=0x2e1c14; d.rect.source[2]=5; CHECK(!nativeHudTitleSamplingSpec(d,spec));
    d.rect.source[2]=4; d.contentId=2; CHECK(!nativeHudTitleSamplingSpec(d,spec));
}
int main() {
    exerciseTransitionSampling();
    for(unsigned sub=0;sub<=2;++sub) exerciseOrder(sub,NativeTitleSprites6,6,291);
    for(unsigned sub=3;sub<=4;++sub) exerciseOrder(sub,NativeTitleSpritesTransition,8,291);
    for(unsigned sub=5;sub<=6;++sub) exerciseOrder(sub,NativeTitleSprites8,8,295);
    for(uint32_t row=52;row<=59;++row){exerciseOrder(6,NativeTitleSpritesTransition,8,291,0,row);exerciseOrder(6,NativeTitleSprites8,8,295,1,row);exerciseOrder(6,NativeTitleSpritesMode2,8,290,2,row);}
    auto loadTransition=makeFrame(6,NativeTitleSpritesTransition,8,291);
    loadTransition.pressMode=0;loadTransition.pressRow=52;CHECK(coherentNativeTitleUiFrame(loadTransition));
    auto wrongLoad=loadTransition;wrongLoad.pressMode=1;CHECK(!coherentNativeTitleUiFrame(wrongLoad));
    wrongLoad=loadTransition;wrongLoad.glyphAttempts=295;CHECK(!coherentNativeTitleUiFrame(wrongLoad));
    auto ltDraws=std::make_shared<NativeHudSceneFrame>(*loadTransition.ordered);ltDraws->draws[3].entryIndex=120;
    CHECK(!coherentNativeTitleUiFrame(withDraws(loadTransition,ltDraws)));
    auto third=makeFrame(6,NativeTitleSpritesMode2,8,290);third.pressMode=2;third.pressRow=52;
    CHECK(coherentNativeTitleUiFrame(third));
    auto wrongThird=third;wrongThird.pressMode=1;CHECK(!coherentNativeTitleUiFrame(wrongThird));
    wrongThird=third;wrongThird.pressRow=UINT32_MAX;CHECK(!coherentNativeTitleUiFrame(wrongThird));
    wrongThird=third;wrongThird.glyphAttempts=295;CHECK(!coherentNativeTitleUiFrame(wrongThird));
    auto thirdDraws=std::make_shared<NativeHudSceneFrame>(*third.ordered);thirdDraws->draws[3].entryIndex=120;
    CHECK(!coherentNativeTitleUiFrame(withDraws(third,thirdDraws)));
    // Mode2 sentinel total is observed from the original captured glyphs, not presumed from another localized string.
    thirdDraws=std::make_shared<NativeHudSceneFrame>(*third.ordered);thirdDraws->draws.pop_back();
    auto observedThird=withDraws(third,thirdDraws);++observedThird.sentinels;CHECK(coherentNativeTitleUiFrame(observedThird));
    auto press=makeFrame(2,NativeTitleSprites6,6,291);
    auto transition=makeFrame(3,NativeTitleSpritesTransition,8,291);
    auto load=makeFrame(6,NativeTitleSprites8,8,295);
    CHECK(coherentNativeTitleUiFrame(press));
    CHECK(coherentNativeTitleUiFrame(transition));
    CHECK(coherentNativeTitleUiFrame(load));
    auto wrong=transition;wrong.substate=5;CHECK(!coherentNativeTitleUiFrame(wrong));
    wrong=load;wrong.substate=3;CHECK(!coherentNativeTitleUiFrame(wrong));
    wrong=press;wrong.substate=6;CHECK(!coherentNativeTitleUiFrame(wrong));
    wrong=transition;wrong.substate=10;CHECK(!coherentNativeTitleUiFrame(wrong));
    wrong=load;wrong.substate=2;CHECK(!coherentNativeTitleUiFrame(wrong));
    wrong=press;wrong.clearProof.sourceCycleMatched=false;CHECK(!coherentNativeTitleUiFrame(wrong));
    wrong=load;wrong.glyphAttempts=291;CHECK(!coherentNativeTitleUiFrame(wrong));
    auto draws=std::make_shared<NativeHudSceneFrame>(*transition.ordered);
    draws->draws[2].gameCaller=NativeTitleSprites8[2].caller;
    CHECK(!coherentNativeTitleUiFrame(withDraws(transition,draws)));
    draws=std::make_shared<NativeHudSceneFrame>(*transition.ordered);
    draws->draws[3].entryIndex=120;
    CHECK(!coherentNativeTitleUiFrame(withDraws(transition,draws)));
    NativeTitleOrder swapped;swapped.selectSubstate(3);
    CHECK(swapped.sprite(NativeTitleSpritesTransition[0]));
    CHECK(swapped.sprite(NativeTitleSpritesTransition[1]));
    CHECK(!swapped.sprite(NativeTitleSprites8[2]));
    NativeTitleOrder bad;CHECK(!bad.seal(textProducer,textPc,textAddr));CHECK(!bad.complete());
    bad.reset();CHECK(!bad.glyph(0x2a6c7c,false));
    bad.reset();for(auto s:NativeTitleSprites6) CHECK(bad.sprite(s));
    CHECK(bad.seal(spriteProducer,spritePc,spriteAddr));CHECK(!bad.seal(footProducer,footPc,footAddr));
    bad.reset();for(auto s:NativeTitleSprites6) CHECK(bad.sprite(s));
    CHECK(!bad.seal(spriteProducer,spritePc,spriteAddr+4));
    bad.reset();for(auto s:NativeTitleSprites6) CHECK(bad.sprite(s));
    CHECK(bad.seal(spriteProducer,spritePc,spriteAddr));CHECK(!bad.glyph(0x2a6c80,false));
    return 0;
}
