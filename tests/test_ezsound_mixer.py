"""Compile and exercise the standalone EzSound stereo voice mixer."""
import ctypes
import os
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]


class EzSoundMixerTests(unittest.TestCase):
    def test_voice_positions_pan_stop_and_saturation(self):
        compiler = next((p for name in ("clang++", "g++", "c++")
                         if (p := shutil.which(name))), None)
        if not compiler:
            self.skipTest("C++ compiler unavailable")
        header = (ROOT / "native/runner/ezsound_mixer.h").as_posix()
        source = f'#include "{header}"\n' + r"""
#include <cassert>
static int16_t expected(const int16_t* samples, size_t count, size_t position, unsigned fraction) {
    static const auto table = spuGaussianTable();
    const size_t last = count - 1;
    const size_t next = position < last ? position + 1 : last;
    const size_t after = last - position >= 2 ? position + 2 : last;
    const int16_t taps[]{samples[position ? position - 1 : 0], samples[position],
                         samples[next], samples[after]};
    int64_t value{};
    for (unsigned i = 0; i < 4; ++i)
        value += (int64_t(table[(fraction & 0xff0) >> 4][i]) * taps[i]) >> 15;
    return int16_t(value < -32768 ? -32768 : value > 32767 ? 32767 : value);
}
int main() {
    using drakengard::EzSoundMixer;
    EzSoundMixer mixer;
    const int16_t a[]{12000, 24000};
    const int16_t b[]{8000, -8000, 4000};
    assert(mixer.start(0, a, 32768, 0));
    assert(mixer.start(1, b, 0, 16384));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{
        expected(a, 2, 0, 0), int16_t(expected(b, 3, 0, 0) * 16384 >> 15)}));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{
        expected(a, 2, 1, 0), int16_t(expected(b, 3, 1, 0) * 16384 >> 15)}));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{
        0, int16_t(expected(b, 3, 2, 0) * 16384 >> 15)}));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{0, 0}));
    assert(mixer.start(0, a, 32768, 32768));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{
        expected(a, 2, 0, 0), expected(a, 2, 0, 0)}));
    const int16_t replacement[]{-16000, -24000};
    assert(mixer.start(0, replacement, 32768, 32768));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{
        expected(replacement, 2, 0, 0), expected(replacement, 2, 0, 0)}));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{
        expected(replacement, 2, 1, 0), expected(replacement, 2, 1, 0)}));
    assert(mixer.start(0, a, 32768, 32768));
    mixer.stop(0);
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{0, 0}));
    const int16_t loud[]{32767};
    assert(mixer.start(2, loud, 32768, 32768));
    assert(mixer.start(3, loud, 32768, 32768));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{32767, 32767}));
    const int16_t quiet[]{-32768};
    assert(mixer.start(4, quiet, 32768, 32768));
    assert(mixer.start(5, quiet, 32768, 32768));
    assert((mixer.mixFrame() == EzSoundMixer::Stereo{-32768, -32768}));
    assert(!mixer.start(EzSoundMixer::VoiceCount, loud, 32768, 32768));
    assert(!mixer.start(0, {}, 32768, 32768));

    EzSoundMixer pitched;
    const int16_t ramp[]{0, 8000, 16000, 24000, 30000};
    const int16_t even[]{-1000, -2000, -3000, -4000, -5000};
    assert(pitched.start(0, ramp, 32768, 0, 0x800));
    assert(pitched.start(1, even, 0, 32768, 0x2000));
    assert((pitched.mixFrame() == EzSoundMixer::Stereo{
        expected(ramp, 5, 0, 0), expected(even, 5, 0, 0)}));
    assert((pitched.mixFrame() == EzSoundMixer::Stereo{
        expected(ramp, 5, 0, 0x800), expected(even, 5, 2, 0)}));
    assert((pitched.mixFrame() == EzSoundMixer::Stereo{
        expected(ramp, 5, 1, 0), expected(even, 5, 4, 0)}));
    assert((pitched.mixFrame() == EzSoundMixer::Stereo{
        expected(ramp, 5, 1, 0x800), 0}));

    EzSoundMixer defaultPitch;
    const int16_t oneStep[]{-1200, -3400, -5600};
    assert(defaultPitch.start(0, oneStep, 32768, 32768));
    assert((defaultPitch.mixFrame() == EzSoundMixer::Stereo{
        expected(oneStep, 3, 0, 0), expected(oneStep, 3, 0, 0)}));
    assert((defaultPitch.mixFrame() == EzSoundMixer::Stereo{
        expected(oneStep, 3, 1, 0), expected(oneStep, 3, 1, 0)}));

    EzSoundMixer end;
    const int16_t shortPcm[]{1000, 3000};
    assert(end.start(0, shortPcm, 32768, 32768, 0x800));
    assert((end.mixFrame() == EzSoundMixer::Stereo{
        expected(shortPcm, 2, 0, 0), expected(shortPcm, 2, 0, 0)}));
    assert((end.mixFrame() == EzSoundMixer::Stereo{
        expected(shortPcm, 2, 0, 0x800), expected(shortPcm, 2, 0, 0x800)}));
    assert((end.mixFrame() == EzSoundMixer::Stereo{
        expected(shortPcm, 2, 1, 0), expected(shortPcm, 2, 1, 0)}));
    assert((end.mixFrame() == EzSoundMixer::Stereo{
        expected(shortPcm, 2, 1, 0x800), expected(shortPcm, 2, 1, 0x800)}));
    assert((end.mixFrame() == EzSoundMixer::Stereo{0, 0}));
    assert(end.start(0, shortPcm, 32768, 32768, 0x3fff));
    assert((end.mixFrame() == EzSoundMixer::Stereo{
        expected(shortPcm, 2, 0, 0), expected(shortPcm, 2, 0, 0)}));
    assert((end.mixFrame() == EzSoundMixer::Stereo{0, 0}));
    assert(end.start(0, shortPcm, 32768, 32768));
    end.mixFrame();
    end.stop(0);
    assert((end.mixFrame() == EzSoundMixer::Stereo{0, 0}));
}
"""
        with tempfile.TemporaryDirectory() as directory:
            if os.name == "nt":
                ctypes.windll.kernel32.SetErrorMode(0x8003)
            cpp = pathlib.Path(directory) / "ezsound_mixer_test.cpp"
            exe = pathlib.Path(directory) / "ezsound_mixer_test.exe"
            cpp.write_text(source, encoding="utf-8")
            built = subprocess.run(
                [compiler, "-std=c++20", "-D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH",
                 str(cpp), "-o", str(exe)], capture_output=True, text=True, timeout=30)
            if built.returncode:
                raise AssertionError(built.stdout + built.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=10)
            if ran.returncode:
                raise AssertionError(ran.stdout + ran.stderr)


if __name__ == "__main__":
    unittest.main()
