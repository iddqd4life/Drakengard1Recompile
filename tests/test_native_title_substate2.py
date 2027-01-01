from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]


class TitleSubstateTwoContract(unittest.TestCase):
    def test_only_known_six_sprite_family_extends_to_two(self):
        capture = (ROOT / 'native/runner/native_title_live_capture.h').read_text()
        ui = (ROOT / 'native/runner/native_title_ui_candidate.h').read_text()
        self.assertIn('sprites_==6&&glyphs_==291&&(sub_==0||sub_==1||sub_==2)', capture)
        self.assertIn('sprites_==8&&glyphs_==295&&sub_==6', capture)
        self.assertIn('!prePost_&&seals_==18', capture)
        self.assertIn('f.sprites==6&&f.glyphAttempts==291&&(f.substate==0||f.substate==1||f.substate==2)', ui)
        self.assertIn('validNativeTitleMainClearProof(f.clearProof', ui)

    def test_fullscreen_receipt_distinguishes_press_start(self):
        presenter = (ROOT / 'native/runner/native_model_presenter.h').read_text()
        self.assertIn('(ui.substate==2&&!pressSeen)', presenter)
        self.assertIn('if(ui.substate==1)titleSeen=true;else if(ui.substate==2)pressSeen=true;', presenter)

    def test_transition_requires_same_frame_empty_solid_receipt(self):
        capture = (ROOT / 'native/runner/native_title_live_capture.h').read_text()
        ui = (ROOT / 'native/runner/native_title_ui_candidate.h').read_text()
        self.assertIn('nativeMenuLastSolids->frame==solidFrame_&&nativeMenuLastSolids->solids.empty()', capture)
        self.assertIn('glyphs_==291&&(sub_==3||sub_==4)', capture)
        self.assertIn('glyphs_==295&&sub_==5', capture)
        self.assertIn('f.glyphAttempts==291&&(f.substate==3||f.substate==4)', ui)
        self.assertIn('f.glyphAttempts==295&&(f.substate==5||f.substate==6)', ui)
        self.assertNotIn('f.substate==10', ui)
        self.assertNotIn('f.substate==11', ui)

    def test_transition_uses_verified_distinct_sprite_calls(self):
        ui = (ROOT / 'native/runner/native_title_ui_candidate.h').read_text()
        sequence = next(line for line in ui.splitlines() if 'NativeTitleSpritesTransition[]' in line)
        self.assertIn('{0x2a931c,0x2e1c14,52},{0x2a931c,0x2e1d00,121}', sequence)
        self.assertIn('transition_=sub==3||sub==4', ui)
        self.assertIn('order_.selectSubstate(substate_)', ui)
        self.assertIn('(f.substate==3||f.substate==4)?NativeTitleSpritesTransition[i]', ui)
