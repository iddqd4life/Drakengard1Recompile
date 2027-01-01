"""Local documents and unreviewed binary artifacts stay outside the public tree."""
from pathlib import Path
import hashlib
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
from check_public_tree import (
    allowed_path, content_errors, EXACT_NATIVE_COMPONENT_READMES,
    REVIEWED_GRAPHIFY_ARTIFACTS, REVIEWED_IMAGES,
)


class SourceOnlyPublicTree(unittest.TestCase):
    def test_documentation_and_former_image_exceptions_are_closed(self):
        for name in ("docs/NEXT_MODEL_PROMPT.md", "docs/CONTINUE.md",
                     "docs/images/native-frame-before.png",
                     "docs/images/native-frame-after.png", "docs/other.md"):
            with self.subTest(name=name):
                self.assertFalse(allowed_path(name))

    def test_only_approved_project_documents_and_skill_are_allowed(self):
        for name in ("AGENTS.md", "PROJECT_MAP.md", "ROADMAP.md", ".agents/skills/graphify/SKILL.md"):
            with self.subTest(name=name):
                self.assertTrue(allowed_path(name))
        for name in (".agents/skills/other/SKILL.md", ".agents/skills/graphify/other.md",
                     "graphify-out/other.json", "graphify-out/graph.html",
                     "graphify-out/nested/graph.json", "graphify-out/.graphify_build.json.bak",
                     "native/../graphify-out/report.txt"):
            with self.subTest(name=name):
                self.assertFalse(allowed_path(name))
        self.assertTrue(allowed_path("config/profile.json"))
        self.assertTrue(allowed_path("config/Drakengard.ini"))
        self.assertTrue(allowed_path("config/Bindings.default_keyboard.ini"))
        self.assertTrue(allowed_path("config/Bindings.default_gamepad.ini"))
        self.assertFalse(allowed_path("config/Bindings.default.ini"))
        self.assertFalse(allowed_path("config/other.json"))
        self.assertFalse(allowed_path("config/launcher.ini"))
        self.assertTrue(allowed_path("native/config/DefaultConfigText.h.in"))
        self.assertTrue(allowed_path("native/tools/native_terrain/native_terrain.cpp"))
        self.assertTrue(allowed_path("native/tools/native_terrain/README.md"))
        self.assertTrue(allowed_path("native/tools/native_field_replay/README.md"))
        self.assertFalse(allowed_path("tools/native_terrain/native_terrain.cpp"))
        self.assertFalse(allowed_path("native/tools/native_model/README.md"))
        self.assertTrue(allowed_path("native/tools/native_terrain/test_native_terrain_variants.cpp"))
        self.assertTrue(allowed_path("tests/test_native_terrain_variants.cpp"))
        self.assertEqual(EXACT_NATIVE_COMPONENT_READMES, {
            "native/field_gradient_gpu/README.md",
            "native/hud_pips_gpu/README.md",
            "native/render_commands/README.md",
            "native/gradient_engine_bridge/README.md",
            "native/frame_resource_lifetime/README.md",
        })
        for name in EXACT_NATIVE_COMPONENT_READMES:
            with self.subTest(name=name):
                self.assertTrue(allowed_path(name))
        for name in ("native/field_gradient_gpu/OTHER.md",
                     "native/hud_pips_gpu/docs/README.md",
                     "native/render_commands_extra/README.md",
                     "native/gradient_engine_bridge/notes.md",
                     "native/gradient_engine_bridge/docs/README.md",
                     "native/frame_resource_lifetime/other.md",
                     "native/frame_resource_lifetime/docs/README.md",
                     "native/other_component/README.md"):
            with self.subTest(name=name):
                self.assertFalse(allowed_path(name))
        for name in ("native/gradient_engine_bridge/CMakeLists.txt",
                     "native/gradient_engine_bridge/engine_state_extraction.cpp",
                     "native/gradient_engine_bridge/engine_state_extraction.h",
                      "native/gradient_engine_bridge/engine_state_extraction_tests.cpp",
                      "native/gradient_engine_bridge/engine_extract_gpu_tests.cpp"):
            with self.subTest(name=name):
                self.assertTrue(allowed_path(name))
        for name in ("native/frame_resource_lifetime/CMakeLists.txt",
                     "native/frame_resource_lifetime/frame_resource_lifetime.h",
                     "native/frame_resource_lifetime/tests.cpp",
                     "native/frame_resource_lifetime/gpu_integration_test.cpp",
                     "native/frame_resource_lifetime/hud_ssbo_vertical_test.cpp"):
            with self.subTest(name=name):
                self.assertTrue(allowed_path(name))
        for name in ("native/config/OtherConfig.h.in", "native/config/DefaultConfigText.in",
                     "native/other.in"):
            with self.subTest(name=name):
                self.assertFalse(allowed_path(name))
    def test_binary_paths_and_text_disguises_remain_closed(self):
        for name in ("native/image.png", "docs/images/game.iso", "work/frame.png"):
            self.assertFalse(allowed_path(name))
        self.assertTrue(content_errors("README.md", b"\x89PNG\0\xff"))

    def test_qml_is_allowed_only_under_launcher(self):
        self.assertTrue(allowed_path("native/launcher/qml/Main.qml"))
        self.assertTrue(allowed_path("native/launcher/qml/components/Panel.qml"))
        for name in ("native/qml/Main.qml", "scripts/Main.qml", "qml/Main.qml",
                     ".github/x.qml"):
            with self.subTest(name=name):
                self.assertFalse(allowed_path(name))

    def test_only_exact_reviewed_image_content_is_accepted(self):
        name = "assets/screenshots/radar-and-message.png"
        self.assertTrue(allowed_path(name))
        self.assertFalse(allowed_path("assets/screenshots/other.png"))
        data = b"\x89PNG\r\n\x1a\nsynthetic gate fixture"
        with patch.dict(REVIEWED_IMAGES, {name: hashlib.sha256(data).hexdigest()}):
            self.assertEqual(content_errors(name, data), [])
            self.assertTrue(content_errors(name, data + b"altered"))

    def test_only_four_exact_graphify_artifact_paths_are_allowed(self):
        expected = {
            "graphify-out/.graphify_build.json",
            "graphify-out/.graphify_labels.json",
            "graphify-out/GRAPH_REPORT.md",
            "graphify-out/graph.json",
        }
        self.assertEqual(set(REVIEWED_GRAPHIFY_ARTIFACTS), expected)
        for name in expected:
            with self.subTest(name=name):
                self.assertTrue(allowed_path(name))
        for name in ("graphify-out/graph.html", "graphify-out/other.json",
                     "graphify-out/../private/save.dat", "graphify-out/cache/item.json",
                     "generated/graphify-out/graph.json", "work/graphify-out/graph.json"):
            with self.subTest(name=name):
                self.assertFalse(allowed_path(name))

    def test_graphify_artifacts_require_the_exact_reviewed_bytes(self):
        data = b"x" * (256 * 1024 + 1)
        for name in REVIEWED_GRAPHIFY_ARTIFACTS:
            with self.subTest(name=name):
                with patch.dict(REVIEWED_GRAPHIFY_ARTIFACTS,
                                {name: hashlib.sha256(data).hexdigest()}):
                    self.assertEqual(content_errors(name, data), [])
                    self.assertEqual(
                        content_errors(name, data + b"changed"),
                        [f"Reviewed Graphify artifact content changed: {name}"],
                    )

    def test_graphify_artifact_hashes_do_not_normalize_line_endings(self):
        name = "graphify-out/GRAPH_REPORT.md"
        lf_data = b"reviewed line one\nreviewed line two\n"
        crlf_data = lf_data.replace(b"\n", b"\r\n")
        with patch.dict(
            REVIEWED_GRAPHIFY_ARTIFACTS,
            {name: hashlib.sha256(lf_data).hexdigest()},
        ):
            self.assertEqual(content_errors(name, lf_data), [])
            self.assertEqual(
                content_errors(name, crlf_data),
                [f"Reviewed Graphify artifact content changed: {name}"],
            )


if __name__ == "__main__":
    unittest.main()
