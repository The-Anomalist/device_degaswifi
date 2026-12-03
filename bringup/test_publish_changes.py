#!/usr/bin/env python3
"""Local-only tests: no GitHub calls, remote changes, or real workspace commits."""
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest import mock


HERE = Path(__file__).resolve().parent
SPEC = importlib.util.spec_from_file_location("publish_changes", HERE / "publish_changes.py")
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class PublishTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory(prefix="degas-publish-test-")
        self.repo = Path(self.directory.name)
        self.git("init", "-q")
        self.git("config", "user.name", "Fixture")
        self.git("config", "user.email", "fixture@example.invalid")
        self.git("config", "commit.gpgsign", "false")
        (self.repo / "source.c").write_text("original\n")
        self.git("add", "source.c")
        self.git("commit", "-qm", "fixture base")
        self.base = self.git("rev-parse", "HEAD").strip()

    def tearDown(self):
        self.directory.cleanup()

    def git(self, *args):
        return subprocess.run(["git", *args], cwd=self.repo, check=True,
                              capture_output=True, text=True).stdout

    def test_signed_commit_leaves_untracked_files_untouched(self):
        (self.repo / "source.c").write_text("updated\n")
        (self.repo / "source.c.bak").write_text("backup\n")
        (self.repo / "new-source.c").write_text("review me\n")
        MODULE.commit_project(self.repo, "test change")
        message = self.git("show", "-s", "--format=%B")
        self.assertIn(MODULE.TRAILER, message.splitlines())
        self.assertEqual(len(MODULE.validate_signoffs(self.repo, self.base)), 1)
        self.assertIn("?? new-source.c", self.git("status", "--short"))
        self.assertIn("?? source.c.bak", self.git("status", "--short"))

    def test_explicitly_staged_addition_is_committed(self):
        (self.repo / "new.c").write_text("new source\n")
        self.git("add", "new.c")
        MODULE.commit_project(self.repo, "add reviewed source")
        self.assertIn("new.c", self.git("ls-files"))
        MODULE.validate_signoffs(self.repo, self.base)

    def test_unstaged_deletion_requires_manual_review(self):
        (self.repo / "source.c").unlink()
        with self.assertRaises(ValueError):
            MODULE.changes_to_commit(self.repo)

    def test_staged_backup_is_rejected(self):
        (self.repo / "source.c.pre-test").write_text("backup\n")
        self.git("add", "source.c.pre-test")
        with self.assertRaises(ValueError):
            MODULE.changes_to_commit(self.repo)

    def test_sensitive_filename_is_rejected_without_reading_it(self):
        with self.assertRaises(ValueError):
            MODULE.reject_scratch(["private.key"])

    def test_unsigned_history_is_not_rewritten(self):
        (self.repo / "source.c").write_text("unsigned\n")
        self.git("commit", "-qam", "unsigned fixture commit")
        head = self.git("rev-parse", "HEAD")
        with self.assertRaises(ValueError):
            MODULE.validate_signoffs(self.repo, self.base)
        self.assertEqual(self.git("rev-parse", "HEAD"), head)

    def test_push_destination_is_explicit_and_not_forced(self):
        project = {"github": "SM-T230NU", "head": "a" * 40,
                   "branch": "nougat-7.1.2-bringup"}
        command = MODULE.push_command(project, True)
        self.assertIn("--dry-run", command)
        self.assertFalse(any(arg.startswith("--force") for arg in command))
        self.assertIn("https://github.com/The-Anomalist/SM-T230NU.git", command)
        self.assertEqual(command[-1], "a" * 40 + ":refs/heads/nougat-7.1.2-bringup")

    def test_failed_preflight_prevents_all_real_pushes(self):
        projects = [{"path": "first", "github": "one", "head": "a" * 40, "branch": "main"},
                    {"path": "second", "github": "two", "head": "b" * 40, "branch": "main"}]
        calls = []

        def fake_run(command, **kwargs):
            calls.append(command)
            if len(calls) == 2:
                raise RuntimeError("non-fast-forward fixture failure")
            return subprocess.CompletedProcess(command, 0, "", "")

        with mock.patch.object(MODULE, "run", side_effect=fake_run):
            with self.assertRaises(RuntimeError):
                MODULE.push_projects(projects)
        self.assertEqual(len(calls), 2)
        self.assertTrue(all("--dry-run" in command for command in calls))


if __name__ == "__main__":
    unittest.main()
