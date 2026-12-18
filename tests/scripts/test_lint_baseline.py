"""A newer local clang-tidy must report only what CI's clang-tidy can: checks beyond the
committed baseline are turned off, and the cache keeps such runs apart."""
import contextlib
import io
import json
import pathlib
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "scripts"))
import lint
import lint_cache


class BaselineFileTests(unittest.TestCase):
    def test_the_committed_baseline_is_a_sorted_list_of_check_names(self):
        names = lint.read_baseline()
        self.assertIsNotNone(names, "scripts/clang-tidy-checks.txt must be committed")
        self.assertGreater(len(names), 300)
        for name in ("bugprone-use-after-move", "modernize-use-nullptr", "readability-else-after-return"):
            self.assertIn(name, names)
        # Checks LLVM 19 and later added must stay out until CI moves to them.
        for newer in ("modernize-use-designated-initializers", "portability-avoid-pragma-once",
                      "readability-math-missing-parentheses"):
            self.assertNotIn(newer, names)
        lines = [line for line in lint.CHECK_BASELINE.read_text(encoding="utf-8").splitlines()
                 if line and not line.startswith("#")]
        self.assertEqual(lines, sorted(set(lines)))

    def test_comments_and_blank_lines_are_not_checks(self):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "checks.txt"
            path.write_text("# header\n\nbugprone-a\n  bugprone-b  \n", encoding="utf-8")
            self.assertEqual(lint.read_baseline(path), {"bugprone-a", "bugprone-b"})
            self.assertIsNone(lint.read_baseline(pathlib.Path(directory) / "missing.txt"))


class ExclusionTests(unittest.TestCase):
    def test_only_checks_unknown_to_the_baseline_are_excluded(self):
        with mock.patch.object(lint, "known_checks", return_value=["a-one", "b-new", "a-two", "c-new"]):
            self.assertEqual(lint.checks_beyond_baseline("clang-tidy", {"a-one", "a-two", "old"}),
                             ["b-new", "c-new"])

    def test_a_missing_baseline_or_check_list_changes_nothing(self):
        with mock.patch.object(lint, "known_checks", return_value=["a-one"]):
            self.assertEqual(lint.checks_beyond_baseline("clang-tidy", None), [])
            self.assertEqual(lint.checks_beyond_baseline("clang-tidy", set()), [])
        with mock.patch.object(lint, "known_checks", return_value=None):
            self.assertEqual(lint.checks_beyond_baseline("clang-tidy", {"a-one"}), [])

    def test_check_names_are_read_from_the_indented_list(self):
        listing = "Enabled checks:\n    bugprone-a\n    modernize-b\n\n"
        done = subprocess.CompletedProcess([], 0, listing, "")
        with mock.patch.object(lint.subprocess, "run", return_value=done) as run:
            self.assertEqual(lint.known_checks("clang-tidy"), ["bugprone-a", "modernize-b"])
        self.assertIn("--list-checks", run.call_args.args[0])
        self.assertIn("--checks=*", run.call_args.args[0])
        failed = subprocess.CompletedProcess([], 1, "", "error")
        with mock.patch.object(lint.subprocess, "run", return_value=failed):
            self.assertIsNone(lint.known_checks("clang-tidy"))
        with mock.patch.object(lint.subprocess, "run", side_effect=OSError("missing")):
            self.assertIsNone(lint.known_checks("clang-tidy"))

    def test_excluded_checks_are_turned_off_in_every_run(self):
        done = subprocess.CompletedProcess([], 0, "", "")
        with mock.patch.object(lint, "EXCLUDED_CHECKS", ["b-new", "c-new"]), \
             mock.patch.object(lint, "execute", return_value=done) as run:
            lint.run_one("clang-tidy", lint.ROOT / "src/test.cpp", "fast")
        command = run.call_args.args[0]
        self.assertIn("--checks=-b-new,-c-new", command)
        self.assertIn("--checks=-clang-analyzer-*", command)  # the profile still applies
        with mock.patch.object(lint, "EXCLUDED_CHECKS", []), \
             mock.patch.object(lint, "execute", return_value=done) as run:
            lint.run_one("clang-tidy", lint.ROOT / "src/test.cpp")
        self.assertFalse(any(part.startswith("--checks=-b") for part in run.call_args.args[0]))

    def test_main_excludes_what_the_local_clang_tidy_knows_beyond_the_baseline(self):
        units = [lint.ROOT / "src" / "0.cpp"]
        with mock.patch.object(lint, "find_clang_tidy", return_value="clang-tidy"), \
             mock.patch.object(lint, "translation_units", return_value=units), \
             mock.patch.object(lint, "read_baseline", return_value={"a-one"}), \
             mock.patch.object(lint, "known_checks", return_value=["a-one", "z-new"]), \
             mock.patch.object(lint, "run_one", return_value=[]), \
             mock.patch.object(lint, "EXCLUDED_CHECKS", []), \
             contextlib.redirect_stdout(io.StringIO()) as out:
            self.assertEqual(lint.main([]), 0)
            self.assertEqual(lint.EXCLUDED_CHECKS, ["z-new"])
        self.assertIn("1 checks this clang-tidy knows beyond CI's are off", out.getvalue())

    def test_the_notice_works_when_the_lint_root_is_elsewhere(self):
        # Other tests point ROOT at a scratch tree; on a machine with clang-tidy installed the
        # notice still prints, and must not depend on where the baseline lives.
        with tempfile.TemporaryDirectory() as directory:
            units = [pathlib.Path(directory) / "src" / "0.cpp"]
            with mock.patch.object(lint, "ROOT", pathlib.Path(directory)), \
                 mock.patch.object(lint, "find_clang_tidy", return_value="clang-tidy"), \
                 mock.patch.object(lint, "translation_units", return_value=units), \
                 mock.patch.object(lint, "read_baseline", return_value={"a-one"}), \
                 mock.patch.object(lint, "known_checks", return_value=["a-one", "z-new"]), \
                 mock.patch.object(lint, "run_one", return_value=[]), \
                 mock.patch.object(lint, "EXCLUDED_CHECKS", []), \
                 contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(lint.main([]), 0)
        self.assertIn("(see scripts/clang-tidy-checks.txt)", out.getvalue())


