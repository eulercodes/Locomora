# Security Policy

## Supported versions

Locomora is pre-1.0. Only the latest release receives fixes.

## Reporting a vulnerability

Please do **not** open a public issue for security problems.

Use GitHub's private vulnerability reporting: open the **Security** tab of this repository and
choose **Report a vulnerability**. If that is unavailable, contact the maintainers at the address
listed in the repository profile.

Include the affected version, a description, and steps to reproduce. We aim to acknowledge reports
within 7 days. Because this is a volunteer research project, we cannot promise fix timelines, but
we will keep you informed.

## Scope

In scope: memory-safety or parsing bugs in the core library, CLI, or bindings; unsafe handling of
files supplied by users (configuration and dataset import); problems in the release workflow
that could affect distributed binaries.

Out of scope: results of simulations being scientifically wrong (please open a normal issue), and
the use of the software for purposes it is not intended for (see
[docs/DATA_ETHICS.md](docs/DATA_ETHICS.md)).
