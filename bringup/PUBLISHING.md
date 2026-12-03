# Commit and publish from the main LineageOS directory

The Android checkout contains separate Git repositories, including manual
device/kernel/vendor checkouts that `repo forall` may not cover.

After reviewing your changes, preview the eleven configured repositories:

```sh
python3 device/samsung/degaswifi/bringup/publish_changes.py
```

To commit and push from `/home/the-anomalist/LineageOS`:

```sh
python3 device/samsung/degaswifi/bringup/publish_changes.py --commit --push --create-missing-forks --message "degaswifi: save reviewed bring-up changes"
```

The exact trailer on new commits is:

```text
Signed-off-by: The Anomalist <163763255+The-Anomalist@users.noreply.github.com>
```

This is a DCO sign-off, not a cryptographic GPG/SSH signature.

## Prerequisites and scope

- Install GitHub CLI (`gh`) and authenticate interactively with `gh auth login`
  as `The-Anomalist` before publishing. The helper never reads or prints tokens.
- `publish_projects.json` maps local directories to the actual account's
  kernel/device/vendor/Marvell/native forks. Other platform forks use conventional
  names; change that mapping if you already keep private forks under other names.
- `--create-missing-forks` explicitly permits creating missing platform forks
  from their listed LineageOS upstreams. Without it, missing forks stop the run.
  Fork creation uses `--remote=false` and does not alter `origin` or `upstream`.
- New untracked source files are **not automatically staged**. Stage intended
  additions explicitly first, e.g. `git -C device/samsung/degaswifi add path`.
  Historical `.bak`/`.pre-*` files, generated files and logs are left untouched.
- Modified tracked files and explicitly staged new source files are committed
  with the requested sign-off. Stage intentional deletions/renames manually.
- Historical framework/Telecomm test-directory moves are outside this allowlist.
- Existing commits after each configured review base must already have the
  requested sign-off. The helper does not rewrite or amend history.
- All push destinations are explicit `The-Anomalist` URLs. Every push is
  preflighted with `git push --dry-run`; no force-push is used.
- GitHub must accept each branch as a normal fast-forward/new-branch push.
  Diverged history requires manual review, not a forced overwrite.
- Git cannot make eleven repository pushes atomic. A later network failure can
  leave some repositories pushed and others pending; re-running resumes normal
  fast-forward pushes without rewriting commits.

The helper does not flash images or certify runtime stability. See
`../STABILITY.md` for the known radio-unload failure and remaining test coverage.
