#!/usr/bin/env python3
# This file is part of the MOOSE framework
# https://mooseframework.inl.gov
#
# All rights reserved, see COPYRIGHT for full restrictions
# https://github.com/idaholab/moose/blob/master/COPYRIGHT
#
# Licensed under LGPL 2.1, please see LICENSE for details
# https://www.gnu.org/licenses/lgpl-2.1.html
import os
import sys
import shutil
import unittest
import mock
import tempfile
import subprocess
import platform
import mooseutils

# from mooseutils.gitutils import git_submodule_info


class Test(unittest.TestCase):
    def testIsGitRepo(self):
        loc = os.path.dirname(__file__)
        self.assertTrue(mooseutils.git_is_repo(loc))

        loc = tempfile.mkdtemp()
        self.assertFalse(mooseutils.git_is_repo(loc))
        os.rmdir(loc)

    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitCommit(self):
        c = mooseutils.git_commit()
        self.assertEqual(len(c), 40)

    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitCommitMessage(self):
        c = "b863a496dbf1449853be6978c8ac1a9c242d389b"  # beautiful commit
        msg = mooseutils.git_commit_message(c)
        self.assertIn("The name is, just so long", msg)

    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitMergeCommits(self):
        merges = mooseutils.git_merge_commits()
        self.assertEqual(len(merges[0]), 40)

    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitLsFiles(self):
        files = mooseutils.git_ls_files()
        self.assertIn(os.path.abspath(__file__), files)

    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitRootDir(self):
        root = mooseutils.git_root_dir()
        self.assertEqual(
            root,
            os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", "..")),
        )

    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitSubmoduleInfo(self):
        root = mooseutils.git_root_dir()
        status = mooseutils.git_submodule_info(root)
        self.assertIn("large_media", status)
        self.assertIn("libmesh", status)
        self.assertIn("petsc", status)
        self.assertEqual(len(status["large_media"]), 3)
        self.assertEqual(len(status["libmesh"]), 3)
        self.assertEqual(len(status["petsc"]), 3)

    @mock.patch("subprocess.call")
    @mock.patch("mooseutils.gitutils.git_submodule_info")
    @unittest.skipIf(not mooseutils.git_is_repo(), "Not a Git repository")
    def testGitInitSubmodule(self, status_func, call_func):
        status_func.return_value = {"test": "-"}

        root = mooseutils.git_root_dir()
        # Test default (without progress output)
        mooseutils.git_init_submodule("test", root)

        status_func.assert_called_with(root)
        call_func.assert_called_with(
            ["git", "submodule", "update", "--init", "test"], cwd=root
        )

        # Test with progress output
        mooseutils.git_init_submodule("test", root, True)

        status_func.assert_called_with(root)
        call_func.assert_called_with(
            ["git", "submodule", "update", "--init", "--progress", "test"], cwd=root
        )

    def testGitVersion(self):
        ver = mooseutils.git_version()
        self.assertEqual(len(ver), 3)
        self.assertIsInstance(ver[0], int)
        self.assertIsInstance(ver[1], int)
        self.assertIsInstance(ver[2], int)

    @mock.patch("re.search")
    def testGitVersion2(self, re_func):
        re_func.return_value = None
        with self.assertRaises(SystemError):
            ver = mooseutils.git_version()

    @staticmethod
    def _create_temp_repo(root):
        """Create a small deterministic git repository for shortlog tests."""
        base_env = os.environ.copy()
        base_env["GIT_CONFIG_NOSYSTEM"] = "1"

        def run_git(args, author, committer, date):
            env = base_env.copy()
            env["GIT_AUTHOR_NAME"] = author
            env["GIT_AUTHOR_EMAIL"] = "author@example.com"
            env["GIT_COMMITTER_NAME"] = committer
            env["GIT_COMMITTER_EMAIL"] = "committer@example.com"
            env["GIT_AUTHOR_DATE"] = date
            env["GIT_COMMITTER_DATE"] = date
            subprocess.run(
                ["git", "-c", "commit.gpgsign=false"] + args,
                cwd=root,
                env=env,
                check=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
            )

        subprocess.run(
            ["git", "init"],
            cwd=root,
            env=base_env,
            check=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
        )
        default_branch = subprocess.check_output(
            ["git", "symbolic-ref", "--short", "HEAD"],
            cwd=root,
            env=base_env,
            encoding="utf-8",
        ).strip()

        sub_dir = os.path.join(root, "sub")
        os.makedirs(sub_dir)
        alpha = os.path.join(root, "alpha.txt")
        beta = os.path.join(sub_dir, "beta.txt")

        with open(alpha, "w", encoding="utf-8") as fid:
            fid.write("line 1\n")
        with open(beta, "w", encoding="utf-8") as fid:
            fid.write("beta 1\n")
        run_git(
            ["add", "alpha.txt", "sub/beta.txt"],
            "Alice Author",
            "Alice Committer",
            "2024-01-01T00:00:00Z",
        )
        run_git(
            ["commit", "-m", "Initial commit"],
            "Alice Author",
            "Alice Committer",
            "2024-01-01T00:00:00Z",
        )

        # Create a feature branch before advancing the default branch so the
        # merge below is a true non-fast-forward merge commit.
        run_git(
            ["checkout", "-b", "feature"],
            "Alice Author",
            "Alice Committer",
            "2024-01-02T00:00:00Z",
        )
        with open(beta, "w", encoding="utf-8") as fid:
            fid.write("beta 1\nbeta 2\n")
        run_git(
            ["commit", "-am", "Update beta on feature"],
            "Alice Author",
            "Alice Committer",
            "2024-01-02T00:00:00Z",
        )

        run_git(
            ["checkout", default_branch],
            "Bob Author",
            "Bob Committer",
            "2024-01-03T00:00:00Z",
        )
        with open(alpha, "w", encoding="utf-8") as fid:
            fid.write("line 1\nline 2\n")
        run_git(
            ["commit", "-am", "Update alpha on default branch"],
            "Bob Author",
            "Bob Committer",
            "2024-01-03T00:00:00Z",
        )

        run_git(
            ["merge", "--no-ff", "feature", "-m", "Merge feature branch"],
            "Carol Merger",
            "Carol Merger",
            "2024-01-04T00:00:00Z",
        )
        return alpha, sub_dir

    def testGitAuthors(self):
        with tempfile.TemporaryDirectory() as tmp_dir:
            alpha, sub_dir = self._create_temp_repo(tmp_dir)

            names = mooseutils.git_authors(tmp_dir)
            self.assertEqual(names[0], "Alice Committer")
            self.assertEqual(
                set(names), {"Alice Committer", "Bob Committer", "Carol Merger"}
            )

            file_names = mooseutils.git_authors(alpha)
            self.assertEqual(set(file_names), {"Alice Committer", "Bob Committer"})

            sub_names = mooseutils.git_authors(sub_dir)
            self.assertEqual(sub_names, ["Alice Committer"])

            # Default loc=None uses the current working directory.
            old_cwd = os.getcwd()
            try:
                os.chdir(tmp_dir)
                default_names = mooseutils.git_authors()
                rel_names = mooseutils.git_authors(os.path.join("sub", "beta.txt"))
            finally:
                os.chdir(old_cwd)
            self.assertEqual(default_names, names)
            self.assertEqual(rel_names, ["Alice Committer"])

            # Verify non-TTY stdin returns authors rather than reading stdin.
            py_dir = os.path.abspath(
                os.path.join(os.path.dirname(__file__), "..", "..")
            )
            env = os.environ.copy()
            env["PYTHONPATH"] = py_dir
            out = subprocess.check_output(
                [
                    sys.executable,
                    "-c",
                    "import mooseutils; print('\\n'.join(mooseutils.git_authors()))",
                ],
                cwd=tmp_dir,
                env=env,
                stdin=subprocess.DEVNULL,
                encoding="utf-8",
            ).splitlines()
            self.assertEqual(out, names)

        with self.assertRaises(OSError) as e:
            mooseutils.git_authors("wrong")
        self.assertEqual(
            str(e.exception),
            "The supplied location must be a file or directory: wrong",
        )

    def testCommitters(self):
        with tempfile.TemporaryDirectory() as tmp_dir:
            alpha, sub_dir = self._create_temp_repo(tmp_dir)

            counts = mooseutils.git_committers(tmp_dir)
            self.assertEqual(
                dict(counts),
                {"Alice Author": 2, "Bob Author": 1, "Carol Merger": 1},
            )

            # Default loc=None uses the current working directory.
            old_cwd = os.getcwd()
            try:
                os.chdir(tmp_dir)
                default_counts = mooseutils.git_committers()
                rel_counts = mooseutils.git_committers("alpha.txt", "--no-merges")
            finally:
                os.chdir(old_cwd)
            self.assertEqual(dict(default_counts), dict(counts))
            self.assertEqual(
                dict(rel_counts),
                {"Alice Author": 1, "Bob Author": 1},
            )

            self.assertEqual(
                dict(mooseutils.git_committers(alpha)),
                {"Alice Author": 1, "Bob Author": 1},
            )
            self.assertEqual(
                dict(mooseutils.git_committers(sub_dir)),
                {"Alice Author": 2},
            )

            # Single and multiple string arguments passed to git shortlog.
            self.assertEqual(
                dict(mooseutils.git_committers(tmp_dir, "--merges")),
                {"Carol Merger": 1},
            )
            self.assertEqual(
                dict(mooseutils.git_committers(tmp_dir, "--no-merges")),
                {"Alice Author": 2, "Bob Author": 1},
            )
            self.assertEqual(
                dict(
                    mooseutils.git_committers(
                        tmp_dir, "--no-merges", "--author=Alice Author"
                    )
                ),
                {"Alice Author": 2},
            )
            self.assertEqual(
                dict(mooseutils.git_committers(tmp_dir, "--author=Nobody")),
                {},
            )

            # Sequence arguments remain supported for callers such as scripts/authors.py.
            self.assertEqual(
                dict(mooseutils.git_committers(tmp_dir, ["--no-merges"])),
                {"Alice Author": 2, "Bob Author": 1},
            )
            self.assertEqual(
                dict(
                    mooseutils.git_committers(
                        tmp_dir, ["--no-merges", "--author=Bob Author"]
                    )
                ),
                {"Bob Author": 1},
            )

        with self.assertRaises(OSError) as e:
            mooseutils.git_committers("wrong")
        self.assertEqual(
            str(e.exception),
            "The supplied location must be a file or directory: wrong",
        )

    def testGitLines(self):
        with open(__file__, "r") as fid:
            lines = fid.readlines()

        n_with_blank = len(lines)
        n_no_blank = n_with_blank - len([l for l in lines if not l.strip()])

        counts = mooseutils.git_lines(__file__)
        self.assertIn("Andrew E. Slaughter", counts)
        self.assertTrue(counts["Andrew E. Slaughter"] > 0)
        self.assertEqual(n_no_blank, sum(list(counts.values())))

        counts = mooseutils.git_lines(__file__, blank=True)
        self.assertIn("Andrew E. Slaughter", counts)
        self.assertTrue(counts["Andrew E. Slaughter"] > 0)
        self.assertEqual(n_with_blank, sum(list(counts.values())))

    def testGitLocalPath(self):
        filename = os.path.abspath(__file__)
        local = mooseutils.git_localpath(filename)
        self.assertEqual(local, "python/mooseutils/tests/test_gitutils.py")

    @mock.patch("subprocess.run")
    def testGitRepo(self, mock_out):
        mock_out.return_value.stdout = (
            "origin git@github.com:aeslaughter/moose.git (fetch)\n"
            "origin git@github.com:aeslaughter/moose.git (push)\n"
            "upstream git@github.com:idaholab/moose.git (fetch)"
            "upstream git@github.com:idaholab/moose.git (push)"
        )

        url = mooseutils.git_repo(os.path.dirname(__file__))
        self.assertEqual(url, "https://github.com/idaholab/moose")

        url = mooseutils.git_repo(os.path.dirname(__file__), remotes=["origin"])
        self.assertEqual(url, "https://github.com/aeslaughter/moose")

        with self.assertRaises(OSError) as e:
            mooseutils.git_repo("wrong")
        self.assertEqual(
            str(e.exception), "The supplied location must be a directory: wrong"
        )

        with self.assertRaises(OSError) as e:
            mooseutils.git_repo(os.path.dirname(__file__), remotes=["wrong"])
        self.assertEqual(
            str(e.exception), "Unable to locate a remote with the name(s): wrong"
        )

    def testGitIsConfig(self):
        with mock.patch(
            "mooseutils.check_output", return_value="moosetest"
        ) as mock_check_output:
            self.assertTrue(
                mooseutils.git_is_config("user.name", "moosetest", "/working/dir")
            )
        mock_check_output.assert_called_with(
            ["git", "config", "--get", "user.name"], cwd="/working/dir"
        )

    def testGitIsBranch(self):
        with mock.patch(
            "mooseutils.check_output", side_effect=["true", "main"]
        ) as mock_check_output:
            self.assertTrue(mooseutils.git_is_branch("main", "/working/dir"))
        mock_check_output.assert_called_with(
            ["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd="/working/dir"
        )

        with mock.patch(
            "mooseutils.check_output", side_effect=["false"]
        ) as mock_check_output:
            self.assertFalse(mooseutils.git_is_branch("main", "/working/dir"))
        mock_check_output.assert_called_once()


if __name__ == "__main__":
    unittest.main(verbosity=2, buffer=True)
