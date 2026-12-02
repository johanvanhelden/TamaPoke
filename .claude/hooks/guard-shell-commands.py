#!/usr/bin/env python3
"""Claude Code PreToolUse guardrail for agent shell commands (not a security boundary).

Denies recurring mistakes in this project:
- `gh` (GitHub CLI) commands that write to GitHub (create, merge, comment, release, api writes, ...):
  the owner does those or approves them first. Read-only `gh` is fine.
- `git push`: the developer reviews and pushes.
- `esptool` erase commands: erasing the flash wipes the pet's save (NVS).
- `find /...`, which crawls the slow Windows mount under WSL.

Reads the PreToolUse payload (tool_name + tool_input) on stdin and denies with
hookSpecificOutput. Fails open on anything it cannot parse.
"""

import json
import os
import re
import shlex
import sys

SHELL_TOOLS = {"Bash"}

ESPTOOLS = {"esptool", "esptool.py", "esptool.exe"}
ERASE_COMMANDS = {"erase_flash", "erase-flash", "erase_region", "erase-region"}

# Prefixes that run the next word as the actual command.
PASSTHROUGH = {"sudo", "time", "nohup", "exec", "command", "nice", "xargs", "env"}
NESTED_SHELLS = {"sh", "bash", "zsh", "dash"}
OPERATOR_CHARACTERS = set(";&|()\n")
KEYWORD_SEPARATORS = {"{", "}", "!", "then", "do", "else"}
ASSIGNMENT = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*=")

GH_REASON = (
    "Blocked: this `gh` command can write to GitHub. Only read-only `gh` is allowed (view, list, diff, "
    "checks, status, `api` GET); ask the owner for anything that writes (see AGENTS.md)."
)
# Read-only gh subcommands; everything else is treated as a possible write.
GH_READ_ONLY = {
    "pr": {"view", "list", "diff", "checks", "status"},
    "issue": {"view", "list", "status"},
    "run": {"view", "list", "watch", "download"},
    "workflow": {"view", "list"},
    "release": {"view", "list", "download"},
    "repo": {"view"},
    "auth": {"status"},
    "search": None,
    "status": None,
}
GH_VALUE_FLAGS = {"-R", "--repo"}
GH_API_WRITE_FLAGS = {"-f", "-F", "--field", "--raw-field", "--input"}
PUSH_REASON = "Blocked: never push. The developer reviews and pushes. See AGENTS.md."
ERASE_REASON = (
    "Blocked: erasing the flash wipes the pet's save (NVS). Flash with 'Erase device' off, "
    "or ask the owner first. See AGENTS.md."
)
FIND_REASON = (
    "Blocked: `find /...` searches the entire filesystem, which is slow and noisy under WSL. "
    "Scope the search (e.g. `find . -name ...`) or use the glob/grep tools."
)


def tokenize(command):
    lexer = shlex.shlex(command, posix=True, punctuation_chars=";&|()\n")
    lexer.whitespace = " \t\r"
    lexer.whitespace_split = True
    return list(lexer)


def segments(tokens):
    current = []
    for token in tokens:
        if token in KEYWORD_SEPARATORS or set(token) <= OPERATOR_CHARACTERS:
            if current:
                yield current
            current = []
        else:
            current.append(token)
    if current:
        yield current


def gh_reason(arguments):
    rest = list(arguments)
    while rest and rest[0].startswith("-"):
        flag = rest.pop(0)
        if flag in GH_VALUE_FLAGS and rest:
            rest.pop(0)
    if not rest:
        return None
    group = rest[0]
    if group == "api":
        api_args = rest[1:]
        if api_args and api_args[0] == "graphql":
            return GH_REASON
        for position, argument in enumerate(api_args):
            if argument in GH_API_WRITE_FLAGS or argument.split("=")[0] in GH_API_WRITE_FLAGS:
                return GH_REASON
            method = None
            if argument in {"-X", "--method"} and position + 1 < len(api_args):
                method = api_args[position + 1]
            elif argument.startswith("--method="):
                method = argument.split("=", 1)[1]
            elif argument.startswith("-X") and len(argument) > 2:
                method = argument[2:]
            if method is not None and method.upper() != "GET":
                return GH_REASON
        return None
    if group not in GH_READ_ONLY:
        return GH_REASON
    allowed = GH_READ_ONLY[group]
    if allowed is None:
        return None
    action = rest[1] if len(rest) > 1 else ""
    return None if action in allowed else GH_REASON


def check_segment(words, depth):
    index = 0
    while index < len(words):
        word = words[index]
        if ASSIGNMENT.match(word):
            index += 1
            continue
        if word in PASSTHROUGH:
            index += 1
            while index < len(words) and (words[index].startswith("-") or ASSIGNMENT.match(words[index])):
                index += 1
            continue
        break
    else:
        return None

    word = words[index]
    arguments = words[index + 1:]

    if word == "find" and arguments and arguments[0] == "/":
        return FIND_REASON

    name = os.path.basename(word)
    if name == "gh":
        return gh_reason(arguments)

    if name == "git" and "push" in arguments[:4]:
        return PUSH_REASON

    if name in ESPTOOLS or (name.startswith("python") and ESPTOOLS & {os.path.basename(a) for a in arguments[:3]}):
        if ERASE_COMMANDS & set(arguments):
            return ERASE_REASON

    if os.path.basename(word) in NESTED_SHELLS and depth < 3:
        for position, argument in enumerate(arguments[:-1]):
            if argument.startswith("-") and not argument.startswith("--") and "c" in argument:
                return check_command(arguments[position + 1], depth + 1)

    return None


def check_command(command, depth=0):
    for words in segments(tokenize(command)):
        reason = check_segment(words, depth)
        if reason:
            return reason
    return None


def extract_command(payload):
    if payload.get("tool_name") not in SHELL_TOOLS:
        return None

    arguments = payload.get("tool_input")
    command = arguments.get("command") if isinstance(arguments, dict) else None
    return command if isinstance(command, str) else None


def main():
    try:
        command = extract_command(json.load(sys.stdin))
        reason = check_command(command) if command else None
    except (ValueError, AttributeError, TypeError):
        return 0

    if reason:
        json.dump({
            "hookSpecificOutput": {
                "hookEventName": "PreToolUse",
                "permissionDecision": "deny",
                "permissionDecisionReason": reason,
            },
        }, sys.stdout)
    return 0


if __name__ == "__main__":
    sys.exit(main())
