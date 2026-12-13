# Brütal Legend NX research

Read [HANDOFF.md](HANDOFF.md) first. Use the linked evidence for the current
question. The architecture and roadmap remain authoritative for project scope.

* Stay on `research/switch-horizon-feasibility`. Preserve the other worktrees,
  local SDK edits and checkpoints. Never infer the active SDK from timestamps.
* Keep all runs and dependency checkouts outside this repository. Only original
  synthetic tests, reviewable source patches and sanitized findings belong here.
  Never stage title inputs, generated title code, SDK trees, raw logs, local
  paths, credentials, private manifests, archives or device dumps.
* Run the focused checks in the handoff and `python3 tools/check_public_tree.py`
  against the staged index before publication. Review every outgoing commit
  independently. Stop on unexpected files, divergent history or failed checks.
  Use only a normal fast-forward push of the named research branch.
* Original title execution remains NO-GO. Do not start a build, device run,
  trace acquisition or new milestone without explicit scope for that action.
