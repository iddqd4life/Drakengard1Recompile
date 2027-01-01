"""Synthetic HUD FPK bounds tests; optional local ISO validation uses no game exports."""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
HEADER=ROOT/"native"/"runner"/"native_hud_assets.h"

HARNESS=r"""
#include "native_hud_assets.h"
#include <cassert>
#include <iostream>
#include <iterator>
#include <string_view>
#include <vector>
using namespace drakengard;
void put16(std::vector<uint8_t>& b,size_t p,uint16_t v) {
    b.at(p)=uint8_t(v); b.at(p+1)=uint8_t(v>>8);
}
void put32(std::vector<uint8_t>& b,size_t p,uint32_t v) {
    for(unsigned i=0;i<4;i++) b.at(p+i)=uint8_t(v>>(i*8));
}
void put64(std::vector<uint8_t>& b,size_t p,uint64_t v) {
    put32(b,p,uint32_t(v)); put32(b,p+4,uint32_t(v>>32));
}
void makeZim(std::vector<uint8_t>& b,size_t p,unsigned bits,
             uint16_t width,uint16_t height,uint32_t gap) {
    const uint32_t texels=((uint32_t(width)*height*bits+7)/8+15)&~15u;
    const uint32_t pal=0x160+texels+gap, palBytes=bits==4?64:1024, psm=bits==4?20:19;
    put32(b,p,0x4d495a77); put16(b,p+0x2c,width); put16(b,p+0x2e,height);
    put32(b,p+0x34,texels); put64(b,p+0x38,uint64_t(psm)<<20);
    put32(b,p+0x48,pal); put32(b,p+0x4c,palBytes);
    put64(b,p+0xe0,uint64_t(psm)<<56);
    put32(b,p+0x120,width); put32(b,p+0x124,height);
    put32(b,p+0x140,0x60000000|(texels/16+1));
    put64(b,p+0x150,0x0800000000008000ull|texels/16);
    put32(b,p+pal+0x60,bits==4?8:16);
    put32(b,p+pal+0x64,bits==4?2:16);
    put32(b,p+pal+0x80,0x60000000|(palBytes/16+1));
    put64(b,p+pal+0x90,0x0800000000008000ull|palBytes/16);
}
int main(int argc,char**) {
    std::vector<NativeHudTexture> parsed;
    if(argc>1) {
        // Input is a metadata test only. No image bytes leave the process.
#if defined(_WIN32)
        // The Python caller uses byte-exact stdin; use binary mode on Windows.
        _setmode(_fileno(stdin),_O_BINARY);
#endif
        std::vector<uint8_t> b(std::istreambuf_iterator<char>(std::cin), {});
        if(!parseNativeHudPack(b,parsed)) return 3;
        unsigned p4=0,p8=0;
        for(auto& x:parsed) (x.bitsPerTexel==4?p4:p8)++;
        std::cout << parsed.size() << " sprites, " << p4 << " PSMT4, " << p8 << " PSMT8\n";
        return 0;
    }
    std::vector<uint8_t> b(0x1600);
    put32(b,0,0x006b7066);put32(b,8,2);put32(b,0xc,16);
    put32(b,0x10,0x80);put32(b,0x28,0x100);
    put32(b,0x84,0);put32(b,0x88,0x300);put32(b,0x8c,0x007a696d);
    put32(b,0x94,0x300);put32(b,0x98,0x1200);put32(b,0x9c,0x007a696d);
    makeZim(b,0x100,4,8,5,0x30);
    makeZim(b,0x400,8,17,3,0);
    assert(parseNativeHudPack(b,parsed));
    assert(parsed.size()==2);
    assert(parsed[0].entryOffset==0x100 && parsed[0].texelOffset==0x260 &&
           parsed[0].texelBytes==32 && parsed[0].paletteOffset==0x350 &&
           parsed[0].paletteBytes==64 && parsed[0].width==8 &&
           parsed[0].height==5 && parsed[0].bitsPerTexel==4);
    assert(parsed[1].entryOffset==0x400 && parsed[1].texelBytes==64 &&
           parsed[1].paletteBytes==1024 && parsed[1].bitsPerTexel==8);
    auto invalid=b;
    put32(invalid,0x94,0x200);
    assert(!parseNativeHudPack(invalid,parsed));
    assert(parsed.size()==2);
    invalid=b;put32(invalid,0x100+0x48,0x100);
    assert(!parseNativeHudPack(invalid,parsed));
    invalid=b;put32(invalid,0x400+0x34,63);
    assert(!parseNativeHudPack(invalid,parsed));
    invalid=b;put64(invalid,0x400+0x38,(uint64_t(19)<<20)|(uint64_t(1)<<55));
    assert(!parseNativeHudPack(invalid,parsed));
    invalid=b;put32(invalid,0x10,0xffffffff);
    assert(!parseNativeHudPack(invalid,parsed));
    assert(nativeHudSampleGlsl.find("sampleNativeHudRaw")!=std::string_view::npos);
    assert(nativeHudSampleGlsl.find("index & 16u")!=std::string_view::npos);
}
"""
HARNESS = '#if defined(_WIN32)\n#include <fcntl.h>\n#include <io.h>\n#include <cstdio>\n#endif\n'+HARNESS

