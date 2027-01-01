import math
import re
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

from ee_sqrt import correct_sqrt_sources
from translate_pal import correct_generated_sqrt_sources


_BODY = re.compile(r"ctx->f\[(\d+)\] = FPU_SQRT_S\(ctx->f\[(\d+)\]\);")


def instruction(pc, ft, fd, *, fs=0):
    word = 0x46000004 | (ft << 16) | (fs << 11) | (fd << 6)
    return (
        f"// 0x{pc:x}: 0x{word:08x} c1 0x{word & 0x001fffff:x}\n"
        f"ctx->pc = 0x{pc:x}u;\n"
        f"ctx->f[{fd}] = FPU_SQRT_S(ctx->f[{fs}]);\n"
    )


class EeSqrtTests(unittest.TestCase):
    def test_targeted_generator_fix_preserves_other_sqrts_and_crlf(self):
        target = (
            b"// 0x1cd2b8: 0x460c0044 c1 0xc0044\r\n"
            b"ctx->pc = 0x1cd2b8u;\r\n"
            b"ctx->f[1] = FPU_SQRT_S(ctx->f[0]);\r\n"
        )
        non_target = (
            b"// 0x1cd2bc: 0x46040084 c1 0x40084\r\n"
            b"ctx->pc = 0x1cd2bcu;\r\n"
            b"ctx->f[2] = FPU_SQRT_S(ctx->f[8]);\r\n"
        )
        expected = target.replace(
            b"FPU_SQRT_S(ctx->f[0])", b"FPU_SQRT_S(ctx->f[12])"
        )
        rows = [(0x001CBB94, 0x001CD300)]

        with tempfile.TemporaryDirectory() as temporary:
            output_dir = Path(temporary) / "lift-011"
            output_dir.mkdir()
            generated = output_dir / "fn_001CBB94.cpp"
            other = output_dir / "fn_001CD300.cpp"
            generated.write_bytes(target + non_target)
            other.write_bytes(b"untouched output unit\r\n")

            correct_generated_sqrt_sources(output_dir, rows, "lift-011")
            self.assertEqual(generated.read_bytes(), expected + non_target)
            self.assertEqual(other.read_bytes(), b"untouched output unit\r\n")
            correct_generated_sqrt_sources(output_dir, rows, "lift-011")
            self.assertEqual(generated.read_bytes(), expected + non_target)

    def test_targeted_generator_fix_handles_lf_and_other_outputs_are_untouched(self):
        target = (
            b"// 0x1cd2b8: 0x460c0044 c1 0xc0044\n"
            b"ctx->pc = 0x1cd2b8u;\n"
            b"ctx->f[1] = FPU_SQRT_S(ctx->f[0]);\n"
        )
        with tempfile.TemporaryDirectory() as temporary:
            output_dir = Path(temporary) / "kernel-005"
            output_dir.mkdir()
            generated = output_dir / "fn_001CBB94.cpp"
            generated.write_bytes(target)

            correct_generated_sqrt_sources(
                output_dir, [(0x001CBB94, 0x001CD300)], "kernel-005"
            )
            self.assertEqual(generated.read_bytes(), target)
            with self.assertRaises(ValueError):
                correct_generated_sqrt_sources(
                    output_dir, [(0x001CBB94, 0x001CD300)], "lift-011"
                )
            self.assertEqual(generated.read_bytes(), target)

    def test_targeted_generator_fix_rejects_missing_map_unit_or_guard(self):
        target = (
            b"// 0x1cd2b8: 0x460c0044 c1 0xc0044\n"
            b"ctx->pc = 0x1cd2b8u;\n"
            b"ctx->f[1] = FPU_SQRT_S(ctx->f[0]);\n"
        )
        good_rows = [(0x001CBB94, 0x001CD300)]

        with tempfile.TemporaryDirectory() as temporary:
            output_dir = Path(temporary) / "lift-011"
            output_dir.mkdir()
            generated = output_dir / "fn_001CBB94.cpp"
            generated.write_bytes(target)

            for rows in (
                [],
                [(0x001CBB90, 0x001CD300)],
                [(0x001CBB94, 0x001CD2B8)],
            ):
                with self.subTest(rows=rows), self.assertRaises(ValueError):
                    correct_generated_sqrt_sources(output_dir, rows, "lift-011")

            generated.unlink()
            with self.assertRaises(ValueError):
                correct_generated_sqrt_sources(output_dir, good_rows, "lift-011")

            corruptions = [
                target.replace(b"0x460c0044", b"0x460c0040"),
                target.replace(b"ctx->pc = 0x1cd2b8u", b"ctx->pc = 0x1cd2bcu"),
                target.replace(b"ctx->f[1] =", b"ctx->f[2] ="),
                target.replace(b"ctx->f[0]", b"ctx->f[3]"),
                target.replace(b"c1 0xc0044", b"c0 0xc0044"),
            ]
            for mismatch in corruptions:
                generated.write_bytes(mismatch)
                with self.subTest(mismatch=mismatch), self.assertRaises(ValueError):
                    correct_generated_sqrt_sources(
                        output_dir, good_rows, "lift-011"
                    )
                self.assertEqual(generated.read_bytes(), mismatch)

            generated.write_bytes(target + target)
            with self.assertRaises(ValueError):
                correct_generated_sqrt_sources(output_dir, good_rows, "lift-011")
            self.assertEqual(generated.read_bytes(), target + target)

            generated.write_bytes(target)
            duplicate_unit = output_dir / "fn_001CD300.cpp"
            malformed_duplicate = (
                b"// 0x1cd2b8: malformed duplicate instruction anchor\n"
                b"ctx->pc = 0x1cd2b8u;\n"
            )
            duplicate_unit.write_bytes(malformed_duplicate)
            with self.assertRaises(ValueError):
                correct_generated_sqrt_sources(output_dir, good_rows, "lift-011")
            self.assertEqual(generated.read_bytes(), target)
            self.assertEqual(duplicate_unit.read_bytes(), malformed_duplicate)

    def test_corrects_ft_and_preserves_known_correct_source(self):
        wrong = instruction(0x1000, 12, 3)
        correct = instruction(0x1004, 12, 12).replace(
            "FPU_SQRT_S(ctx->f[0])", "FPU_SQRT_S(ctx->f[12])"
        )
        self.assertEqual(
            correct_sqrt_sources(wrong + correct),
            wrong.replace("FPU_SQRT_S(ctx->f[0])", "FPU_SQRT_S(ctx->f[12])")
            + correct,
        )
        self.assertEqual(correct_sqrt_sources(correct), correct)

    def test_sqrt_values_and_destination_source_aliases(self):
        three_four_five = instruction(0x2000, 4, 5)
        triple_norm = instruction(0x2004, 12, 12)
        text = correct_sqrt_sources(three_four_five + triple_norm)
        bodies = [tuple(map(int, match)) for match in _BODY.findall(text)]

        registers = {
            4: float(sum(x * x for x in (3, 4))),
            12: float(sum(x * x for x in (3, 4, 12))),
        }
        results = [math.sqrt(registers[src]) for _dst, src in bodies]
        self.assertEqual(results, [5.0, 13.0])
        self.assertEqual(bodies, [(5, 4), (12, 12)])

        # Destination may alias the unused fs field; ft remains the input.
        alias = instruction(0x2008, 12, 0)
        fixed_alias = correct_sqrt_sources(alias)
        self.assertIn("ctx->f[0] = FPU_SQRT_S(ctx->f[12]);", fixed_alias)

    def test_ft_zero_and_unrelated_text_are_unchanged(self):
        normal = instruction(0x3000, 0, 7)
        unrelated = "// no SQRT.S instruction here\nctx->f[2] = 3.0f;\n"
        self.assertEqual(correct_sqrt_sources(normal), normal)
        self.assertEqual(correct_sqrt_sources(unrelated), unrelated)

    def test_rejects_guard_opcode_destination_and_body_drift(self):
        source = instruction(0x4000, 12, 3)
        malformed = (
            source.replace("ctx->pc = 0x4000u", "ctx->pc = 0x4004u"),
            source.replace("0x460c00c4", "0x460c00c0"),
            source.replace("ctx->f[3] =", "ctx->f[4] ="),
            source.replace("ctx->f[0]);", "ctx->f[1]);"),
            source.replace("c1 0x", "c0 0x"),
            source.replace("FPU_SQRT_S(ctx->f[0])", "FPU_SQRT_S(ctx->f[0]) + 1"),
        )
        for text in malformed:
            with self.subTest(text=text):
                with self.assertRaises(ValueError):
                    correct_sqrt_sources(text)

if __name__ == "__main__":
    unittest.main()
