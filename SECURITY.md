# Security Policy

## 🔒 Supported versions

Security updates are provided for the following versions:

| Version | Supported          |
| ------- | ------------------ |
| 1.8.x   | :white_check_mark: |
| < 1.8.0 | :x:                |

---

## 🛡️ Reporting a vulnerability

If you discover a security vulnerability in Zalos, **please do not open a public GitHub issue.**

Report it privately through **GitHub Private Vulnerability Reporting** on the repository's *Security* tab:
https://github.com/cpfriend1721994/zalos/security/advisories/new

Please include:

- A description of the issue and how it can be triggered.
- A proof of concept or reproducible steps, if possible.
- Your assessment of the impact.

We aim to acknowledge reports within 48 hours and will coordinate a disclosure timeline with you once a fix is
available.

---

## 🔑 Scope

Zalos handles personal messages and local data. Issues that are in scope include memory-safety problems,
mishandling of local credentials or message data, and anything that could expose a user's data to another party.
Zalos has no servers of its own. Your session and local message database stay on your machine. The app connects to Zalo's servers, to GitHub to check for updates, to OpenStreetMap for location previews, and to Google only when you agree to translate a message.
