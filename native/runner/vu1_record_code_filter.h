#pragma once
#include "vu_producer_profile.h"
#include <cstdint>
namespace drakengard {
// Diagnostic selector only. V1VD retains complete original code bytes; the FNV
// fingerprint selects which runs to record, never authorizes VU substitution.
class Vu1RecordCodeFilter {
public:
    bool configure(const char* text) noexcept {
        if(!text)return false;
        if(text[0]=='0'&&(text[1]=='x'||text[1]=='X'))text+=2;
        uint64_t value=0;unsigned count=0;
        for(;*text;++text){unsigned digit;char c=*text;
            if(c>='0'&&c<='9')digit=unsigned(c-'0');
            else if(c>='a'&&c<='f')digit=unsigned(c-'a'+10);
            else if(c>='A'&&c<='F')digit=unsigned(c-'A'+10);
            else return false;
            if(++count>16)return false;
            value=(value<<4)|digit;
        }
        if(!count)return false;
        target_=value;enabled_=true;cached_=false;return true;
    }
    bool enabled() const noexcept {return enabled_;}
    uint64_t target() const noexcept {return target_;}
    bool accepts(uint64_t generation,const uint8_t* code) noexcept {
        if(!enabled_)return true;
        if(!code)return false;
        if(!cached_||generation!=generation_||code!=code_){
            generation_=generation;code_=code;hash_=vuProducerHash(code,16384);cached_=true;
        }
        return hash_==target_;
    }
private:
    bool enabled_{},cached_{};
    uint64_t target_{},generation_{},hash_{};
    const uint8_t* code_{};
};
}
