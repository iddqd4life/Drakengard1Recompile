"""Synthetic live-capture and FPK ownership checks for the native model feed."""
import ctypes
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class NativeModelFeedTests(unittest.TestCase):
    def test_snapshot_and_private_material_relocations(self):
        compiler = next((p for name in ("clang++", "g++", "c++")
                         if (p := shutil.which(name))), None)
        if not compiler:
            self.skipTest("C++ compiler unavailable")
        header = (ROOT / "native/runner/native_model_feed.h").as_posix()
        source = f'#include "{header}"\n' + r"""
#include <cassert>
#include <cstring>
static void put32(std::vector<uint8_t>& b, size_t p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) b[p + i] = uint8_t(v >> (8 * i));
}
static void makePart(std::vector<uint8_t>& b, size_t p) {
    put32(b, p, drakengard::NativeMesh::Magic);
    put32(b, p + 0x38, 0x4c); put32(b, p + 0x40, 0x80);
    put32(b, p + 0x44, 0xf0); put32(b, p + 0x48, 0x100);
    put32(b, p + 0x4c, 1);
    b[p + 0x54] = 3; b[p + 0x58] = 2;
    b[p + 0x6c] = 2; b[p + 0x72] = 1; b[p + 0x76] = 1;
    put32(b, p + 0x80, 1); put32(b, p + 0x90, 3); put32(b, p + 0xf0, 3);
}
int main() {
    std::vector<uint8_t> ram(0x2000000);
    constexpr uint32_t sp = 0x100000, resource = 0x420000, skeleton = 0x430000;
    constexpr uint32_t fpk = 0x500000, mesh = 0x600000, poses = 0x610000;
    for (int i = 0; i < 64; ++i) {
        ram[0x4f6ec0 + i] = uint8_t(0x80 + i);
        ram[resource + i] = uint8_t(0x20 + i);
        ram[resource + 0x100 + i] = uint8_t(i + 1);
        ram[resource + 0x140 + i] = uint8_t(0x40 + i);
    }
    put32(ram, 0x40e234, resource);
    put32(ram, sp + 0x1f8, 0x19de5c); put32(ram, sp + 0x1b8, 0x3b1000);
    put32(ram, 0x3b1000, 0x3b0620); put32(ram, 0x3b1004, 1);
    put32(ram, 0x3b100c, 0x3b0700);
    put32(ram, resource + 0xc8, skeleton); put32(ram, skeleton + 0x24, 1);
    put32(ram, sp + 0x190, poses); put32(ram, resource + 0xa8, fpk);
    put32(ram, sp + 0x14, mesh);
    for (int i = 0; i < 16; ++i) ram[poses + i] = uint8_t(i + 1);
    makePart(ram, mesh);

    put32(ram, fpk, 0x006b7066); put32(ram, fpk + 8, 7);
    put32(ram, fpk + 0x14, 0x80); put32(ram, fpk + 0x28, 0x100);
    put32(ram, fpk + 0x2c, 0x2fbc0);
    std::memcpy(ram.data() + fpk + 0x40, "alltx.bin", 9);
    for (uint32_t i = 0; i < 7; ++i) {
        const uint32_t at = fpk + 0x80 + i * 16;
        const uint32_t relative[]{0, 0x10640, 0x20c80, 0x232c0,
                                  0x25900, 0x29f40, 0x2e580};
        const uint32_t size[]{0x10640, 0x10640, 0x2640, 0x2640,
                              0x4640, 0x4640, 0x1640};
        put32(ram, at, 0);
        put32(ram, at + 4, relative[i]);
        put32(ram, at + 8, size[i]);
    }
    std::array<uint8_t, 64> expectedScale{};
    std::copy_n(ram.begin() + resource, expectedScale.size(), expectedScale.begin());

    drakengard::NativeModelFeed feed;
    for (uint32_t part = 0; part < 3; ++part) {
        drakengard::NativeModelFeedState state{0x29e214, sp, resource, part * 16, 5};
        assert(feed.capture(ram, state));
    }
    const auto snapshot = feed.latest();
    assert(snapshot && snapshot->generation == 1 && snapshot->boneCount == 1);
    assert(snapshot->boneMatrices.size() == 64 && snapshot->parts[0]->size() == 0x100);
    assert(snapshot->materials && snapshot->materials->size() == 0x2fcc0);
    assert((*snapshot->materials)[0x80 + 6 * 16] == 0);
    for (int i = 0; i < 64; ++i) {
        assert(snapshot->camera[i] == uint8_t(0x80 + i));
        assert(snapshot->scale[i] == expectedScale[i]);
        assert(snapshot->light[i] == uint8_t(i + 1));
        assert(snapshot->color[i] == uint8_t(0x40 + i));
    }

    // Reject a partially captured model when camera generation changes.
    assert(feed.capture(ram, {0x29e214, sp, resource, 0, 5}));
    ram[0x4f6ec0] ^= 1;
    assert(!feed.capture(ram, {0x29e214, sp, resource, 16, 5}));
    assert(!feed.capture(ram, {0x29e214, sp, resource, 32, 5}));
    assert(feed.latest() == snapshot);

    // Reused guest addresses do not imply immutable texture contents.
    constexpr size_t materialByte = 0x100 + 0x200;
    ram[fpk + materialByte] ^= 1;
    for (uint32_t part = 0; part < 3; ++part)
        assert(feed.capture(ram, {0x29e214, sp, resource, part * 16, 5}));
    auto next = feed.latest();
    assert(next && next->generation == 2 && next->camera[0] == uint8_t(0x81));
    assert(next->materials != snapshot->materials);
    assert((*next->materials)[materialByte] == 1 && (*snapshot->materials)[materialByte] == 0);

    // Unchanged resources retain identity across another coherent pose.
    for (uint32_t part = 0; part < 3; ++part)
        assert(feed.capture(ram, {0x29e214, sp, resource, part * 16, 5}));
    assert(feed.latest()->generation == 3 && feed.latest()->materials == next->materials);
    assert(feed.latest()->ordinaryLighting);
    put32(ram, resource + 0x190, 1);
    put32(ram, mesh + 8, 0x200);
    for (uint32_t part = 0; part < 3; ++part)
        assert(feed.capture(ram, {0x29e214, sp, resource, part * 16, 5}));
    assert(feed.latest()->generation == 4 && !feed.latest()->ordinaryLighting);
}
"""
        with tempfile.TemporaryDirectory() as directory:
            if os.name == "nt":
                ctypes.windll.kernel32.SetErrorMode(0x8003)
            cpp = pathlib.Path(directory) / "native_model_feed_test.cpp"
            exe = pathlib.Path(directory) / "native_model_feed_test.exe"
            cpp.write_text(source, encoding="utf-8")
            built = subprocess.run(
                [compiler, "-std=c++20", "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                 str(cpp), "-o", str(exe)], capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
