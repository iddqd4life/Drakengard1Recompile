"""Synthetic bounds and offset-table checks for the native CSFg mesh parser."""
import ctypes
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class NativeMeshTests(unittest.TestCase):
    def test_strips_and_packed_component_offsets(self):
        compiler = next((p for name in ("clang++", "g++", "c++")
                         if (p := shutil.which(name))), None)
        if not compiler:
            self.skipTest("C++ compiler unavailable")
        header = (ROOT / "native/runner/native_mesh.h").as_posix()
        source = f'#include "{header}"\n' + r"""
#include <cassert>
static void put16(std::vector<uint8_t>& b, size_t p, uint16_t v) {
    b[p] = uint8_t(v); b[p + 1] = uint8_t(v >> 8);
}
static void put32(std::vector<uint8_t>& b, size_t p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) b[p + i] = uint8_t(v >> (8 * i));
}
static std::vector<uint8_t> fixture() {
    std::vector<uint8_t> b(0x300);
    for (size_t base = 0; base < b.size(); base += 0x100) {
        put32(b, base, drakengard::NativeMesh::Magic);
        put32(b, base + 8, uint32_t(base / 0x100 + 1));
        put32(b, base + 0x38, 0x4c); put32(b, base + 0x40, 0x80);
        put32(b, base + 0x44, 0xf0); put32(b, base + 0x48, 0x100);
        put32(b, base + 0x4c, 1);
        put16(b, base + 0x50, 0x1231);
        put16(b, base + 0x54, 3); put16(b, base + 0x58, 2);
        put16(b, base + 0x5c, uint16_t(0x20 + base / 0x100));
        put16(b, base + 0x6c, 0x8002);
        put16(b, base + 0x6e, 0); put16(b, base + 0x70, 0);
        put16(b, base + 0x72, 1); put16(b, base + 0x74, 4);
        put16(b, base + 0x76, 1);
        put16(b, base + 0x78, 2); put16(b, base + 0x7a, 8);
        put32(b, base + 0x80, 1); put32(b, base + 0x90, 3);
        put32(b, base + 0xf0, 3);
    }
    return b;
}
int main() {
    using drakengard::NativeMesh;
    auto b = fixture();
    const uint32_t offsets[]{0, 0x100, 0x200};
    NativeMesh mesh;
    assert(NativeMesh::parse(b, offsets, mesh));
    assert(mesh.parts.size() == 3 && mesh.parts[1].offset == 0x100 &&
           mesh.parts[2].offset == 0x200);
    assert(mesh.parts[0].modelFlags == 1 && mesh.parts[1].modelFlags == 2 && mesh.parts[2].modelFlags == 3);
    const auto& part = mesh.parts[0];
    assert(part.drawGroupsOffset == 0x50 && part.positionsSectionOffset == 0x80);
    assert(part.uvDataOffset == 0xf4 && part.uvCount == 3 && part.vertexCount == 3);
    assert(part.drawGroups.size() == 1 && part.drawGroups[0].vertexCount == 3);
    assert(part.drawGroups[0].material == 0x20 && part.drawGroups[0].flags == 0x1231);
    assert(part.drawGroups[0].strips.size() == 2);
    assert(part.drawGroups[0].strips[0].winding);
    assert(part.drawGroups[0].strips[0].indicesOffset == 0x6e);
    assert(part.drawGroups[0].strips[0].count == 2);
    assert(part.drawGroups[0].strips[1].indicesOffset == 0x78);
    assert(part.drawGroups[0].strips[1].count == 1);
    assert(part.positionBlocks.size() == 1 && part.positionBlocks[0].vertexCount == 3);
    assert(part.positionBlocks[0].boneIdsOffset == 0x94);
    assert(part.positionBlocks[0].positionsOffset == 0xa0);
    assert(part.positionBlocks[0].normalsOffset == 0xc0);
    assert(part.positionBlocks[0].weightsOffset == 0xe0);

    auto bad = fixture();
    put16(bad, 0x78, 3);
    assert(!NativeMesh::parse(bad, offsets, mesh));
    bad = fixture(); put16(bad, 0x7a, 12);
    assert(!NativeMesh::parse(bad, offsets, mesh));
    bad = fixture(); put32(bad, 0x44, 0xfffffff0);
    assert(!NativeMesh::parse(bad, offsets, mesh));
    bad = fixture(); put32(bad, 0x90, 0xffffffff);
    assert(!NativeMesh::parse(bad, offsets, mesh));
    bad = fixture(); put32(bad, 0, 0);
    assert(!NativeMesh::parse(bad, offsets, mesh));
    bad = fixture(); put32(bad, 0x100, 0);
    assert(!NativeMesh::parse(bad, offsets, mesh));
}
"""
        with tempfile.TemporaryDirectory() as directory:
            if os.name == "nt":
                ctypes.windll.kernel32.SetErrorMode(0x8003)
            cpp = pathlib.Path(directory) / "native_mesh_test.cpp"
            exe = pathlib.Path(directory) / "native_mesh_test.exe"
            cpp.write_text(source, encoding="utf-8")
            built = subprocess.run(
                [compiler, "-std=c++20", "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                 str(cpp), "-o", str(exe)], capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
