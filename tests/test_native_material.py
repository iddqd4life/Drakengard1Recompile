from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
HEADER = ROOT / "native" / "runner" / "native_material.h"


HARNESS = r"""
#include "native_material.h"
#include <cassert>
#include <cstdint>
#include <vector>

using namespace drakengard;

void put16(std::vector<uint8_t>& b, size_t o, uint16_t v) {
    b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8);
}
void put32(std::vector<uint8_t>& b, size_t o, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) b[o + i] = uint8_t(v >> (8 * i));
}
void put64(std::vector<uint8_t>& b, size_t o, uint64_t v) {
    for (unsigned i = 0; i < 8; ++i) b[o + i] = uint8_t(v >> (8 * i));
}

int main() {
    constexpr uint32_t offsets[] = {0,0x10640,0x20c80,0x232c0,0x25900,0x29f40,0x2e580};
    constexpr uint32_t spans[]   = {0x10640,0x10640,0x2640,0x2640,0x4640,0x4640,0x1640};
    constexpr uint16_t widths[]  = {256,256,128,128,128,128,64};
    constexpr uint16_t heights[] = {256,256,64,64,128,128,64};
    std::vector<uint8_t> bytes(0xc0 + offsets[6] + spans[6]);
    for (unsigned i = 0; i < 7; ++i) {
        const size_t table = 0x40 + i * 16;
        put32(bytes, table + 4, offsets[i]);
        put32(bytes, table + 8, spans[i]);
        put32(bytes, table + 12, 0x007a696d);
        const size_t zim = 0xc0 + offsets[i];
        put32(bytes, zim, 0x4d495a77);
        put16(bytes, zim + 0x2c, widths[i]);
        put16(bytes, zim + 0x2e, heights[i]);
        const uint32_t texels = uint32_t(widths[i]) * heights[i];
        put32(bytes, zim + 0x34, texels);
        const uint32_t palettePacket = 0x180 + texels;
        put32(bytes, zim + 0x48, palettePacket);
        put32(bytes, zim + 0x4c, 0x400);
        put64(bytes, zim + 0x38, (uint64_t(0x20000006) << 32) | 0x21310000);
        put32(bytes, zim + 0x140, 0x60000000 | (texels / 16 + 1));
        put64(bytes, zim + 0x150, 0x0800000000008000ull | (texels / 16));
        put32(bytes, zim + palettePacket + 0x80, 0x60000041);
        put64(bytes, zim + palettePacket + 0x90, 0x0800000000008040ull);
    }

    NativeMaterialTable table{};
    assert(parseNativeMaterial(bytes, table));
    assert(table[2].entryOffset == 0x20c80 && table[2].width == 128 && table[2].height == 64);
    assert(table[2].texelOffset == 0x20d40 + 0x160 && table[2].texelSize == 0x2000);
    assert(table[2].paletteOffset == 0x20d40 + 0x2220 && table[2].paletteSize == 0x400);
    assert(table[2].csm1);
    assert(table[6].width == 64 && table[6].height == 64);

    auto invalid = bytes;
    put32(invalid, 0x40 + 2 * 16 + 4, 0xfffffff0);
    assert(!parseNativeMaterial(invalid, table));
    invalid = bytes;
    put32(invalid, 0xc0 + 0x20c80 + 0x4c, 0x200);
    assert(!parseNativeMaterial(invalid, table));
    invalid = bytes;
    put32(invalid, 0xc0 + 0x20c80 + 0x140, 0x60000040);
    assert(!parseNativeMaterial(invalid, table));
    invalid = bytes;
    put64(invalid, 0xc0 + 0x20c80 + 0x150, 0x0800000000008201ull);
    assert(!parseNativeMaterial(invalid, table));
    invalid = bytes;
    put32(invalid, 0xc0 + 0x20c80 + 0x34, 0x2001);
    assert(!parseNativeMaterial(invalid, table));
    invalid = bytes;
    put64(invalid, 0xc0 + 0x20c80 + 0x38, (uint64_t(0x20800005) << 32) | 0x9d308000);
    assert(!parseNativeMaterial(invalid, table));
    assert(nativeMaterialGlsl.find("sampleNativeMaterial") != std::string_view::npos);
    assert(nativeMaterialGlsl.find("nativeMaterialByte(texelByteOffset + linearTexel)") != std::string_view::npos);
    assert(nativeMaterialGlsl.find("index * 4u") != std::string_view::npos);
    assert(nativeMaterialGlsl.find("index & 0x08u") != std::string_view::npos);
    assert(nativeMaterialGlsl.find("index & 0x10u") != std::string_view::npos);
}
"""


class NativeMaterialTests(unittest.TestCase):
    def test_synthetic_table_and_glsl_interface(self):
        configured = os.environ.get("DRAKENGARD_TEST_CXX")
        compiler = configured or next(
            (shutil.which(name) for name in ("clang++", "g++", "c++") if shutil.which(name)),
            None,
        )
        if not compiler:
            self.skipTest("C++ compiler unavailable")
        with tempfile.TemporaryDirectory() as tmp:
            source = Path(tmp) / "native_material.cpp"
            executable = Path(tmp) / ("native_material.exe" if os.name == "nt" else "native_material")
            source.write_text(HARNESS, encoding="utf-8")
            subprocess.run(
                [compiler, "-std=c++20", "-I", str(HEADER.parent), str(source), "-o", str(executable)],
                check=True,
                timeout=30,
            )
            env = os.environ.copy()
            env["PATH"] = str(Path(compiler).resolve().parent) + os.pathsep + env.get("PATH", "")
            subprocess.run([str(executable)], check=True, env=env, timeout=10)


if __name__ == "__main__":
    unittest.main()
