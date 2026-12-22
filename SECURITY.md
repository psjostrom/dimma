# Security

Please report a vulnerability in private, through [GitHub's report form](https://github.com/psjostrom/dimma/security/advisories/new). Do not open a public issue for it. I maintain DIMMA in my spare time, and I will answer as soon as I can.

Only the latest release and `main` get fixes.

These parts matter most:

- the [web installer](https://psjostrom.github.io/dimma/install/), which writes firmware to an FM-1 over USB
- the update path in the firmware, which accepts a package over USB
- the release workflow, which builds and signs the packages

The installer, the update path and the rest of the platform come from [fm1-base](https://github.com/charlesvestal/fm1-base). If you find a fault there, report it here too, and I will pass it on.

A release is built on GitHub from its tag and has signed build provenance. [BUILDING.md](BUILDING.md#publishing-a-release) shows how to check a package that you downloaded.

A sound or a screen that is wrong is a bug. Open an [issue](https://github.com/psjostrom/dimma/issues) for it. [The installer](https://psjostrom.github.io/dimma/install/) can put M-VAVE's own firmware back on an FM-1.
