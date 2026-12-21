#!/usr/bin/env python3
"""Cost Guard: measure Claude Code usage from the session transcripts.

    analyze.py [--project DIR] [--transcripts DIR] [--days N] [--json]

Reads the transcripts Claude Code keeps for the project
(~/.claude/projects/<project path with / as ->/*.jsonl) and reports, per
session and in total:

  - tokens: input, output, cache writes, cache reads (from message.usage);
  - the models that served the turns;
  - compactions (system/compact_boundary): count, trigger, tokens before/after;
  - the startup context: CLAUDE.md / AGENTS.md, rules, MCP servers, skills
    (size in characters, tokens estimated as characters / 4);
  - the hooks' logs, when present: .claude/session-log.md and
    .claude/compaction-logs/.

Only reads; writes nothing.  No price table: costs change, tokens do not.
"""
import argparse
import collections
import datetime as dt
import glob
import json
import os
import re
import sys

CHARS_PER_TOKEN = 4


def project_key(path):
    """Claude Code's directory name for a project: every / and . becomes -."""
    return re.sub(r"[^A-Za-z0-9]", "-", os.path.abspath(path))


def parse_ts(value):
    if not value:
        return None
    try:
        return dt.datetime.fromisoformat(value.replace("Z", "+00:00"))
    except ValueError:
        return None


def read_session(path):
    s = {
        "file": os.path.basename(path), "turns": 0, "input": 0, "output": 0,
        "cache_write": 0, "cache_read": 0, "thinking": 0,
        "models": collections.Counter(), "compactions": [], "first": None,
        "last": None, "user_prompts": 0, "tools": collections.Counter(),
    }
    seen = set()
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            try:
                d = json.loads(line)
            except ValueError:
                continue
            ts = parse_ts(d.get("timestamp"))
            if ts:
                s["first"] = min(s["first"], ts) if s["first"] else ts
                s["last"] = max(s["last"], ts) if s["last"] else ts
            kind = d.get("type")
            if kind == "system" and d.get("subtype") == "compact_boundary":
                m = d.get("compactMetadata") or {}
                s["compactions"].append({"trigger": m.get("trigger"),
                                         "pre": m.get("preTokens") or 0,
                                         "post": m.get("postTokens") or 0})
            elif kind == "user" and not d.get("isMeta") and not d.get("toolUseResult"):
                content = (d.get("message") or {}).get("content")
                if isinstance(content, str) or (
                        isinstance(content, list)
                        and any(isinstance(c, dict) and c.get("type") == "text" for c in content)):
                    s["user_prompts"] += 1
            elif kind == "assistant":
                msg = d.get("message") or {}
                for c in msg.get("content") or []:
                    if isinstance(c, dict) and c.get("type") == "tool_use":
                        s["tools"][c.get("name", "?")] += 1
                u = msg.get("usage")
                # one API response is written once per content block: count it once
                key = msg.get("id") or d.get("uuid")
                if not u or key in seen:
                    continue
                seen.add(key)
                s["turns"] += 1
                s["input"] += u.get("input_tokens") or 0
                s["output"] += u.get("output_tokens") or 0
                s["cache_write"] += u.get("cache_creation_input_tokens") or 0
                s["cache_read"] += u.get("cache_read_input_tokens") or 0
                s["thinking"] += (u.get("output_tokens_details") or {}).get("thinking_tokens") or 0
                if msg.get("model") and not msg["model"].startswith("<"):
                    s["models"][msg["model"]] += 1
    return s


def file_tokens(path):
    try:
        with open(path, encoding="utf-8", errors="replace") as fh:
            return len(fh.read()) // CHARS_PER_TOKEN
    except OSError:
        return 0


