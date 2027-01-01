from pathlib import Path
import unittest


SOURCE = Path(__file__).resolve().parents[1] / 'native/runner/cmake/graphics.cmake'


class NativeRenderFrontendTests(unittest.TestCase):
    def setUp(self):
        self.source = SOURCE.read_text(encoding='utf-8')
        self.patch = self.source.split('# Native ownership leaves GIF register', 1)[1]

    def test_vertex_construction_and_carry_are_guarded(self):
        self.assertIn('if(NOT native_vertex_count EQUAL 8)', self.patch)
        self.assertIn('if (!drakengard::nativeRenderExclusive()) {', self.patch)
        self.assertIn('native ownership vertex carry', self.patch)
        self.assertIn('native ownership vertex capture', self.patch)

    def test_draw_and_scanout_are_bypassed(self):
        self.assertIn('legacy draw bypass prim=', self.patch)
        self.assertIn('native ownership draw bypass close', self.patch)
        self.assertIn('if (drakengard::nativeRenderExclusive()) return;', self.patch)
        self.assertIn('!drakengard::nativeRenderExclusive() && drakengard::gsProgressiveEnabled()', self.patch)
        self.assertIn('!drakengard::nativeRenderExclusive()) (void)drakengard::fillGsProgressiveRequest', self.patch)

    def test_transfer_and_finish_remain_in_frontend(self):
        self.assertIn('m_backend->BeginTransfer(command);', self.source)
        self.assertNotIn('if (!drakengard::nativeRenderExclusive()) m_backend->BeginTransfer', self.patch)
        self.assertNotIn('if (!drakengard::nativeRenderExclusive()) m_backend->Sync', self.patch)


if __name__ == '__main__':
    unittest.main()
