# Security policy

## Reporting a vulnerability

Please report security problems **privately** through GitHub security advisories:
open the repository's **Security** tab and choose **Report a vulnerability**.
Do not open a public issue or pull request for a vulnerability.

Include what you found, how to reproduce it (firmware version or commit, hardware) and the
impact you see. Never include real calendar links, Wi-Fi details or coordinates in a report;
use placeholders.

This is a small hobby-scale project. Reports are handled on a best-effort basis; there is no
guaranteed response time.

## Scope

The firmware keeps its configuration (Wi-Fi details, calendar links, location) in the device's
flash and does not log it over serial. Anything that exposes those values, weakens the TLS
checks (the embedded root certificates are in `include/certs/`), or lets untrusted input
crash the calendar and provisioning parsers is in scope.

## If you committed a secret by mistake

Treat it as leaked: revoke or regenerate the calendar link or password first, then remove it
from the repository history.
