#!/usr/bin/env python3
"""Commit reviewed repositories with DCO sign-off, then optionally push to forks.

Default: local preview only. This never rewrites history, force-pushes, changes
remotes, or reads credentials. GitHub CLI handles authentication when pushing.
New untracked files require explicit git add; historical backups stay untouched.
"""
from pathlib import Path
import argparse
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[4]
CONFIG = json.loads(Path(__file__).with_name("publish_projects.json").read_text())
IDENTITY = ["-c", "user.name=" + CONFIG["name"],
            "-c", "user.email=" + CONFIG["email"]]
TRAILER = "Signed-off-by: {name} <{email}>".format(**CONFIG)


def run(args, cwd=None, check=True):
    result = subprocess.run(args, cwd=cwd, capture_output=True, text=True,
                            env=dict(os.environ, GIT_TERMINAL_PROMPT="0"))
    if check and result.returncode:
        raise RuntimeError("Command failed: {0}\n{1}{2}".format(
            " ".join(args), result.stdout, result.stderr))
    return result


def git(repo, *args, check=True):
    return run(["git", *args], cwd=repo, check=check).stdout


def names(repo, *args):
    return [name for name in git(repo, *args, "-z").split("\0") if name]


def reject_scratch(paths):
    for path in paths:
        lowered = path.lower()
        parts = Path(path).parts
        if (Path(path).is_absolute() or ".." in parts or
                any(part in lowered for part in
                    (".pre-", ".pre_", ".bak", ".backup", ".degas-backup",
                     "__pycache__", "last_kmsg", "id_rsa", "credentials")) or
                lowered.endswith((".pyc", ".pk8", ".pem", ".key", ".log"))):
            raise ValueError("Refusing to commit a backup/generated/sensitive path: " + path)


def changes_to_commit(repo):
    staged = names(repo, "diff", "--cached", "--name-only")
    modified = names(repo, "diff", "--name-only", "--diff-filter=M")
    unstaged = names(repo, "diff", "--name-only")
    other = set(unstaged) - set(modified)
    if other:
        raise ValueError("Stage intentional deletions/renames/type changes manually first: " +
                         ", ".join(sorted(other)))
    reject_scratch(staged + modified)
    return staged, modified


def validate_signoffs(repo, base):
    if run(["git", "merge-base", "--is-ancestor", base, "HEAD"],
           cwd=repo, check=False).returncode:
        raise ValueError("Configured review base is not an ancestor: " + str(repo))
    commits = git(repo, "rev-list", base + "..HEAD").splitlines()
    for commit in commits:
        message = git(repo, "show", "-s", "--format=%B", commit)
        if TRAILER not in message.splitlines():
            raise ValueError("Missing requested Signed-off-by in " +
                             str(repo) + " commit " + commit)
    return commits


def commit_project(repo, message):
    staged, modified = changes_to_commit(repo)
    if modified:
        git(repo, "add", "--", *modified)
    if staged or modified:
        result = run(["git", *IDENTITY, "commit", "--signoff", "-m", message], cwd=repo)
        print(result.stdout.strip())


def ensure_forks(projects, create_missing):
    if not shutil.which("gh"):
        raise ValueError("Install GitHub CLI (gh), then run: gh auth login")
    actor = run(["gh", "api", "user", "--jq", ".login"]).stdout.strip()
    if actor.lower() != CONFIG["owner"].lower():
        raise ValueError("Authenticate gh as " + CONFIG["owner"] + ", not " + actor)
    for project in projects:
        target = CONFIG["owner"] + "/" + project["github"]
        result = run(["gh", "api", "repos/" + target], check=False)
        if result.returncode:
            if "404" not in result.stderr:
                raise ValueError("Cannot check " + target + ": " + result.stderr)
            if not create_missing or not project.get("upstream"):
                raise ValueError("Missing/inaccessible fork " + target +
                                 "; create it or review publish_projects.json")
            run(["gh", "repo", "fork", project["upstream"], "--fork-name",
                 project["github"], "--clone=false", "--remote=false"])
            result = run(["gh", "api", "repos/" + target])
        info = json.loads(result.stdout)
        if info["full_name"].lower() != target.lower() or info.get("archived"):
            raise ValueError("Unexpected or archived push destination: " + target)
        if not info.get("permissions", {}).get("push"):
            raise ValueError("No push permission for " + target)


