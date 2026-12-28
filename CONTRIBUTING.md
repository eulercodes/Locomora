# Contributing to Locomora

Thank you for your interest. Locomora is research software, so correctness and reproducibility
matter more than speed of development. Please read this page before opening a pull request.

By participating you agree to follow the [Code of Conduct](CODE_OF_CONDUCT.md).

## Ways to help

- Report bugs and unclear documentation (use the issue templates).
- Suggest features, especially anything that improves **validation against real data**.
- Contribute public gait or IMU datasets that can be used for sim-vs-real comparison, with a
  clear license.
- Review pull requests.

For larger changes, open an issue first so we can agree on the approach.

## Development setup

```bash
cmake --preset core-only      # no Qt needed
cmake --build --preset core-only
ctest --preset core-only
```

With Qt 6.4+ installed, use the `dev` preset instead. See [docs/BUILDING.md](docs/BUILDING.md).

## Rules for changes

1. **Tests.** New behavior needs a test. Bug fixes need a test that fails without the fix.
2. **Determinism.** Anything that affects generated data must be reproducible from
   `(config, seed)`. Do not use `<random>` distributions, `rand()`, wall-clock time or
   unordered-container iteration order in data generation. Use `locomora::Rng`.
3. **Warnings.** The core, CLI and tests build with warnings as errors in CI.
4. **Format.** Run `clang-format -i` (version 18.1.8, `pip install clang-format==18.1.8`) on
   changed C++ files. CI checks it.
5. **No health claims.** Do not describe the software as able to diagnose or screen for disease.
   See [docs/DATA_ETHICS.md](docs/DATA_ETHICS.md).
6. **Data.** Never commit recordings of real people. Only fully synthetic data or data with an
   explicit license and ethics clearance, and then only small samples.
7. **Dependencies.** Prefer none. New dependencies need an issue discussing license (it must be
   compatible with MIT), cross-platform build support and maintenance state.

## Commit and pull request style

- Small, focused pull requests with a description of *why*.
- Imperative commit subjects ("Add kinematic backend registry"), 72 characters or fewer.
- Update [CHANGELOG.md](CHANGELOG.md) under `Unreleased` for user-visible changes.
- Source files start with `// SPDX-License-Identifier: MIT`.

## Licensing of contributions

By submitting a contribution you agree that it is licensed under the [MIT License](LICENSE),
the same as the rest of the project. Do not submit code you do not have the right to license this
way.
