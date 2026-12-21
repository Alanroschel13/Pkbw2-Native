#!/usr/bin/env python3
"""Cost Guard hook: record session ends and compactions for the skill.

SessionEnd -> appends a line to <project>/.claude/session-log.md
PreCompact -> writes <project>/.claude/compaction-logs/<date>.md (one line per compaction)

Reads the hook's JSON from stdin.  Never fails the session: any error is
swallowed and the hook exits 0.
"""
import datetime as dt
import json
import os
import sys


def usage_so_far(path):
    """Turns and tokens in the transcript up to now."""
    turns = tin = tout = 0
    seen = set()
    try:
        with open(path, encoding="utf-8", errors="replace") as fh:
            for line in fh:
                if '"usage"' not in line:
                    continue
                try:
                    d = json.loads(line)
                except ValueError:
                    continue
                msg = d.get("message") or {}
                u = msg.get("usage")
                key = msg.get("id") or d.get("uuid")
                if d.get("type") != "assistant" or not u or key in seen:
                    continue
                seen.add(key)
                turns += 1
                tin += sum((u.get(k) or 0) for k in (
                    "input_tokens", "cache_creation_input_tokens", "cache_read_input_tokens"))
                tout += u.get("output_tokens") or 0
    except OSError:
        pass
    return turns, tin, tout


def main():
    try:
        data = json.load(sys.stdin)
    except ValueError:
        return 0
    event = data.get("hook_event_name")
    cwd = data.get("cwd") or os.getcwd()
    base = os.path.join(os.environ.get("CLAUDE_PROJECT_DIR") or cwd, ".claude")
    now = dt.datetime.now().astimezone()
    sid = (data.get("session_id") or "?")[:8]
    turns, tin, tout = usage_so_far(data.get("transcript_path") or "")
    if event == "SessionEnd":
        os.makedirs(base, exist_ok=True)
        path = os.path.join(base, "session-log.md")
        new = not os.path.exists(path)
        with open(path, "a", encoding="utf-8") as fh:
            if new:
                fh.write("# Session log (Cost Guard)\n\n")
            fh.write("- %s session=%s reason=%s turns=%d input_tokens=%d output_tokens=%d\n" % (
                now.isoformat(timespec="seconds"), sid, data.get("reason") or "other",
                turns, tin, tout))
    elif event == "PreCompact":
        d = os.path.join(base, "compaction-logs")
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, now.strftime("%Y-%m-%d") + ".md"), "a", encoding="utf-8") as fh:
            fh.write("- %s session=%s trigger=%s turns=%d input_tokens=%d output_tokens=%d\n" % (
                now.isoformat(timespec="seconds"), sid, data.get("trigger") or "?",
                turns, tin, tout))
    return 0


if __name__ == "__main__":
    try:
        main()
    except Exception:  # a log hook must never break the session
        pass
    sys.exit(0)
