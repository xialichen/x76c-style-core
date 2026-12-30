"""在一次性仓库和独立目录通过命令行验证维护工具。"""

import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


TOOLS = Path(__file__).resolve().parent


class Repository(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.repo = self.root / "work"
        self.repo.mkdir()
        self.output = self.root / "outside git"
        self.git("init", "-q")
        self.git("config", "user.name", "Test")
        self.git("config", "user.email", "test@example.org")
        self.git("config", "core.autocrlf", "false")
        self.git("config", "commit.gpgsign", "false")
        self.write(".gitignore", "build/\n")
        self.write(".vscode/qt5.natvis", "upstream")
        self.write(".vscode/qt6.natvis", "upstream")
        self.write("LICENSE", "MIT")
        self.write("THIRD_PARTY_NOTICES.md", "notices")
        self.write("AGENTS.md", "tracked")
        self.write("docs/示例 1.md", "example")
        self.write("CMakeLists.txt", "project(X76CStyleCore VERSION 0.1.0 LANGUAGES CXX)\n")
        self.first = self.commit()

    def write(self, name, text):
        path = self.repo / name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(text.encode())

    def git(self, *args):
        return subprocess.check_output(["git", *args], cwd=self.repo, text=True).strip()

    def commit(self):
        self.git("add", ".")
        self.git("commit", "-qm", "fixture")
        return self.git("rev-parse", "HEAD")

    def tool(self, script, *args, error=None, cwd=None):
        result = subprocess.run([sys.executable, TOOLS / script, *args], cwd=cwd or self.repo,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if error is None:
            self.assertEqual(result.returncode, 0, result.stdout)
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertIn(error, result.stdout)


class ExportTest(Repository):
    def test_export_uses_selected_commit_and_checks_every_path(self):
        self.write("AGENTS.md", "later")
        self.write("added", "later")
        self.commit()
        self.write("AGENTS.md", "local")
        self.write("build/binary", "ignored")
        self.write("CMakeUserPresets.json", "untracked")
        self.tool("source.py", "export", self.first, self.output)
        source = self.output / "source"
        self.assertEqual((source / "AGENTS.md").read_bytes(), b"tracked")
        self.assertEqual((source / "docs/示例 1.md").read_bytes(), b"example")
        for name in (".git", "added", "build", "CMakeUserPresets.json"):
            self.assertFalse((source / name).exists())
        manifest = json.loads((self.output / "manifest.json").read_bytes())
        self.assertEqual(manifest["commit"], self.first)
        self.assertIn(".vscode/qt5.natvis", manifest["files"])
        self.tool("source.py", "check", self.first, self.output)
        (source / ".gitignore").rename(source / "extra")
        self.tool("source.py", "check", self.first, self.output, error=".gitignore")
        (source / "extra").rename(source / ".gitignore")
        (source / "LICENSE").write_bytes(b"changed")
        self.tool("source.py", "check", self.first, self.output, error="LICENSE")

    def test_requires_full_commit_and_fresh_destination(self):
        for ref in ("HEAD", self.first[:8], "0" * len(self.first), self.git("rev-parse", "HEAD^{tree}")):
            self.tool("source.py", "export", ref, self.output, error="commit")
            self.assertFalse(self.output.exists())
        self.output.mkdir()
        self.tool("source.py", "export", self.first, self.output, error="exists")


if __name__ == "__main__":
    unittest.main()