def startup_context(project):
    """What the project loads into every session, estimated in tokens."""
    out = []
    for name in ("CLAUDE.md", "AGENTS.md", ".claude/CLAUDE.md", "CLAUDE.local.md"):
        p = os.path.join(project, name)
        if os.path.isfile(p):
            out.append((name, file_tokens(p)))
    for p in sorted(glob.glob(os.path.join(project, ".claude/rules/**/*.md"), recursive=True)):
        out.append((os.path.relpath(p, project), file_tokens(p)))
    mcp = []
    for name in (".mcp.json", ".claude/settings.json", ".claude/settings.local.json"):
        p = os.path.join(project, name)
        try:
            with open(p, encoding="utf-8") as fh:
                mcp += list((json.load(fh).get("mcpServers") or {}).keys())
        except (OSError, ValueError, AttributeError):
            pass
    # A skill costs its frontmatter description up front; its body only when used.
    skills = []
    for p in sorted(glob.glob(os.path.join(project, "**/skills/*/SKILL.md"), recursive=True)):
        if "/node_modules/" in p:
            continue
        with open(p, encoding="utf-8", errors="replace") as fh:
            text = fh.read()
        m = re.search(r"^description:\s*(.+)$", text, re.M)
        skills.append((os.path.relpath(p, project), len(m.group(1)) // CHARS_PER_TOKEN if m else 0,
                       len(text) // CHARS_PER_TOKEN))
    return out, sorted(set(mcp)), skills


def hook_logs(project):
    log = os.path.join(project, ".claude/session-log.md")
    sessions = 0
    reasons = collections.Counter()
    if os.path.isfile(log):
        with open(log, encoding="utf-8", errors="replace") as fh:
            for line in fh:
                m = re.match(r"^- .*reason=(\S+)", line)
                if m:
                    sessions += 1
                    reasons[m.group(1)] += 1
    comp = len(glob.glob(os.path.join(project, ".claude/compaction-logs/*.md")))
    return {"session_log_entries": sessions, "end_reasons": dict(reasons),
            "compaction_log_files": comp}


def fmt(n):
    return "{:,}".format(int(n)).replace(",", ".")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--project", default=os.getcwd())
    ap.add_argument("--transcripts", help="directory of *.jsonl (default: ~/.claude/projects/<project>)")
    ap.add_argument("--days", type=int, default=30, help="only sessions active in the last N days (0: all)")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    project = os.path.abspath(args.project)
    tdir = args.transcripts or os.path.join(
        os.path.expanduser(os.environ.get("CLAUDE_CONFIG_DIR", "~/.claude")), "projects",
        project_key(project))
    files = sorted(glob.glob(os.path.join(tdir, "*.jsonl")))
    now = dt.datetime.now(dt.timezone.utc)
    sessions = []
    for f in files:
        s = read_session(f)
        if args.days and s["last"] and (now - s["last"]).days > args.days:
            continue
        if s["turns"]:
            sessions.append(s)

    total = collections.Counter()
    models = collections.Counter()
    tools = collections.Counter()
    comps = []
    hours = 0.0
    for s in sessions:
        for k in ("turns", "input", "output", "cache_write", "cache_read", "thinking", "user_prompts"):
            total[k] += s[k]
        models.update(s["models"])
        tools.update(s["tools"])
        comps += s["compactions"]
        if s["first"] and s["last"]:
            hours += (s["last"] - s["first"]).total_seconds() / 3600
    ctx, mcp, skills = startup_context(project)
    span_days = max(1, args.days) if args.days else None
    if sessions and not span_days:
        firsts = [s["first"] for s in sessions if s["first"]]
        span_days = max(1, (now - min(firsts)).days) if firsts else 1

    report = {
        "project": project, "transcripts": tdir, "sessions": len(sessions),
        "window_days": span_days, "hours_active": round(hours, 1),
        "tokens": dict(total), "models": dict(models),
        "top_tools": tools.most_common(10),
        "compactions": {"count": len(comps),
                        "auto": sum(1 for c in comps if c["trigger"] == "auto"),
                        "avg_pre_tokens": int(sum(c["pre"] for c in comps) / len(comps)) if comps else 0,
                        "avg_post_tokens": int(sum(c["post"] for c in comps) / len(comps)) if comps else 0},
        "startup_context": {"files": ctx, "mcp_servers": mcp,
                            "skills": [{"path": p, "description_tokens": d, "body_tokens": b}
                                       for p, d, b in skills]},
        "hook_logs": hook_logs(project),
    }
    if args.json:
        json.dump(report, sys.stdout, indent=1, default=str)
        print()
        return 0

    t = total
    billed_in = t["input"] + t["cache_write"] + t["cache_read"]
    print("Cost Guard: medições")
    print("====================")
    print("Transcripts:   %s" % tdir)
    print("Sessões:       %d (janela de %s dias), %.1f h ativas" % (len(sessions), span_days or "?", hours))
    if not sessions:
        print("Nenhum transcript com uso encontrado.")
        return 0
    print("Turnos da API: %s   prompts do usuário: %s" % (fmt(t["turns"]), fmt(t["user_prompts"])))
    print("Tokens:")
    print("  entrada sem cache: %s" % fmt(t["input"]))
    print("  escrita de cache:  %s" % fmt(t["cache_write"]))
    print("  leitura de cache:  %s (%.0f%% da entrada)" % (
        fmt(t["cache_read"]), 100.0 * t["cache_read"] / billed_in if billed_in else 0))
    print("  saída:             %s (raciocínio: %s)" % (fmt(t["output"]), fmt(t["thinking"])))
    print("  por sessão:        %s de entrada, %s de saída" % (
        fmt(billed_in / len(sessions)), fmt(t["output"] / len(sessions))))
    print("Modelos:       " + ", ".join("%s (%d)" % kv for kv in models.most_common()))
    print("Ferramentas:   " + ", ".join("%s %d" % kv for kv in tools.most_common(8)))
    c = report["compactions"]
    print("Compactações:  %d (%d automáticas), %.1f por sessão; média %s -> %s tokens" % (
        c["count"], c["auto"], c["count"] / len(sessions), fmt(c["avg_pre_tokens"]), fmt(c["avg_post_tokens"])))
    print("Contexto inicial:")
    for name, tok in ctx:
        print("  %-40s ~%s tokens" % (name, fmt(tok)))
    print("  servidores MCP do projeto: %d %s" % (len(mcp), ", ".join(mcp)))
    print("  skills do projeto: %d (descrições ~%s tokens; corpos ~%s tokens, só quando usadas)" % (
        len(skills), fmt(sum(d for _, d, _ in skills)), fmt(sum(b for _, _, b in skills))))
    h = report["hook_logs"]
    print("Logs dos hooks: session-log %d entradas %s; compaction-logs %d arquivos" % (
        h["session_log_entries"], h["end_reasons"] or "", h["compaction_log_files"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
