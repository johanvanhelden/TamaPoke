import json
from pathlib import Path
import subprocess
import unittest


ROOT = Path(__file__).resolve().parents[2]
HOOK = ROOT / ".claude/hooks/guard-shell-commands.py"


def decision(command):
    payload = {"hook_event_name": "PreToolUse", "tool_name": "Bash", "tool_input": {"command": command}}
    result = subprocess.run([str(HOOK)], input=json.dumps(payload), text=True, capture_output=True)
    assert result.returncode == 0, result.stderr
    return json.loads(result.stdout)["hookSpecificOutput"]["permissionDecision"] if result.stdout.strip() else None


class GuardShellCommandsTest(unittest.TestCase):
    def test_denies_gh_writes_push_erase_and_root_find(self):
        for command in (
            "gh pr create --fill",
            "gh pr merge 3",
            "gh release create johan-v1.1.0",
            "gh api -X POST repos/o/r/issues",
            "gh api repos/o/r/issues -f title=x",
            "git push origin main",
            "git -C . push",
            "esptool.py --port /dev/ttyACM0 erase_flash",
            "python3 -m esptool erase-flash",
            "find / -name '*.ino'",
            "bash -c 'gh pr comment 3 -b hi'",
        ):
            with self.subTest(command=command):
                self.assertEqual(decision(command), "deny")

    def test_allows_everyday_commands(self):
        for command in (
            "git status",
            "git commit -m 'feat: x'",
            "make test",
            "python3 -m http.server 8000 --directory web",
            "find . -name '*.cpp'",
            "esptool.py --port /dev/ttyACM0 write_flash 0x0 app.bin",
            "echo gh",
            "gh pr view 3",
            "gh -R owner/repo run list",
            "cd x && gh api repos/o/r/actions/runs",
        ):
            with self.subTest(command=command):
                self.assertIsNone(decision(command))

    def test_fails_open_on_garbage(self):
        result = subprocess.run([str(HOOK)], input="not json", text=True, capture_output=True)
        self.assertEqual(result.returncode, 0)
        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
