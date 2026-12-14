@CHANGES@

## Downloads

- [FreeBSD 15.x package for amd64, starting with 15.1](https://github.com/@REPOSITORY@/releases/download/@TAG@/@freebsd15@)
- [FreeBSD 14.x package for amd64, starting with 14.4](https://github.com/@REPOSITORY@/releases/download/@TAG@/@freebsd14@)
- [OpenBSD 8.0 package for amd64 built with the OpenBSD ports infrastructure](https://github.com/@REPOSITORY@/releases/download/@TAG@/@openbsd@)
- [Linux Flatpak for x86_64](https://github.com/@REPOSITORY@/releases/download/@TAG@/@flatpak@)
- [Windows 10 version 1903 or later and Windows 11, x64 installer](https://github.com/@REPOSITORY@/releases/download/@TAG@/@windows@)
- [macOS 15 or later, universal disk image for Apple silicon and Intel](https://github.com/@REPOSITORY@/releases/download/@TAG@/@macos@)
- [Installation, platform requirements, and first-launch instructions](https://github.com/@REPOSITORY@/blob/@TAG@/README.md#install)

American English spelling and thesaurus lookups work offline. The FreeBSD package manager installs the required dictionaries. OpenBSD, Linux, Windows and macOS downloads include them. Companion source archives provide the sources used to build the Linux Flatpak and the third-party libraries and dictionaries distributed with the Windows and macOS installers. Source archives ending in numbered parts can be joined in numeric order before extraction.

For Linux, [set up Flatpak and Flathub](https://github.com/@REPOSITORY@/blob/@TAG@/README.md#install-on-linux). In a terminal in the folder containing the downloaded bundle, run `flatpak install --user --bundle ./@flatpak@` as your regular account. Open Pretty Writer™ from the applications menu or run `flatpak run org.thecrumbs.PrettyWriter`.

## Verify a download

GitHub signs a record of the files it built. [Compare your download with the published checksum](https://github.com/@REPOSITORY@/blob/@TAG@/README.md#verify-a-download). If you have the GitHub command-line program (`gh`), open a terminal in your download folder and run the one command below that names your download.

```sh
gh attestation verify @freebsd15@ --repo @REPOSITORY@
gh attestation verify @freebsd14@ --repo @REPOSITORY@
gh attestation verify @openbsd@ --repo @REPOSITORY@
gh attestation verify @flatpak@ --repo @REPOSITORY@
gh attestation verify @windows@ --repo @REPOSITORY@
gh attestation verify @macos@ --repo @REPOSITORY@
```

The assets include the signed build record and a SHA-256 checksum list. Windows may show a SmartScreen notice. The Mac app has an ad-hoc signature and macOS may ask for approval on first launch.

## License and warranty

Pretty Writer™ is distributed under GNU GPL-3.0-only. The Pretty Text v2 specification is distributed under CC BY 4.0. [Software license](https://github.com/@REPOSITORY@/blob/@TAG@/LICENSE)

**Disclaimer of warranty and liability**

Pretty Writer™ is provided free of charge, as is, without warranty of any kind. The software may contain defects that result in data loss, file corruption, or other damage. Users are responsible for maintaining independent backups of their manuscripts. To the fullest extent permitted by applicable law, the copyright holder accepts no liability for damages arising from the use of Pretty Writer™.

**Pretty Writer™**\
Copyright © 2026 Alfredo Llaquet-Alsina.

The software license does not grant permission to use the Pretty Writer™ name or logo as branding for derivative products. All trademark rights are reserved to the extent permitted by law.

Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**.