def push_command(project, dry_run):
    # Explicit URL: never retarget origin/upstream or rely on their destinations.
    command = ["git", "-c", "credential.helper=",
               "-c", "credential.helper=!gh auth git-credential", "push"]
    if dry_run:
        command.append("--dry-run")
    command.extend([
        "https://github.com/" + CONFIG["owner"] + "/" + project["github"] + ".git",
        project["head"] + ":refs/heads/" + project["branch"],
    ])
    return command


def push_projects(projects):
    # Catch missing access and non-fast-forward updates before the first push.
    # Cross-repository pushes cannot be atomic; a later network failure can still
    # leave a partial push. Re-running safely resumes normal fast-forward pushes.
    for project in projects:
        run(push_command(project, True), cwd=ROOT / project["path"])
    for project in projects:
        result = run(push_command(project, False), cwd=ROOT / project["path"])
        print(project["path"] + ": " + result.stdout.strip() + result.stderr.strip())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--commit", action="store_true",
                        help="commit modified tracked and explicitly staged source files")
    parser.add_argument("--push", action="store_true", help="push to the configured GitHub forks")
    parser.add_argument("--create-missing-forks", action="store_true",
                        help="explicitly allow gh to fork missing platform projects")
    parser.add_argument("--message", default="degaswifi: save reviewed bring-up changes")
    args = parser.parse_args()
    if args.create_missing_forks and not args.push:
        parser.error("--create-missing-forks requires --push")
    if not (ROOT / ".repo").is_dir():
        raise ValueError("Cannot locate the main LineageOS checkout")
    projects = [dict(project) for project in CONFIG["projects"]]
    for project in projects:
        repo = ROOT / project["path"]
        if Path(git(repo, "rev-parse", "--show-toplevel").strip()).resolve() != repo.resolve():
            raise ValueError("Wrong repository root: " + str(repo))
        project["branch"] = git(repo, "branch", "--show-current").strip()
        if not project["branch"]:
            raise ValueError("Detached HEAD; select a branch first: " + str(repo))
        run(["git", "check-ref-format", "--branch", project["branch"]], cwd=repo)
        staged, modified = changes_to_commit(repo)
        count = len(validate_signoffs(repo, project["base"]))
        untracked = names(repo, "ls-files", "--others", "--exclude-standard")
        print("{0}: {1} signed commits, {2} changed/staged, {3} untracked left untouched -> "
              "{4}/{5}:{6}".format(
                  project["path"], count, len(set(staged + modified)), len(untracked),
                  CONFIG["owner"], project["github"], project["branch"]))
    if args.push:
        # Remote readiness before making additional local commits.
        ensure_forks(projects, args.create_missing_forks)
    for project in projects:
        repo = ROOT / project["path"]
        if args.commit:
            commit_project(repo, args.message)
        elif args.push and git(repo, "status", "--porcelain", "--untracked-files=no").strip():
            raise ValueError("Tracked changes remain; use --commit after review: " + str(repo))
        project["head"] = git(repo, "rev-parse", "HEAD").strip()
        validate_signoffs(repo, project["base"])
    if args.push:
        push_projects(projects)
    elif not args.commit:
        print("Preview only: no commits, fork creation, remote changes or pushes.")
    else:
        print("Local signed commits complete; nothing pushed.")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (RuntimeError, ValueError, KeyError, OSError) as error:
        sys.stderr.write("ERROR: " + str(error) + "\n")
        sys.exit(1)
