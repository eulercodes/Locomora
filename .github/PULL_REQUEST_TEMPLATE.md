## What and why

<!-- What does this change, and why is it needed? Link the issue: Fixes #123 -->

## Checklist

- [ ] Tests added or updated (a bug fix has a test that fails without the fix)
- [ ] `ctest` passes locally (`core-only` or `dev` preset)
- [ ] `clang-format` 18.1.8 applied to changed C++ files
- [ ] Generated data stays reproducible from `(config, seed)`: no `<random>` distributions, `rand()`, wall-clock time or unordered iteration order in generation code
- [ ] `CHANGELOG.md` updated under `Unreleased` (user-visible changes)
- [ ] Documentation updated where behavior changed
- [ ] No recordings of real people committed, and no diagnostic claims added

## Notes for reviewers

<!-- Anything that needs special attention: trade-offs, follow-ups, platforms you could not test. -->
