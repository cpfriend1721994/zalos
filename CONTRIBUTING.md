# Contributing to Zalos

Thank you for your interest in contributing to **Zalos**! Contributions from the community are welcome.

---

## 📜 Code of Conduct

Please review our [Code of Conduct](CODE_OF_CONDUCT.md). By participating in this project, you agree to abide by
its terms.

---

## 🛠️ Development setup

Builds and tests run inside containers, so you do not install a toolchain on your host. This keeps results
reproducible across distributions.

You need:
- Git
- Docker or Podman, with the Compose plugin (`docker compose` or `podman compose`)

```bash
git clone https://github.com/cpfriend1721994/zalos.git
cd zalos
```

Run all builds and tests through Compose. Do not run `cmake`, `make`, `ctest` or the app binary on your host.

```bash
docker compose run --rm build       # compile the app and the tests
docker compose run --rm test        # run every unit and system test suite
docker compose run --rm gui-check   # start the interface headless and check it loads
```

Replace `docker` with `podman` if you use Podman.

---

## 🚀 How to contribute

### Reporting bugs
Before filing an issue, search the existing GitHub issues. The bug report template asks for:

- Zalos version, package type (AppImage, `.deb`, `.rpm`, Snap, Nix or source) and how you installed it.
- Operating system, desktop environment and display server (Wayland or X11, from `echo $XDG_SESSION_TYPE`).
- Steps to reproduce, and the output of `zalos --debug` (see the template for the exact steps).
- Never attach your session file, phone number, passwords or private messages.

### Suggesting features
Open a feature request issue. Describe the problem you want solved, and how you imagine it working. Say whether it
depends on Zalo features that the official app already has.

### Submitting pull requests

1. **Discuss large changes first.** For a new feature or a change to behaviour, open an issue before you write code,
   so the approach can be agreed.

2. **Fork the repository and create a feature branch:**
   ```bash
   git checkout -b feat/your-feature-name
   ```

3. **Keep the change focused.** One topic per pull request. Do not mix unrelated refactors into it.

4. **Write the code to the project rules** (see [Coding guidelines](#-coding-guidelines) below).

5. **Add or update tests** when you add or change behaviour. Tests live in `tests/` (app and system tests) and
   `engines/zcall-cpp/tests/` (call engine). Use neutral synthetic data only: no real chats, contacts, phone
   numbers or credentials.

6. **Run the checks in containers, and fix every failure before you open the pull request:**
   ```bash
   docker compose run --rm build
   docker compose run --rm test
   docker compose run --rm build-ubuntu
   docker compose run --rm gui-check
   ```
   `build-ubuntu` builds a Debug tree against the Ubuntu 24.04 libraries and runs its own `ctest`.
   If a test fails, run only that test first, until it passes. Then run the full `test` service again. Include the
   test output in the pull request if the failure was not obvious.

7. **Build the AppImage when your change touches packaging, dependencies or the bundled Qt:**
   ```bash
   docker compose run --rm package-appimage
   ```
   The file is written to `dist/`. It is not needed for ordinary code changes.

8. **Test the feature by hand** in the app you built. Say in the pull request what you tried, and what you could not
   test (for example, a call with a real contact). Do not claim a feature works if you did not run it.

9. **Use [Conventional Commits](https://www.conventionalcommits.org/) in English:**
   ```text
   feat: add media player controls
   fix: handle fractional scaling on the Wayland titlebar
   docs: update the installation guide
   ```
   Use the same format for the pull request title.

10. **Push to your fork and open a pull request** against `main`. Fill in every section of the pull request template,
    including the checklist.

A maintainer reviews the pull request. Please answer review comments in the same pull request and push new commits
to the same branch.

---

## 📐 Coding guidelines

The source layout and the reason behind the main design decisions are in [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

- **C++:** C++20 (`CMAKE_CXX_STANDARD 20`), Qt 6.8 or newer. Use RAII for resource management. Keep logic out of the
  presentation layer and expose data to QML through `Q_PROPERTY` and item models. Move heavy work off the UI thread.
- **QML:** declarative bindings and responsive layouts. Keep logic out of `.qml` files where a C++ model can hold it.
  Every component must support both light and dark themes. Use typed `required property` declarations rather than
  untyped `modelData`.
- **Language:** end-user UI strings must be in **Vietnamese (Tiếng Việt)** with an English fallback. In QML use
  `I18n.t("Tiếng Việt", "English")`; in C++ use `L("Tiếng Việt", "English")`. Code, commit messages, docs and
  pull-request discussions must be in **English**.
- **No internal terms in the UI.** Do not show words such as "API", "token", "E2EE", "Wayland", "PipeWire" or raw
  error codes to users. Route errors through `ZaloClient::friendlyError()`.
- **No explanatory comments in code.** Put the reason for a decision in the commit message or the pull request
  description. Licence headers, `#include`, `#pragma`, `// NOLINT` and `TODO` / `FIXME` markers are allowed.
- **No mock data in the app.** Models start empty and fill only from the live session or the user's actions.
- **Honest features.** If a feature cannot be verified or is not implemented, show honest feedback in the UI, and say
  so in the documentation. Never simulate success.
