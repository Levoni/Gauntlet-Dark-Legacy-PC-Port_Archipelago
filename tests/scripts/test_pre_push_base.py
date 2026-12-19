"""The pre-push hook lints only the pushed branch's own commits, from the checkout that
pushes them, also for a new branch on a fork and for a worktree."""
import importlib.machinery
import importlib.util
import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
HOOK = ROOT / "scripts" / "hooks" / "pre-push"


def load_hook():
    """The hook as a module, leaving no __pycache__ beside it for setup.py to trip over."""
    loader = importlib.machinery.SourceFileLoader("pre_push_base", str(HOOK))
    spec = importlib.util.spec_from_loader("pre_push_base", loader)
    module = importlib.util.module_from_spec(spec)
    previous = sys.dont_write_bytecode
    sys.dont_write_bytecode = True
    try:
        loader.exec_module(module)
    finally:
        sys.dont_write_bytecode = previous
    return module


def git(directory, *args):
    return subprocess.run(["git", *args], cwd=directory, capture_output=True, text=True,
                          check=True).stdout.strip()


class NearestBaseTests(unittest.TestCase):
    """A repository whose `fork` remote has main and a feature branch two commits ahead."""

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.repo = pathlib.Path(directory.name)
        git(self.repo, "init", "-q", "-b", "main")
        git(self.repo, "config", "user.email", "test@example.com")
        git(self.repo, "config", "user.name", "Test")
        self.main = self.commit("main")
        git(self.repo, "checkout", "-q", "-b", "feature")
        self.commit("feature 1")
        self.feature = self.commit("feature 2")
        git(self.repo, "update-ref", "refs/remotes/fork/main", self.main)
        git(self.repo, "update-ref", "refs/remotes/fork/feature", self.feature)
        git(self.repo, "symbolic-ref", "refs/remotes/fork/HEAD", "refs/remotes/fork/main")
        git(self.repo, "checkout", "-q", "-b", "topic")
        self.topic = self.commit("topic")
        self.hook = load_hook()
        self.hook.ROOT = self.repo

    def commit(self, message):
        git(self.repo, "commit", "-q", "--allow-empty", "-m", message)
        return git(self.repo, "rev-parse", "HEAD")

    def test_a_new_branch_is_based_on_the_closest_branch_of_its_remote(self):
        self.assertEqual(self.hook.nearest_remote_base("fork", self.topic), self.feature)

    def test_a_remote_without_branches_has_no_nearest_base(self):
        self.assertIsNone(self.hook.nearest_remote_base("nowhere", self.topic))

    def test_base_for_prefers_the_old_tip_then_the_nearest_remote_branch(self):
        self.assertEqual(self.hook.base_for(self.main, self.topic, remote="fork"), self.main)
        self.assertEqual(self.hook.base_for(None, self.topic, remote="fork"), self.feature)
        unknown = "1" * 40  # an old tip this clone has never fetched
        self.assertEqual(self.hook.base_for(unknown, self.topic, remote="fork"), self.feature)


class CheckoutTests(unittest.TestCase):
    def test_the_hook_lints_the_checkout_it_runs_in(self):
        hook = load_hook()
        self.assertEqual(hook.ROOT, pathlib.Path(git(ROOT, "rev-parse", "--show-toplevel")).resolve())
        self.assertEqual(hook.LINT, hook.ROOT / "scripts" / "lint.py")

    def test_an_installed_copy_hands_over_to_the_tracked_hook(self):
        hook = load_hook()
        self.assertFalse(hook.is_installed_copy(HOOK, HOOK))
        with tempfile.TemporaryDirectory() as directory:
            copy = pathlib.Path(directory) / "pre-push"
            copy.write_text(HOOK.read_text(encoding="utf-8"), encoding="utf-8")
            self.assertTrue(hook.is_installed_copy(copy, HOOK))
            self.assertFalse(hook.is_installed_copy(copy, pathlib.Path(directory) / "missing"))


if __name__ == "__main__":
    unittest.main()