class WriteBaselineTests(unittest.TestCase):
    def test_writes_a_header_and_the_sorted_unique_checks(self):
        version = subprocess.CompletedProcess([], 0, "LLVM (http://llvm.org/):\n  LLVM version 18.1.8\n", "")
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "checks.txt"
            with mock.patch.object(lint, "known_checks", return_value=["b", "a", "b"]), \
                 mock.patch.object(lint.subprocess, "run", return_value=version), \
                 contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(lint.write_baseline("clang-tidy", path), 0)
            data = path.read_bytes()
            self.assertNotIn(b"\r", data)
            text = data.decode("utf-8")
            self.assertIn("LLVM version 18.1.8", text)
            self.assertEqual(lint.read_baseline(path), {"a", "b"})
            self.assertTrue(text.endswith("a\nb\n"))

    def test_a_clang_tidy_that_cannot_list_checks_writes_nothing(self):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "checks.txt"
            with mock.patch.object(lint, "known_checks", return_value=None), \
                 contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(lint.write_baseline("clang-tidy", path), 1)
            self.assertFalse(path.exists())


class CacheIdentityTests(unittest.TestCase):
    def test_runs_with_different_exclusions_never_share_clean_results(self):
        with tempfile.TemporaryDirectory() as directory:
            root = pathlib.Path(directory).resolve()
            (root / "scripts").mkdir()
            (root / "src").mkdir()
            for name in ("clang-tidy", "clang++", "scripts/lint.py", "src/a.cpp", ".clang-tidy"):
                (root / name).write_text(name, encoding="utf-8")
            unit = root / "src/a.cpp"
            (root / "compile_commands.json").write_text(json.dumps(
                [{"directory": str(root), "file": str(unit), "arguments": ["g++", "-c", str(unit)]}]),
                encoding="utf-8")

            def scan(command, **_kwargs):
                pathlib.Path(command[command.index("-MF") + 1]).write_text("lint: src/a.cpp\n",
                                                                           encoding="utf-8")
                return subprocess.CompletedProcess(command, 0, b"int main() {}", b"")

            with mock.patch.object(lint_cache.subprocess, "run", side_effect=scan):
                def key(excluded):
                    cache = lint_cache.CleanCache(root, root / "cache", str(root / "clang-tidy"))
                    cache.add_identity("excluded=" + excluded)
                    return cache.key(unit)

                self.assertEqual(key(""), key(""))
                self.assertNotEqual(key(""), key("z-new"))


if __name__ == "__main__":
    unittest.main()
