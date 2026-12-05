## Git Workflow and Repository Awareness

### Repository Detection Protocol

Use the session's branch, remote, and status checks; inspect their roles rather
than assuming `origin` is a fork or that an `upstream` remote exists.

### Git Operation Rules

- `origin` is the private fork and the push destination; `upstream` is the
  upstream project and is only fetched and merged from. Verify the URLs before a push.
- Work and comparisons target `develop`.
- No assistant co-author or generated-by trailers.

### Branch Naming Convention

Use `<type>/<short-description>`, where type is `feat`, `fix`, `refactor`,
`docs`, `test`, `chore`, or `perf`.

### Commit Message Format

Use `<type>: <short summary>` (summary at most 50 characters), with an optional
body containing relevant facts and verification. Types match branch prefixes.

### When to Commit

Commit when the human asks for it. Do not commit experiments, failed builds, or
ignored outputs; inspect status and `.gitignore` before staging, and exclude
unrelated user work.
