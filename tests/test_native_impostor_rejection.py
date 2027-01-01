from pathlib import Path
import unittest


class ImpostorRejectionContract(unittest.TestCase):
    def test_group_rejection_preserves_details_and_guard(self):
        source = (Path(__file__).resolve().parents[1] / 'native/runner/native_actor_impostor_renderer.h').read_text()
        for field in ('slot=%u', 'part=%zu', 'group=%zu', 'modelFlags=0x%x',
                      'groupFlags=0x%x', 'material=%u', 'textures=%zu'):
            self.assertIn(field, source)
        self.assertIn('(g.flags!=0&&g.flags!=1)||g.material>=d.material->parsed.textures.size()', source)
        self.assertIn('reports<=8||reports%120==0', source)

    def test_deferred_type_one_is_ordered_and_uses_destination_copy(self):
        renderer = (Path(__file__).resolve().parents[1] / 'native/runner/native_actor_impostor_renderer.h').read_text()
        model = (Path(__file__).resolve().parents[1] / 'native/runner/native_model_renderer.h').read_text()
        self.assertIn('for(unsigned phase=0;phase<2;++phase)', renderer)
        self.assertIn('p.test=0x5340d;p.alpha=0x44;p.colorTexture=color_;p.scratch=&sourceCopy_', renderer)
        self.assertIn('NativeActorOverlayColorCopy sourceCopy_,fadeCopy_', renderer)
        self.assertIn('sourceCopy_.release();fadeCopy_.release();', renderer)
        self.assertIn('fadeCopy_.copy(mainColor,width,height)', renderer)
        self.assertIn('p.kind==StripPassKind::DeferredType1&&p.test==0x5340du&&p.alpha==0x44&&p.colorTexture&&p.scratch', model)
        self.assertIn('api_->DepthMaskFn(0);api_->ColorMaskFn(1,1,1,0)', model)
