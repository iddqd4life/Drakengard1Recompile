import ctypes
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[1]


class CdvdStreamTests(unittest.TestCase):
    def test_stream_state_reads_and_bounds_cpp(self):
        compiler = os.environ.get("CXX") or shutil.which("clang++") or shutil.which("g++")
        bundled = pathlib.Path(r"C:\Dod1\toolchain\llvm-mingw\bin\clang++.exe")
        if bundled.is_file():
            compiler = str(bundled)
        self.assertIsNotNone(compiler, "clang++ or g++ is required for the CDVD stream test")
        code = r'''
#include "cdvd_rpc.h"
#include "sif_stack_return_candidates.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>
using namespace drakengard;

IsoMedia::IsoMedia(const std::filesystem::path&) { m_sectors = 2169840; }
bool IsoMedia::readSectors(uint32_t lsn, uint32_t count, std::span<uint8_t> out) {
    if (uint64_t(lsn) + count > m_sectors || out.size() != size_t(count) * 2048) return false;
    for (uint32_t sector = 0; sector < count; ++sector) {
        auto* data = out.data() + size_t(sector) * 2048;
        std::fill_n(data, 2048, uint8_t(0));
        const uint32_t value = lsn + sector;
        for (unsigned byte = 0; byte < 4; ++byte) data[byte] = uint8_t(value >> (byte * 8));
    }
    return true;
}
std::optional<IsoFile> IsoMedia::find(const std::string&) const { return std::nullopt; }

struct Host final : CdvdHost {
    std::vector<uint8_t> ram = std::vector<uint8_t>(2 * 1024 * 1024);
    bool validEe(uint32_t address, size_t bytes) override {
        return uint64_t(address) + bytes <= ram.size();
    }
    void writeEe(uint32_t address, const void* data, size_t bytes) override {
        std::memcpy(ram.data() + address, data, bytes);
    }
};

static void put(std::span<uint8_t> bytes, size_t word, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes[word * 4 + i] = uint8_t(value >> (i * 8));
}
static uint32_t get(std::span<const uint8_t> bytes) {
    return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 |
           uint32_t(bytes[2]) << 16 | uint32_t(bytes[3]) << 24;
}
static uint32_t eeWord(const Host& host, uint32_t address) {
    return get(std::span<const uint8_t>(host.ram).subspan(address, 4));
}
static uint32_t stream(CdvdRpc& rpc, Host& host, uint32_t command,
                       uint32_t arg0 = 0, uint32_t arg1 = 0, uint32_t buffer = 0,
                       uint32_t mode = 0) {
    std::array<uint8_t, 20> args{};
    std::array<uint8_t, 4> reply{};
    put(args, 0, arg0); put(args, 1, arg1); put(args, 2, buffer);
    put(args, 3, command); put(args, 4, mode);
    assert(rpc.call(0x80000595u, 9, args, reply, host));
    return get(reply);
}
static void cdInit(CdvdRpc& rpc, Host& host) {
    std::array<uint8_t, 4> args{};
    std::array<uint8_t, 4> reply{};
    assert(rpc.call(0x80000592u, 0, args, reply, host));
    assert(get(reply) == 1);
}

int main() {
    std::array<uint8_t, 1024> traceRam{};
    const auto writeWord = [&traceRam](uint32_t address, uint32_t value) {
        for (unsigned byte = 0; byte < 4; ++byte)
            traceRam[address + byte] = uint8_t(value >> (byte * 8));
    };
    const std::array<EeCodeRange, 1> codeRanges{{{0x100, 0x200}}};
    std::array<EeStackReturnCandidate, 12> candidates{};
    writeWord(0x118, 0x0c000000); // JAL at return PC - 8
    writeWord(0x128, 0x0320f809); // JALR at return PC - 8
    writeWord(0x138, 0x24020001); // Not JAL/JALR
    writeWord(0x178, 0x24020001); // Not JAL/JALR
    writeWord(0x148, 0x0320f009); // JALR without the $ra link register
    writeWord(0x300, 0x120);
    writeWord(0x304, 0x130);
    writeWord(0x308, 0x140); // Return PC - 8 is not a call
    writeWord(0x30c, 0x180); // Return PC - 8 is not a call
    writeWord(0x310, 0x181); // Misaligned return PC
    writeWord(0x314, 0x150); // Return PC - 8 is not a $ra-linking call
    const size_t candidateCount =
        findEeStackReturnCandidates(traceRam, 0x300, codeRanges, candidates);
    assert(candidateCount == 2);
    assert(candidates[0].stackOffset == 0 && candidates[0].returnPc == 0x120);
    assert(candidates[1].stackOffset == 4 && candidates[1].returnPc == 0x130);
    assert(findEeStackReturnCandidates(traceRam, 0x101, codeRanges, candidates) == 0);
    assert(findEeStackReturnCandidates(traceRam, 0xfffffff0, codeRanges, candidates) == 0);
    writeWord(1020, 0x120);
    assert(findEeStackReturnCandidates(traceRam, 1020, codeRanges, candidates) == 1);

    std::vector<uint8_t> fieldRam(0x490000);
    put(fieldRam, 0x345c48 / 4, 0x00a40000);
    put(fieldRam, 0x3465b4 / 4, 9);
    put(fieldRam, 0x48ff00 / 4, 0);
    auto fields = readEeCdvdStopFields(fieldRam.data(), fieldRam.size());
    assert(fields.callerField38Valid && fields.callerField38 == 0x00a40000);
    assert(fields.callerStateValid && fields.callerState == 9);
    assert(fields.streamStateValid && fields.streamState == 0);
    auto shortStateRam = readEeCdvdStopFields(fieldRam.data(), 0x3465b4);
    assert(shortStateRam.callerField38Valid && !shortStateRam.callerStateValid);
    assert(!readEeCdvdStopFields(fieldRam.data(), 0x48ff00).streamStateValid);
    const auto nullFields = readEeCdvdStopFields(nullptr, fieldRam.size());
    assert(!nullFields.callerField38Valid && !nullFields.callerStateValid &&
           !nullFields.streamStateValid);
    std::array<uint8_t, 20> statArgs{};
    put(statArgs, 3, 6);
    assert(isEeCdvdStreamStatRequest(0x80000595u, 9, statArgs));
    assert(!isEeCdvdStreamStatRequest(0x80000595u, 9, std::span<const uint8_t>(statArgs).first(16)));
    put(statArgs, 3, 3);
    assert(!isEeCdvdStreamStatRequest(0x80000595u, 9, statArgs));

    std::array<uint8_t, 20> stopArgs{};
    put(stopArgs, 3, 3);
    assert(isCdvdStreamStopRequest(0x80000595u, 9, stopArgs));
    assert(!isCdvdStreamStopRequest(0x80000595u, 9, std::span<const uint8_t>(stopArgs).first(16)));
    put(stopArgs, 3, 1);
    assert(!isCdvdStreamStopRequest(0x80000595u, 9, stopArgs));

    IsoMedia media("fake");
    CdvdRpc rpc(media);
    Host host;
    cdInit(rpc, host);
    assert(stream(rpc, host, 6) == 0); // STAT before INIT
    assert(stream(rpc, host, 5, 80, 5, 0x120600) == 1);
    assert(stream(rpc, host, 6) == 0); // INIT has no data until START

    assert(stream(rpc, host, 1, 100) == 1);
    assert(stream(rpc, host, 6) == 80); // 80 total sectors in five 16-sector banks
    assert(stream(rpc, host, 7) == 1);
    assert(stream(rpc, host, 6) == 0);
    assert(stream(rpc, host, 2, 0, 1, 0x1000) == 0); // paused read
    assert(stream(rpc, host, 8) == 1);
    assert(stream(rpc, host, 6) == 80);

    assert(stream(rpc, host, 2, 0, 2, 0x1000, 0x1234) == 2);
    assert(host.ram[0x1000] == 100 && host.ram[0x1000 + 2048] == 101);
    assert(stream(rpc, host, 6) == 80); // synchronous producer refills consumed sectors

    assert(stream(rpc, host, 4, 400) == 1); // SEEK is an absolute LSN and starts the stream
    assert(stream(rpc, host, 2, 0, 1, 0x1000) == 1);
    assert(eeWord(host, 0x1000) == 400);
    assert(stream(rpc, host, 9, 700) == 1); // SEEKF is also an absolute LSN
    assert(stream(rpc, host, 2, 0, 1, 0x1000) == 1);
    assert(eeWord(host, 0x1000) == 700);
    assert(stream(rpc, host, 4, 2169840) == 0); // invalid seek leaves current position intact
    assert(stream(rpc, host, 2, 0, 1, 0x1000) == 1);
    assert(eeWord(host, 0x1000) == 701);

    assert(stream(rpc, host, 3) == 1);
    assert(stream(rpc, host, 6) == 0);
    assert(stream(rpc, host, 2, 0, 1, 0x1000) == 0);
    assert(stream(rpc, host, 1, 2169835) == 1);
    assert(stream(rpc, host, 6) == 5); // never report sectors beyond media EOF
    const uint32_t partial = stream(rpc, host, 2, 0, 10, 0x1000);
    assert((partial & 0xffffu) == 5 && (partial >> 16) == 0x20);
    assert(eeWord(host, 0x1000) == 2169835 && eeWord(host, 0x1000 + 4 * 2048) == 2169839);
    assert(stream(rpc, host, 6) == 0);

    assert(stream(rpc, host, 1, 10) == 1);
    bool rejected = false;
    try { (void)stream(rpc, host, 2, 0, 1, 0); }
    catch (const std::runtime_error&) { rejected = true; }
    assert(rejected); // active reads still reject invalid EE targets

    assert(stream(rpc, host, 3) == 1);
    assert(stream(rpc, host, 1, 2989) == 1); // logged intro-movie LSN
    assert(stream(rpc, host, 2, 0, 8, 0x1000) == 8);
    assert(eeWord(host, 0x1000) == 2989 && eeWord(host, 0x1000 + 7 * 2048) == 2996);
    assert(stream(rpc, host, 1, 100288) == 1); // logged next-movie LSN
    assert(stream(rpc, host, 2, 0, 1, 0x1000) == 1);
    assert(eeWord(host, 0x1000) == 100288);

    assert(stream(rpc, host, 3) == 1);
    assert(stream(rpc, host, 5, 10, 3, 0x120600) == 1);
    assert(stream(rpc, host, 1, 20) == 1);
    assert(stream(rpc, host, 6) == 9); // cdvdstm rounds each bank down to whole sectors
}
'''
        with tempfile.TemporaryDirectory(prefix="cdvd-stream-") as temp:
            if os.name == "nt":
                ctypes.windll.kernel32.SetErrorMode(0x8003)
            src = pathlib.Path(temp) / "cdvd_stream_test.cpp"
            exe = pathlib.Path(temp) / "cdvd_stream_test.exe"
            src.write_text(code, encoding="utf-8")
            built = subprocess.run(
                [compiler, "-std=c++20", "-O1", "-Wall", "-Wextra",
                 "-I", str(ROOT / "native/runner"), str(src),
                 str(ROOT / "native/runner/cdvd_rpc.cpp"), "-o", str(exe)],
                capture_output=True, text=True, timeout=45,
                creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            run_env = os.environ.copy()
            run_env["PATH"] = str(pathlib.Path(compiler).parent) + os.pathsep + run_env.get("PATH", "")
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=45,
                                 env=run_env,
                                 creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)
            self.assertIn("mode=0x1234", ran.stderr)
            self.assertIn("lsn=0x64 next=0x66", ran.stderr)


if __name__ == "__main__":
    unittest.main()
