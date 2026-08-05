# Contributing to Project Aria Timecode Bridge

We want to make contributing to this project as easy and transparent as
possible.

## Our Development Process

The Timecode Bridge firmware is developed inside Meta's internal monorepo and
mirrored to GitHub. Public commits on this repo are exported from that internal
source of truth; changes accepted via GitHub pull requests are imported back
into the internal repo, and the resulting internal commit is what lands.

The `main` branch on GitHub always reflects the latest exported snapshot.

## Pull Requests

We actively welcome your pull requests.

1. Fork the repo and create your branch from `main`.
2. Initialize submodules (`git submodule update --init --recursive`) so the
   `x-cube-subg2` SDK is available under `external/`.
3. If you've added code that should be tested, add tests.
4. If you've changed APIs, update the documentation.
5. Ensure the firmware builds cleanly with `arm-none-eabi-gcc` (see
   [`README.md`](README.md)); the GitHub Actions workflow at
   `.github/workflows/build.yml` runs the same build on every PR.
6. Make sure your code lints (run `clang-format -i` against the changed files,
   using the project's style rules described below).
7. If you haven't already, complete the Contributor License Agreement ("CLA").

## Contributor License Agreement ("CLA")

In order to accept your pull request, we need you to submit a CLA. You only need
to do this once to work on any of Meta's open source projects.

Complete your CLA here: <https://code.facebook.com/cla>

## Issues

We use GitHub issues to track public bugs. Please ensure your description is
clear and has sufficient instructions to be able to reproduce the issue.

Meta has a [bounty program](https://bugbounty.meta.com/) for the safe
disclosure of security bugs. In those cases, please go through the process
outlined on that page and do not file a public issue.

## Coding Style

The firmware follows a simple, consistent C style throughout:

* 4 spaces for indentation, no tabs
* 100-character soft line limit
* Braces on the next line for function definitions, same line for control
  statements (K&R with 4-space indent)
* Header guards use `#ifndef _NAME_H_` / `#define _NAME_H_` / `#endif`
* `snake_case` for functions and locals, `UPPER_SNAKE_CASE` for macros,
  `TypeName_t` suffix for typedefs
* Prefer explicit-width types (`uint8_t`, `int32_t`, `uint64_t`) over `int`
  / `long` at ABI or hardware boundaries
* Comment only genuinely non-obvious invariants (hardware constraints,
  init-order dependencies, register-level side effects); let names and
  structure explain the rest
* No trailing whitespace; every file ends with a newline

Match the style of surrounding code when in doubt.

## License

By contributing to Project Aria Timecode Bridge, you agree that your
contributions will be licensed under the LICENSE file in the root directory of
this source tree.