def compiler_path():
    return os.environ.get("DRAKENGARD_TEST_CXX") or next(
        (shutil.which(x) for x in ("clang++","g++","c++") if shutil.which(x)),None)

def compile_harness(tmp):
    source=Path(tmp)/"native_hud_assets.cpp"
    executable=Path(tmp)/("native_hud_assets.exe" if os.name=="nt" else "native_hud_assets")
    source.write_text(HARNESS,encoding="utf-8")
    compiler=compiler_path()
    subprocess.run([compiler,"-std=c++20","-I",str(HEADER.parent),str(source),"-o",str(executable)],
                   check=True,timeout=30)
    env=os.environ.copy()
    env["PATH"]=str(Path(compiler).resolve().parent)+os.pathsep+env.get("PATH","")
    return executable,env

class NativeHudTests(unittest.TestCase):
    def test_synthetic_fpk_and_indexed_texture_metadata(self):
        if not compiler_path():
            self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as tmp:
            executable,env=compile_harness(tmp)
            subprocess.run([str(executable)],check=True,env=env,timeout=10)

def verify_local_iso(iso):
    if not compiler_path():
        raise RuntimeError("C++ compiler unavailable")
    # Verified PAL RU revision: IMAGE.BIN sector 1174858. Parse only these
    # read-only, known raw HUD packs; do not emit, save, or distribute assets.
    with iso.open("rb") as f, tempfile.TemporaryDirectory() as tmp:
        base=1174858*2048
        f.seek(base); root=f.read(0x4800)
        if root[:4]!=b"fpk\x00" or struct.unpack_from("<I",root,8)[0]!=1125:
            raise RuntimeError("Unexpected IMAGE.BIN revision")
        exe,env=compile_harness(tmp)
        for i in [1028,1029,1035,1036,1037,1039,1040]:
            _,offset,size,_=struct.unpack_from("<4I",root,0x80+i*16)
            f.seek(base+0x4800+offset)
            raw=f.read(size)
            if len(raw)!=size:
                raise RuntimeError("Short ISO read")
            p=subprocess.run([str(exe),"--stdin"],input=raw,stdout=subprocess.PIPE,
                             check=True,env=env,timeout=10)
            print(f"IMAGE.BIN[{i}]: {p.stdout.decode().strip()}")

if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("--verify-local-iso",type=Path)
    args=parser.parse_args()
    if args.verify_local_iso:
        verify_local_iso(args.verify_local_iso)
    else:
        unittest.main(argv=[__file__])

