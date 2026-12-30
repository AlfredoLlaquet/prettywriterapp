In this file, the agents must maintain the change history, record the decisions made, keep an up-to-date map of all repository files explaining their purpose, explain the directives to be followed, and document how new decisions translate into new or updated directives and files. This documentation file can grow as much as convenience requires. At the same time, information about old decisions, functionalities, or actions that are no longer applicable and whose interest has become only historic may be erased.

# Pretty Writer™

The latest release is [0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0). Created and directed by Alfredo Llaquet-Alsina. Implemented by ChatGPT.

## Pretty Writer™ 0.11.0 · December 30, 2026

### Cloud storage behavior and file map

Use the same commands and progress windows for Google Drive and Proton Drive. A cloud manuscript has one writer. Ordinary saves do not poll for edits from other computers. Keep the drive authoritative and remove temporary working files when the tab closes and transfers finish. Keep the existing emergency copy and recovery checks when the drive cannot confirm a save.

- `src/qt/cloudprovider.h`, `cloudprovider.cpp` and `cloudlookup.cpp` resolve the account, folder and files. Only the serial transfer worker uses its signed-in provider. Store identifiers in the local `settings.ini` under `cloud/identifiers`. The keys include provider, account, folder and filename. A slash records an absent optional companion. A remembered identifier must match the name and parent after restart. Never include these keys in `Pretty Writer Settings.json`. A drive listing refreshes the in-memory index.
- `cloudgoogle.cpp` and `cloudlogin.cpp` reuse the connection and renew the Google authorization when necessary. Use file identifiers for reads and updates. Combine exact-name searches for unknown files. Google returns the new identifier and version with the upload. The Proton helper accepts several file identifiers for downloads. It accepts a parent folder and a local filename for uploads. Request the new file’s identifier only on creation. A confirmed revision gets a local marker so a later backup request can distinguish it from the version first opened.
- `cloudfiles.cpp` tracks the bytes confirmed for each manuscript and companion and the pictures already present. Snapshot changed files under the local save lock. Upload pictures and companions before the manuscript. A lost reply calls for checking what reached the drive before retrying. `cloudrecovery.cpp` retains the independent checks of recovered files. Never overwrite an original during recovery.
- `cloudstorage.cpp` and `cloudstorage.h` own the queue, connection, progress window, settings transfers and last save on close. A reopen waits through a newer queued save, the final retry and any emergency copy. Canceling the reopen cannot cancel the upload. Warn before opening an older copy after an unconfirmed save. Background transfers leave the editor available. The final shutdown window has no Cancel button.
- `clouddialogs.cpp` handles browsing, replacement, reopening and comparison. `mainwindow.cpp`, `mainwindow.h`, `manuscriptsession.cpp` and `manuscripttabs.cpp` use the open tab across windows and reserve the destination during Save As. `application.cpp` and `workspacestate.cpp` share one progress window while restoring cloud tabs. Preserve the active tab’s caret when a duplicate reference occurs.
- `tests/qt/test-cloudprovider.cpp` and `tests/qt/cloudqueue.h` exercise simulated providers. On a Linux or FreeBSD test desktop, run `make tests/qt/test-cloudprovider` and `./tests/qt/test-cloudprovider`. Keep temporary accounts isolated. Count requests, confirm the saved bytes, check that a canceled reopen cannot interrupt the last save, and verify removal of temporary folders. Check the installed editor with `prettywriter --smoke-test`.
- `README.md` also supplies the offline guide. `src/qt/buildinfo.h` sets the version. [Release notes](packaging/release/changes/0.11.0.md) describe the behavior. The OpenBSD port recipe and checksum correspond to the tagged source.

### Verification on Debian 13

The Debian 13 X11 desktop passed the cloud tests, the main window suite and the application smoke test with the packaged word data and Poppler. A changed manuscript and companion produced two uploads with no folder listing or download. Saving them again unchanged produced no requests. The tests also cover identifier reuse after restart, a moved Google file, waiting for two saves, canceling a download, restoring two windows, an upload without a reply, recovery after refusal and shutdown. The eight release checks passed. Live account authorization, service latency and provider behavior remain untested.

When we started Pretty Writer™ on Debian with two test manuscripts on a simulated drive, the progress window displayed both filenames in sequence. Opening a manuscript that already had a tab caused no second download. A text-only save produced exactly one upload. Reopening during a delayed save showed the upload first and then the download. The reopened tab contained the newest text. On a second launch both manuscripts opened without a single folder listing. The temporary working folders were gone after each exit.

### 0.11.0 publication record

GitHub published [Pretty Writer™ 0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0) from [the tested commit](https://github.com/AlfredoLlaquet/prettywriterapp/commit/dc66a216fb133c257d471e040eab337c27056e67). Both [manuscript regression jobs](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655805402) passed. Independent programs checked all 70 exports. The 30 originals were unchanged. The [installer workflow](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465) built and tested both FreeBSD packages, the OpenBSD port, the Linux Flatpak, the universal macOS disk image and the Windows installer.

GitHub did not assign a machine to the [first Mac packaging job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162959100911). The [first FreeBSD 15.1 Plasma check](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162961697243) timed out while entering an export filename in Breeze Dark. On the same commit, [the test passed in both desktop themes](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162967257004) and [Mac packaging succeeded](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162967256540) with the two original builds.

The [first Apple silicon installation job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162972213412) spent 15 minutes in the queue without running any tests. The [second Apple silicon job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162979220386) and the [Intel job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162972213468) downloaded the same disk image and passed the installation, update and removal checks.

[GitHub verified all 13 files in the immutable release](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465/job/162979518426). We downloaded all six installers separately. Their checksums matched the [published checksums](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/SHA256SUMS). The signed build record identifies the tested source commit and all six installer checksums. The size and checksum of the OpenBSD source archive also match the port’s `distinfo` file.

| Installer | Bytes | SHA-256 |
| --- | ---: | --- |
| [prettywriter-0.11.0-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0-FreeBSD-15-amd64.pkg) | 2,658,138 | `142f605544a505fdac793a29b0ea3006026b44540453652e35ff8a2093a503ab` |
| [prettywriter-0.11.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0-FreeBSD-14-amd64.pkg) | 2,655,035 | `c8301f84335023bf2d9e161404a0983bde4d7395c0bd65e1b07f4880d8fb5470` |
| [prettywriter-0.11.0.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0.tgz) | 8,094,826 | `e5f2e12f99ef5231a5574b6bfea97e76a8f8a1762da74f91027f43aad5d10db7` |
| [PrettyWriter-0.11.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/PrettyWriter-0.11.0-Linux-x86_64.flatpak) | 8,751,144 | `f70a1ea70ab80ada59991e1b0f4e63690a6d18c053e69d1a2a8d0d3ec08ac706` |
| [PrettyWriter-0.11.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/PrettyWriter-0.11.0-Windows-x64-Setup.exe) | 42,352,055 | `65dad6067faaf946500f6f6795c02a0d23cb964e826b80328fb5c520c2d12c31` |
| [PrettyWriter-0.11.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/PrettyWriter-0.11.0-macOS-Universal.dmg) | 46,515,223 | `5f8c32868d720ac12a149db9466139918a6bd41ea501ce414d33c95f9d8844ac` |

## Pretty Writer™ 0.10.0 · December 27, 2026

### Cloud manuscripts and file map

- `src/qt/cloudfiles.cpp` uses a private temporary directory per open manuscript. The account, folder and name identify the drive document. `preferences.cpp`, `application.cpp`, `workspacestate.cpp`, `manuscripttabs.cpp` and `manuscriptsession.cpp` restore the document from that identity. Keep daily counts independent of the temporary name. A local manuscript still uses its ordinary path.
- `clouddialogs.cpp`, `mainwindow.cpp` and `mainwindow.h` in 0.10.0 fetched a second drive copy even when an earlier tab was open. Version 0.11.0 supersedes that behavior. Cloud details shows both locations and the full transfer status. `backupcomparison.cpp` and its header also support a read-only comparison with a new download.
- `cloudstorage.cpp` and `cloudstorage.h` coordinate uploads, server backups, progress, close and recovery. `fileconversion.cpp` releases temporary export files. Wait for the final request and its completion callback, including any later save. Show the operation, location, count and elapsed time during shutdown. Never abandon a transfer because a timer elapsed. `cloudprovider.cpp` checks skipped Proton Drive uploads for identical contents. `cloudgoogle.cpp` limits sign-in separately from transfers.
- `cloudrecovery.cpp` handles folders left by earlier versions and interrupted sessions. Never replay a stale upload over a live manuscript. Verify the account and compare contents. Put different files in a separate recovery folder on the drive and check the downloads. If that fails, make and check ordinary files in Documents or the home folder. Keep the originals if those checks fail. Reject links and unfamiliar directory contents. Record the destination for the next launch if the editor is closing.
- `tests/qt/test-cloudprovider.cpp` and `cloudqueue.h` provide isolated provider tests. Keep all simulated accounts, working folders and fallback destinations inside the fixture. The [release notes](packaging/release/changes/0.10.0.md), `src/qt/buildinfo.h`, the OpenBSD port recipe and checksum, and the cloud and backup sections in the reader guide cover this release.

### Verification before publication

The Debian 13 QEMU desktop passed the cloud, window, storage, manuscript options, writing, conversion and application smoke tests. The simulated drive exercised a lost reply, an upload interrupted by a conflicting edit, a rejected save, a delayed save, an earlier working folder with different files, and a link that prevents removal. Quitting from the File menu during an upload displayed the buttonless progress window. The final edit reached the simulated drive before the process ended. Live account sign-in and network behavior remain unverified.

Run **Manuscript regression tests** and **Publish desktop installers** manually on the same candidate commit. The installer workflow requires a successful manuscript run before it publishes. Check all six packages, library sources, the checksum list and the immutable tag. Record both runs and the tested commit here. The candidate guide supplies the Help shipped inside each installer. The package checks require matching versioned filenames in that guide. Add verified sizes and publication links after release, then advance the default branch without rewriting history.

The build desktops use the signed FreeBSD 14.4 `release_4` and 15.1 `release_1` catalogs in `.github/workflows/check.yml`. The repositories must include matching X11 KWin, Breeze and Plasma workspace packages. Check all three before switching catalogs. Keep the clean installation checks on stock repositories.

For a shutdown test on an isolated desktop, delay a simulated upload, save twice with different text and quit from the File menu before the first transfer ends. Check the drive after the process exits. It must contain both edits. On a refused upload, check the ordinary copy in Documents, then reopen the editor and verify the drive text and the location report.

### 0.10.0 publication record

GitHub published [Pretty Writer™ 0.10.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.10.0) from [the tested commit](https://github.com/AlfredoLlaquet/prettywriterapp/commit/7352c2eea1c3c3427c1488aee72ad6dd7d18b430). Both [manuscript regression jobs](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52171143618) passed, including the independent checks of all 70 exports. All builds and installation tests in the [installer workflow](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52171144061) passed. Clean installation tests included FreeBSD 14.4, 14.5, 15.1 and a separate FreeBSD 15.1 Plasma desktop. The OpenBSD port checksum belongs to the tagged source.

GitHub [published the immutable release and verified all 13 files](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52171144061/job/161346379806). The job then lost its connection while downloading the Linux installer for a final check. That is why GitHub marks the workflow as failed. A separate download of all six installers and the [SHA-256 list](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/SHA256SUMS) matched the checksums in the build log. All 13 published checksums matched the records GitHub verified. If a connection drops at this stage, repeat the download checks separately. The publishing script rejects an attempt to replace an immutable release.

| Installer | Bytes | SHA-256 |
| --- | ---: | --- |
| [prettywriter-0.10.0-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/prettywriter-0.10.0-FreeBSD-15-amd64.pkg) | 2,637,810 | `c43c78cd0b1e601c94c5d22728bf3b361fe9530e99c5fa84b45f2fba4c3c0765` |
| [prettywriter-0.10.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/prettywriter-0.10.0-FreeBSD-14-amd64.pkg) | 2,638,043 | `5412c9fd26c4a1e19a1869fe4e43fa4b3e4742053977d56e3259075793d8b070` |
| [prettywriter-0.10.0.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/prettywriter-0.10.0.tgz) | 8,070,184 | `0dc7c02d3b87ad0ed1a954ce85dd4dd07214b237dfc111928b50fcdad8284679` |
| [PrettyWriter-0.10.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/PrettyWriter-0.10.0-Linux-x86_64.flatpak) | 8,752,000 | `e5baac9a63329c0291cf1e7ac0221cf4a1260562ab5e618ff71c31c0ccf9bb48` |
| [PrettyWriter-0.10.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/PrettyWriter-0.10.0-Windows-x64-Setup.exe) | 42,318,887 | `bcacf35671c451dec076fcd2eca4a20bcdf1af0d2663f5541bc5d2664dac1c41` |
| [PrettyWriter-0.10.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.10.0/PrettyWriter-0.10.0-macOS-Universal.dmg) | 46,449,667 | `f118c3eab989f7125f7ce91603de5b85972f4ba172f577485afdd472e7bc716d` |

## Pretty Writer™ 0.9.1 · December 24, 2026

### Changes and file map

- `packaging/windows/setup.iss` creates the tools directory for the installing account. `src/qt/cloudstorage.cpp` also creates it at startup for each account, including installations shared by several people. Keep existing files and permissions intact.
- `src/qt/preferences.cpp` measures both save interval explanations before showing Settings. `windowlayout.cpp` accounts for the minimum size when positioning a restored window.
- `mainwindow.cpp` and `mainwindow.h` display transfers, cancellation and the link to TheCrumbs.org in the footer. `clouddialogs.cpp` selects the source. `cloudstorage.h` and `cloudstorage.cpp` download the selected manuscript in the background. `manuscriptsession.cpp` requests a drive backup after opening a working copy, including when restoring tabs.
- `cloudprovider.h` and `cloudprovider.cpp` request a server copy of the original revision using Google Drive or Proton Drive CLI. The local backup supplies the name. A request in the working folder’s `.pw-backups` directory records the expected revision. Resume requests for the same account and folder before pending uploads. Keep the local backup if the revision changed. Never overwrite an existing backup.
- `windowcommands.cpp` and `referencecommands.cpp` put Symbol at the end of Insert. Keep the identifier `insert-symbol` for saved bindings and the context menu. Keyboard Shortcuts and the Command Palette use the menu path. `panelsearch.cpp` draws flat list labels at a common inset. The Titles tree uses the native delegate.
- `tests/qt/test-cloudprovider.cpp` and `cloudqueue.h` check tools, transfers and backups. `test-manuscriptoptions.cpp` exercises both warnings at minimum size. `test-shortcuts.cpp` checks the menu and command registry. `tests/regression/control-observations.h` measures the footer. `command-coverage.tsv` names the command. The Command Palette test in `tests/qt/palette-controls.h` checks the visible menu location. `packaging/windows/test-install.ps1` checks that Setup creates the tools directory and leaves an existing tool intact. The reader guide also supplies Help. [Release notes](packaging/release/changes/0.9.1.md) describe this version.

### Verification

On Debian 13 under QEMU, the editor passed the package smoke test and the tests for cloud storage, Settings, shortcuts, navigation, synonyms, windows and menus. A short label and a truncated label each started four pixels from the left edge. The transfer test checked the position of the manuscript pane during download. The Google Drive and Proton Drive simulations checked the copy requests. Reopening the manuscript produced a second dated backup. The provider test rejected a changed revision. The official Proton Drive CLI 0.9.0 confirmed the command syntax. No live drive account was used.

### 0.9.1 publication record

GitHub published [Pretty Writer™ 0.9.1](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.9.1) from [the tested source](https://github.com/AlfredoLlaquet/prettywriterapp/commit/3458bb0774589e53f72c0301123012e304689526). The [manuscript workflow](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51629382719) checked all ten manuscripts, their 70 exports and 30 additional fixed-width exports. The [installer workflow](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51629385803) tested six packages on five operating systems. The first Apple silicon build and the first two disk image jobs timed out waiting for a Mac. Retrying those jobs on the same commit succeeded. The [publication job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51629385803/job/159630680416) verified the signed build records, the immutable release, the tag and the published downloads.

The OpenBSD port checksum belongs to the tagged source. The following sizes and checksums come from the published downloads. The README and this publication record were updated afterward.

| Installer | Bytes | SHA-256 |
| --- | ---: | --- |
| [prettywriter-0.9.1-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.1/prettywriter-0.9.1-FreeBSD-14-amd64.pkg) | 2,647,299 | `554dbe805ff714788d5f24385636e672fe93b5c000d37d78c9ae603f74217ccc` |
| [prettywriter-0.9.1-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.1/prettywriter-0.9.1-FreeBSD-15-amd64.pkg) | 2,597,230 | `21387373fa20b038861b155d73b35a70571a67046aaaf3aecaeac3d4741ff6ad` |
| [PrettyWriter-0.9.1-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.1/PrettyWriter-0.9.1-Linux-x86_64.flatpak) | 8,673,328 | `0530091f2d57a52198ba0806d44abc4e97ad8774bbbd8cc6b832550374a3a9de` |
| [PrettyWriter-0.9.1-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.1/PrettyWriter-0.9.1-macOS-Universal.dmg) | 46,356,167 | `eb72f2d4b935dc447f75e22a583ed3530afd19d73ba9dcadc61d153d0dea77b3` |
| [PrettyWriter-0.9.1-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.1/PrettyWriter-0.9.1-Windows-x64-Setup.exe) | 42,259,538 | `69563a4c12cffb7f7033b4182276bc95dce600e4a40ccd1fdedb67cbf1bd84ff` |
| [prettywriter-0.9.1.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.1/prettywriter-0.9.1.tgz) | 8,019,003 | `c1bb4c8f4816f937abd0fa2037d27102dc094b08c93ccd91c72b10b516f14c72` |

## Pretty Writer™ 0.9.0 · December 24, 2026

Cloud storage is optional. The guide in [README.md](README.md#cloud-storage) also supplies offline Help. Local work must remain usable with no provider, account, network, or helper installed. Connect one account and manuscript folder at a time. Never start a browser from an automatic reconnection. Never publish credentials, sign-in links, or the contents of a real drive in test logs.

### Where to make changes

- [cloudprovider.h](src/qt/cloudprovider.h) defines the account, file information, and provider operations. [cloudprovider.cpp](src/qt/cloudprovider.cpp) finds external tools, runs Proton Drive CLI, checks account identity, resolves paths, and checks file revisions. Keep Proton Drive disabled on OpenBSD. Do not exclude FreeBSD.
- [cloudgoogle.cpp](src/qt/cloudgoogle.cpp) handles Google Drive requests, folder listings, uploads, downloads, and the optional rclone sign-in. [cloudlogin.cpp](src/qt/cloudlogin.cpp) handles Google desktop authorization through the browser with a one-time challenge, a loopback listener, and local token refresh. Never ship a personal Google client file. The Flatpak manifest allows the Proton helper to reach the desktop’s secret storage service.
- [cloudstorage.h](src/qt/cloudstorage.h) declares the operations used by the editor. [cloudstorage.cpp](src/qt/cloudstorage.cpp) serializes transfers, handles reconnection and retry, and synchronizes eligible settings. [cloudfiles.cpp](src/qt/cloudfiles.cpp) tracks local copies, images, pending uploads, and the provider’s revisions. Check the entire group before changing any member. Send the manuscript last. The provider does not offer a single transaction across these files. If a reply is lost, compare the remote bytes before retrying.
- [clouddialogs.cpp](src/qt/clouddialogs.cpp) handles the location question, search, filenames, export formats, and replacement. Replace covers characters, recurring subjects, bookmarks, and the manuscript dictionary. Move stale companions to the drive’s trash. Preserve the existing local collision rules. Never prompt for the location of an ordinary named save or an automatic save.
- [cloudpreferences.h](src/qt/cloudpreferences.h) and [cloudpreferences.cpp](src/qt/cloudpreferences.cpp) define Cloud Storage and the portable settings. Classify new settings explicitly. Keep credentials, folder selection, local directories, device layouts, startup state, and recovery information local. Share custom shortcuts when sharing preferences. Apply changes to open windows after the settings dialogs close.
- [application.cpp](src/qt/application.cpp) controls startup and shutdown. MainWindow reports transfers. ManuscriptSession and DocumentStore select the local or cloud save schedule and prepare pictures for Save As. The original picture references remain intact when a save fails. Manuscript tools track companion edits. Reference commands copy new pictures. File conversion routes exports to the selected destination and leaves imports local.
- [test-cloudprovider.cpp](tests/qt/test-cloudprovider.cpp) covers invalid accounts and paths. Its isolated Unix helpers simulate sign-in failures, listings, dialogs, downloads, revision checks, and writes. [cloudqueue.h](tests/qt/cloudqueue.h) simulates an interrupted reply, a restart, companion replacement, a second computer’s edit, and a picture. [test-manuscriptoptions.cpp](tests/qt/test-manuscriptoptions.cpp) checks the settings, intervals, shortcuts, and separation of local data. CMake and Make register the new test. The window audit, palette controls, and manuscript regression driver follow the revised controls.
- [Release notes](packaging/release/changes/0.9.0.md) describe the new behavior. The version in buildinfo.h and the OpenBSD port must agree. Regenerate the port checksum from the exact release sources before starting the installer workflow.

### Verification

On a clean desktop, run the native tests, especially cloudprovider, manuscriptoptions, documentstore, window, writingcommands, and release31. Exercise the installed application’s smoke test. Run the manuscript regression workflow and installer workflow manually on the same development commit. Use a disposable folder for any live provider tests. Verify browser approval, automatic sign-in after restarting, a disconnected save, reconnection, all four companions, and a concurrent edit from a second computer. A simulated provider cannot establish whether a particular desktop’s credential store retains a live session.

### 0.9.0 publication record

GitHub published [Pretty Writer™ 0.9.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.9.0) from [the tested source](https://github.com/AlfredoLlaquet/prettywriterapp/commit/da8b8f06f99797bcf6d5ae7336ec41d98dc8b3d6). The [manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51605471510) covered all ten illustrated manuscripts, their 70 exports, and 30 additional fixed-width exports. The [installer tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51605524475) passed on FreeBSD 14.4, 14.5, and 15.1, OpenBSD 8.0, Linux with Flatpak, macOS 15.8.3 on Intel and Apple silicon, Windows Server 2025 on x64, and Windows 11 on Arm. The [publication job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51605524475/job/159539701854) verified the signed build records and SHA-256 checksums before publishing. It then verified the immutable release, every published file, and the commit identified by the tag. The OpenBSD port checksum belongs to that source commit. The publication record and final download sizes were added afterward.

| Installer | Bytes | SHA-256 |
| --- | ---: | --- |
| [prettywriter-0.9.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.0/prettywriter-0.9.0-FreeBSD-14-amd64.pkg) | 2,633,904 | `3cae28efa0778da0780fcd41d4530c8d4d16151ceb7efc575f87244a4eadebb4` |
| [prettywriter-0.9.0-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.0/prettywriter-0.9.0-FreeBSD-15-amd64.pkg) | 2,585,016 | `2aeae2a40368bc52e8cbb8786012a55c11e354f47a070c1f2d2b5deef29a3039` |
| [PrettyWriter-0.9.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.0/PrettyWriter-0.9.0-Linux-x86_64.flatpak) | 8,656,616 | `51a29095cfa6115e26ade5b1e7fbf39e59ce081bb387e23d779cefc05e457785` |
| [PrettyWriter-0.9.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.0/PrettyWriter-0.9.0-macOS-Universal.dmg) | 46,130,300 | `9553e35aad1b172023d11c7b88067e0738ab6f6def47247664df01fa402a42f1` |
| [PrettyWriter-0.9.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.0/PrettyWriter-0.9.0-Windows-x64-Setup.exe) | 42,245,058 | `34308e2609ca0932f0964c07af37f7732cdaf2a6aa7f4ecbe165da8e157f99e1` |
| [prettywriter-0.9.0.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.9.0/prettywriter-0.9.0.tgz) | 7,996,500 | `159b400cace07d36c74e66377f2ee453f57755736f5aa8c7df096f2718e2e1e6` |

On Debian 13, a separate desktop test used the editor’s File menu to save, edit, save again without a prompt, export to Word, open the local import dialog, replace a manuscript and remove an obsolete companion, and reopen the first manuscript. The test confirmed that shared settings included the custom Save shortcut and excluded connection details. A local Google Drive simulator exercised the browser response, rejection of a mismatched sign-in request, session renewal, folder creation, upload, update, conflict detection, download, and trash. Neither provider was tested with a live account.

On X11 the initial visibility check in test-writingarea failed intermittently in the Debian guest. The unchanged 0.8.0 test reproduced the same failure. Both versions also passed, including two final consecutive runs of 0.9.0.

In the [first FreeBSD 15.1 Plasma installation test](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51605524475/job/159513825712), the desktop script sent Paste before the filename field had focus. The light desktop screenshot showed KDE’s Paste Clipboard Content dialog over the Export dialog. The observed filename was empty, and the script stopped before pressing Return. The same test completed on the dark desktop. The [repeat on a clean desktop](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/51605524475/job/159527356447) passed with the same package and test script. For a recurrence, inspect the screenshot and the focused widget in the recorded state before investigating the exporter. A desktop test that pastes a path should wait until the filename field has focus.

## Pretty Writer™ 0.8.0, Project 3 · December 16, 2026

**All 19 repairs passed on Debian 13, Qt 6.8.2 and X11.** We started from [25a04bc](https://github.com/AlfredoLlaquet/prettywriterapp/commit/25a04bcd435c56617ad0eade123accbfda552630). We compared [0.7.0](https://github.com/AlfredoLlaquet/prettywriterapp/tree/baabe830d55195b793c0df3233a20d5429fbe485) and [the combined application](https://github.com/AlfredoLlaquet/prettywriterapp/tree/6f80ed654867bb40798b8d33f6e735bf8e2a10a9) using an ordinary account and the same inputs. The desktop tests used Openbox, with the two-window and keyboard tests repeated under IceWM. The window manager delivered the keystrokes. The observer read the Qt dialogs and both editors. Platform-specific file pickers were outside this comparison.

### Results by original report

| Tester and finding | Expected behavior | What changed from 0.7.0 to 0.8.0 |
| --- | --- | --- |
| 01, 1 and 02, 4 | Preserve the complete title and show the manuscript in Open. | The old save stopped at `Harbor.v2`. Open now lists `Harbor.v2.pretty.txt` with the default filter. |
| 02, 2 | Keep unrelated lists, dictionaries and bookmarks separate, including after recovery. | The old Save As claimed the name of an existing list. The dialog suggested `Ship (2).pretty.txt` and left the original list alone. The recovery tests kept both sets of files. |
| 02, 3 | Type in the tab selected through Open. | On each desktop the four old trials put `xyz` in the wrong window. All eight new trials produced `Dawnxyz` and left the other window blank or showing `Night`. |
| 02, 6 | Check the corrected export name before replacement. | Word bytes used to go into `Book.pdf`. The dialog now shows `Book.docx` before saving and checks for an existing Word copy. |
| 02, 7 | Distinguish permissions from a competing save. | With the folder read-only the old warning blamed another save. The new warning named the folder problem and suggested Save As. The original held `Clock`, the recovery draft `Clockwork`. A separate lock produced the competing-save warning. |
| 02, 8 | Clear only the warning for the successful retry. | The old warning came back after switching tabs. The corrected save removed the warning and draft and kept separate notices. |
| 01, 2 | Keep Statistics in place and restore a deliberate move. | The old top left corner drifted from (558, 444) to (540, 48). The new one stayed at (558, 444) for twenty openings and remembered (200, 150) after a move and restart. |
| 01, 3 | Continue a round bullet once. | Typing or pasting the next item used to omit its marker. Both produced exactly `• Two`. |
| 01, 4 | Add linked prose below the final fixed-width block. | New paragraph previously placed the caption inside the block. The link now survives below it and Copy Block Contents returns only the block. |
| 02, 1 | Preserve the original embedded picture through six transfers. | Four old copies lost the picture or substituted a blue one. With a matching, conflicting or missing neighbor, both importers kept the original red pixels in all six. |
| 03, 1 | Print dark PDF text on white under all three appearance choices in both views. | The darkest pixel in “Reading” in Dark changed from 242 to 0 on a scale where 255 is white. All forty color and view variants passed. |
| 03, 2 | Keep both PDF table columns and borders visible below a wrapped picture. | The picture previously covered the table. The first border now starts at the lower edge of the picture. Both “Apples” and “Pears” are visible. All 26 layouts passed. |
| 03, 3 | Keep the 2.50 picture ratio within 1% at 25% and 50% width. | In LibreOffice Writer the OpenDocument ratios changed from 3.1495 and 3.1632 to 2.4897 and 2.4935 at the requested widths. |
| 03, 4 | Place the editable OpenDocument table below the picture. | The old picture covered the right column. Both columns and their borders printed correctly, and the document retained editable cells. All 26 layouts passed. |
| 02, 5 | Display a Markdown picture with spaces in the filename and import it again. | The old address broke at a space. The readers now resolve `deck view.png` and Pretty Writer restores that filename. |
| 03, 5 | Return to the intended title or paragraph. | All ten return links previously failed. All ten reached their destinations, as did the extra examples with repeated headings and a paragraph. Readers must retain the HTML anchors. |
| 03, 6 | Use the original picture even when a namesake sits beside the Markdown copy. | A nearby 45 × 60 blue image used to replace the red 90 × 40 original. All four reader configurations found the red pixels. |
| 03, 7 | Keep italics on the intended words in headings and links. | The old heading and link lost their emphasis. The readers and reimport preserved the intended words, including part of a link. |
| 03, 8 | Write and read MacRoman in both text formats. | The old conversion rejected even A. Both formats agreed with Python on `Café` (43 61 66 8E in hexadecimal) and all 128 upper bytes. Failed conversions preserved the old files. |

### Ten writing sessions and seventy exports

We used [the ten original folders](tests/regression/manuscripts) from a fresh checkout. All thirty checksums matched before and after the tests. The 282,056 bytes remained unchanged. In each version we followed the return link, edited the ending, undid the edit, saved, reopened and compared every manuscript byte. All twenty charts appeared. Statistics totaled **14,087 words**.

| Manuscript | Words | Additional check that passed |
| --- | ---: | --- |
| Port Lark on Foot | 1,381 | Changing chapter 1 to 3 renumbered 1.2.1 to 3.2.1. Undo restored it. |
| The Borrowed Tuesday | 1,237 | F2 and Shift+F2 returned to the link and title after a tab switch. |
| A Liner for the Blue Bicycle Basket | 1,407 | Adding a row and a column, undoing and redoing each change preserved the original table. |
| The Better Half of a Pear | 1,309 | Applying bold and italics left the next space alone. The styles survived a view change and undid separately. |
| A Radio Play for a Rainy Kitchen | 1,285 | The five cue lines kept their spaces. The caption and its links stayed outside the block. |
| One Window and Twelve Pencils | 1,318 | Deleting the picture kept its PNG. Undo restored the picture and selection. |
| The Saturday Book Exchange | 1,513 | Inserting after (10) produced (11), moved the previous (11) to (12) and preserved (09). |
| Letters from the Night Train | 1,308 | The changed link and the following punctuation undid separately. |
| The Orchard on the Dining Table | 1,379 | The four columns became prose with seven rows and bold headings. Undo restored every cell. |
| The Museum of Things Found in Books | 1,950 | The fifth-level heading, PRINT THIS SIDE and the one match for `violet.*watering can` were all found. |

The seven formats each preserved all 58,415 normalized characters in order. Separate checks covered spacing, the cue sheet, the table grids and each format’s support for 113 titles, 60 list items, 50 bold passages, 10 italic passages, 10 tables, 10 dividers, 20 links and 20 pictures. The reviewers verified the recorded checksums of the seventy copies and thirty additional fixed-width copies.

- LibreOfficeDev 26.8 printed 56 Word and 50 OpenDocument pages. Poppler and PyMuPDF checked those pages and 52 direct PDF pages. All 40 packaged pictures matched the original pixels. All 60 displayed pictures and all 60 clickable targets passed. Microsoft Word itself was not tested.
- Firefox 153 opened the HTML pages. Pandoc in two modes, cmark and markdown-it read the Markdown. The ten return links worked when the reader retained HTML. With its default filtering, cmark removed the anchors and none of those ten links worked. Keep that limitation in Help.
- Both text exporters passed all 16 encoding choices in the installed dialogs. We checked 24, 42, 80 and 110 columns, including the 100-column grids. The settings comparison covered 56 exports.
- All nine File commands passed, including a custom Leaf label in Crumb mode, opening Markdown as literal text, importing it, canceling dialogs, outside changes, backup, automatic saving, all three Quit choices and restarting with named manuscripts and a recovery draft. F1 and five installed Help topics matched the shortcuts and dialogs.

### What changed after testing the combined application

The coordinator builds the program and makes one shared export set. The desktop agent uses separate copies for editing. The other two agents read the same set of exports, thirty paginated copies and forty web and text copies.

- Eight of the ten PDF documents looked correct but repeated words when someone copied the text. [documentformats.cpp](src/qt/documentformats.cpp) now draws only the lines that belong on each continuation page. An independent comparison found identical pixels on 52 pages, identical destinations for 20 links and exactly 58,415 normalized characters. Keep the five-page paragraph test in [page_layout.py](tests/regression/page_layout.py). It catches clipped text that a screenshot alone cannot reveal.
- After F10 and Save or Export, the menu bar kept the next keystrokes. [shortcutcommands.cpp](src/qt/shortcutcommands.cpp) now lets the menu take focus temporarily. Test the next characters without clicking in the editor. Also leave a menu with Escape and check that typing returns to Find if the writer started there.
- [Settings](src/qt/preferences.cpp), the [guide and offline Help](README.md) and the [release notes](packaging/release/changes/0.8.0.md) explain what happens to pictures, lists, blocks, colors and exported text. The manuscript format remains Pretty Text v2.

### How to repeat the verification

| Files | Purpose |
| --- | --- |
| [test-writing-sessions.cpp](tests/qt/test-writing-sessions.cpp), [Makefile](Makefile), [CMakeLists.txt](CMakeLists.txt) | Compare ten editing sessions, picture colors, links, statistics and saved bytes. CTest runs the sessions on Unix desktops other than macOS. The manual workflow builds the Make target and retains the copies. |
| [installed-editing.sh](tests/installed-editing.sh), [writing_observer.cpp](tests/regression/writing_observer.cpp), [writing_desktop.py](tests/regression/writing_desktop.py) | Build a read-only observer. Use real X11 keyboard and mouse events on Openbox and IceWM. Record both windows, visible notices, recovery drafts, dialog positions and the installed Help. |
| [test-formats-regression.cpp](tests/qt/test-formats-regression.cpp), [manuscript_copies.py](tests/regression/manuscript_copies.py) | Check thirty originals before and after the run. Make seventy copies plus thirty extra column widths and record the revision, inputs and SHA-256 checksums in exports.json. |
| [office_copies.py](tests/regression/office_copies.py), [page_layout.py](tests/regression/page_layout.py) | Read the Word and OpenDocument packages, print them through LibreOffice and inspect all three formats with Poppler and PyMuPDF. Check text, styles, links, original pictures, page placement and borders. |
| [web_copies.py](tests/regression/web_copies.py), [markdown.py](tests/regression/markdown.py), [text_encodings.py](tests/regression/text_encodings.py) | Use Firefox, Pandoc, cmark, markdown-it and Python to check the web pages, Markdown, wrapping, table grids, cue sheet, bytes and rejected conversions. |
| [packagesmoke.cpp](src/qt/packagesmoke.cpp), [test-installed-x11.sh](packaging/unix/test-installed-x11.sh) | Check Statistics, Help, saving a recovered draft and MacRoman in each installed build. Repeat desktop checks under an ordinary FreeBSD Plasma account with both light and dark colors. |

The Debian 13 build with Qt 6.8.2 passed all 42 CMake checks, the Make checks, eight release checks and 127 installed editing states. The ten writing sessions totaled 14,087 words. Both additional defects passed independent checks.

### Publication record

**GitHub published [Pretty Writer™ 0.8.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.8.0) as an immutable release.** The six downloads came from [6f80ed654867bb40798b8d33f6e735bf8e2a10a9](https://github.com/AlfredoLlaquet/prettywriterapp/commit/6f80ed654867bb40798b8d33f6e735bf8e2a10a9). [Manuscript regression tests, run 34](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706244954) and [Publish desktop installers, run 9](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978) passed on that revision. GitHub keeps the [manuscripts, exports, screenshots and measurements](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706244954/artifacts/16958113157) for fourteen days, through December 30, 2026.

The [publication job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153129608271) verified the signed build records, release and tag. It downloaded the six installers and [SHA256SUMS](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/SHA256SUMS) from the public release and compared each download byte for byte with its tested copy. The names, sizes and checksums below match GitHub’s published records. The [OpenBSD port](packaging/openbsd/port/distinfo) refers to the [5,590,744-byte source archive](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/prettywriter-0.8.0.tar.xz) from the tag. Later edits to this record and the online guide leave the source archive and installed Help unchanged.

| Download | Bytes | SHA-256 |
| --- | ---: | --- |
| [prettywriter-0.8.0-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/prettywriter-0.8.0-FreeBSD-15-amd64.pkg) | 2,481,282 | `70f35dc9548fc256b1dab71da8ef4be8e90146c90dde884b55e4464b4bcf2b3f` |
| [prettywriter-0.8.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/prettywriter-0.8.0-FreeBSD-14-amd64.pkg) | 2,524,885 | `b984a56a247797d60af5ba0eed17dd224ec599b390924ff9cfe0b27d21a2342c` |
| [prettywriter-0.8.0.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/prettywriter-0.8.0.tgz) | 7,849,951 | `18a2fb30589fe20585455bd010025fff10086869367c1c3953096398e5b176ed` |
| [PrettyWriter-0.8.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/PrettyWriter-0.8.0-Linux-x86_64.flatpak) | 8,528,800 | `52c1517dd80521e398643289a718d25798d4f16ecd38f1d7703c5a250c2b986a` |
| [PrettyWriter-0.8.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/PrettyWriter-0.8.0-Windows-x64-Setup.exe) | 42,110,158 | `fc9468a75e6bc3ef517a41a38dbc1fc7f86f7c059f11881c1574c1a453807118` |
| [PrettyWriter-0.8.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.8.0/PrettyWriter-0.8.0-macOS-Universal.dmg) | 46,027,888 | `035e3208cc0864f2b91603121ff676cb1421b2511be8fab17e87f7a950a4b12c` |

### Installed applications

On each platform we checked the installed editor’s dialogs, saved a recovered draft and tested MacRoman in both text formats. The upgrade tests used different starting points on each platform.

| System | What passed |
| --- | --- |
| FreeBSD [14.4](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153124649653), [14.5](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153124649677) and [15.1](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153124649669) | Installed an earlier test package and upgraded it. The manuscript, its companion files and the writer’s settings survived. Both 15.1 desktops also ran editing tests on X11 and Wayland. |
| [FreeBSD 15.1 with KDE Plasma](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153124649575) | With Follow desktop selected, the installed editor ran the keyboard, Save As, Statistics, writing and folder permission tests under Breeze Light and Breeze Dark. The test also checked the dark palette in the editor. |
| [OpenBSD 8.0](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153120568557) | Upgraded the published 0.7.0 package and tested a fresh installation of the package built using the OpenBSD ports infrastructure. |
| [Linux Flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153118938045) | Installed the bundle, then updated a test installation and removed the program. The writer’s files and preferences remained intact. |
| macOS 15.8.3 on [Apple silicon](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153123945633) and [Intel](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153123945708) | Installed the universal application from the disk image, opened manuscripts, replaced the app with a fresh copy of the same build and removed it. The manuscripts and preferences matched their original checksums. |
| [Windows Server 2025](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153119867814) and [Windows 11 Arm](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/job/153119867898) | Upgraded a test installation on x64. Reopened the manuscript, removed the application and checked that the writer’s files and settings survived. The Arm machine ran the x64 program under emulation. |

We did not test Windows 10, Microsoft Word or an upgrade from an older release on macOS. The keyboard comparisons used Qt’s file dialogs. The Flatpak test machine lacked the desktop file chooser service. Flatpak reported library warnings during the local import, and OpenBSD logged GLib warnings while running the installed editor. The tests completed and the file comparisons passed.

The [Plasma test files](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49706336978/artifacts/16958837548) include screenshots and the focus and recovery records for both color schemes. GitHub retains these files for seven days, through December 23, 2026. The standard FreeBSD 15.1 installation matched 3,041 expected states on Wayland and 3,142 on X11. The Plasma installation matched 3,132 on Wayland and 3,023 on X11. The sessions include different display and desktop checks.

We also repeated all 42 CMake tests, the eight release checks and the two desktop comparisons on a clean checkout of the published revision. We checked the 70 exports, 30 additional copies at three other column widths and 56 settings comparisons again. All thirty originals matched their checksums before and after verification. Both manual workflows passed on their first attempt with this revision. After publication we added the download sizes and the test results to the online guide. We rebuilt the editor with the revised guide and reran the release, Help navigation and installed application checks. All passed.

### Second candidate

[Manuscript regression tests, run 33](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49687673984) passed on [d8058c7](https://github.com/AlfredoLlaquet/prettywriterapp/commit/d8058c71478b1e33a56315ac9d3c457a5a7f9d6b). In [installer run 8](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49687729213), both Mac installations, both Windows checks, OpenBSD, Linux and the FreeBSD 14.4 build passed. The [FreeBSD 15.1 build](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49687729213/job/153053374225) timed out downloading KDE dependency 169 of 291. The [retry](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49687729213/job/153084229152) passed on the same commit, as did the installations on FreeBSD 14.4, 14.5 and 15.1 without Plasma.

**Find and Escape.** The [FreeBSD Plasma test](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49687729213/job/153091362472) lost Find after two presses of Escape in both light and dark mode. The job then reached its time limit while retrieving the test results. We reproduced the keyboard sequence on Debian under Openbox and IceWM. In Find, press F10 and then Right to open Edit. With the Breeze style, one Escape returns to Find and the next closes Find. With Fusion, the first Escape selects the menu bar and the second returns to Find. The old test always pressed Escape twice.

The [keyboard test](tests/regression/writing_desktop.py) now waits for Edit to close and records which control has focus. It sends a second Escape only if the menu bar has focus. It still requires Find to receive the letters `ock` and the manuscript to remain `Clock`. The editor itself did not change. The [FreeBSD jobs](.github/workflows/check.yml) now allow 105 minutes for each build and 90 for each installation because slow package mirrors consumed most of the previous time limits.

### First candidate

Both manual workflows started from [024f63c9b67c3528ae4e276adeb6089f9e82b944](https://github.com/AlfredoLlaquet/prettywriterapp/commit/024f63c9b67c3528ae4e276adeb6089f9e82b944). The first OpenBSD source archive contained 5,587,528 bytes. Each revision includes its own copy of this guide, so a new release candidate also needs a new source checksum.

- [Manuscript regression tests, run 32](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674346993) passed both jobs on December 16, 2026.
- [Publish desktop installers, run 7](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269) started on the same revision. The [FreeBSD 14.5 installation](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/job/153050131598) ran out of time downloading dependencies. GitHub skipped publication.

**During the first attempt.** The [ten manuscripts and independent readers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674346993/job/153006669120) passed. GitHub recorded thirty original checksum matches before and after the tests, 158 printed pages, 56 settings comparisons, all 16 encodings and both desktop sessions. [The test evidence](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674346993/artifacts/16943127336) includes the copies and the screenshots. GitHub retains this download for fourteen days.

The [Intel Mac job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/job/153006983850) passed all forty tests and the appearance audit. A Homebrew library source download timed out in `stage_formula`. The Apple silicon build, OpenBSD upgrade and clean installation, Linux tests and Flatpak update, Windows installer and Windows 11 Arm checks and the FreeBSD 15.1 build passed. The [FreeBSD 14.4 job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/job/153007045911) passed the editor checks but hit the one-hour limit downloading KDE packages, at package 18 of 276. GitHub started [attempt 2 of run 7](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/attempts/2) on the same commit for [FreeBSD 14.4](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/job/153041136701) and [Intel macOS](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/job/153041136228). Both jobs passed on retry.

**Correction to the FreeBSD desktop installation.** The [Plasma test in run 7](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49674425269/job/153050131678) stopped during setup. The FreeBSD 15.1 release_1 catalog lists two packages for the same port. [The installation job](.github/workflows/check.yml) must request `plasma6-plasma-integration-qt6` to get the Qt 6 desktop theme. We checked the catalog, package hashes, theme plugin, color scheme command and both Breeze color schemes. No application source, test assertions, or Help content changed. Run 8 uses the corrected package name.

### Verifying a future release

Start [Manuscript regression tests](.github/workflows/regression.yml) on the candidate commit. The workflow lists the exact commands and readers and keeps screenshots, changed manuscripts, printed pages and measurements. Test the packages from the same commit using [Publish desktop installers](.github/workflows/release.yml). It checks for a successful manuscript run on that exact commit before publishing. For the OpenBSD upgrade check, use the preceding published package and verify its checksum first. Keep the candidate branch fixed while jobs run. Record their numbers and links here. If source changes are necessary, repeat the checks with a fresh source checksum. Verify the immutable downloads before advancing the default branch.

## Pretty Writer™ 0.8.0, Project 2 · December 15, 2026

We started with [the Project 1 handoff](https://github.com/AlfredoLlaquet/prettywriterapp/commit/5128733e667c2d374896e52dd36606bf0ffd3819). Its source and tests match [the revision tested in Project 1](https://github.com/AlfredoLlaquet/prettywriterapp/commit/6823dc6aa935667b956400519dd054e2601fcfe3). Preserve the Pretty Text v2 format, the originals in [the manuscript folders](tests/regression/manuscripts) and [their checksums](tests/regression/manuscripts/SHA256SUMS). Project 2 ended before publication. Project 3 records the release checks above.

### Where Project 3 starts

We tested [c9923f4](https://github.com/AlfredoLlaquet/prettywriterapp/commit/c9923f4642d15ae991e6e17e6ac4e226d37c5f76). The next commit updates this record and two Python tests. We reran both scripts against the same executable. The regular format test can now use a bundled picture without installing Pillow. The independent Markdown readers also open the copy made from an imported Word document. All ten Markdown files and their recorded results were identical across both runs.

**All 19 findings passed on Linux.** The first eleven rows below repeat Project 1. We also reproduced each of the remaining eight failures on 0.7.0 before testing the changes. Two core test programs and all 38 Qt test programs passed. No Linux failure remains open. The Office table test deliberately supplies two damaged pictures, which produce two image decoding errors.

| Finding | What passed on the combined build |
| --- | --- |
| 1. Manuscript names | Save and Save As kept the complete name, including a period in the title. The default Open dialog listed the new manuscripts. Cancel preserved the files. |
| 2. Companion files | Existing lists, bookmarks, dictionaries and unfinished saves blocked conflicting names. The storage tests checked hard links, symbolic links and recovery. |
| 3. Export names | File → Export created the expected files for all 16 names across seven formats. The dialog checked the corrected destination before replacing a file. |
| 4. Keyboard focus | In all four combinations of Open or Ctrl+O and a blank or occupied tab, only the selected manuscript received the next three letters. |
| 5. Save failures | The permission and lock tests kept the original document and the edits. The writer received a separate explanation for each failure. |
| 6. Retrying a save | After a successful retry the draft and failure notice disappeared. Unrelated notices and edits made while saving survived. |
| 7. Imported pictures | Word and OpenDocument imports retained embedded pictures, including in cells, with no neighboring file, a matching file or a different one of the same name. The Word transfer also passed after Save As, reopening and export to PDF, OpenDocument and Markdown. |
| 8. PDF colors | All 30 copies matched their respective references pixel for pixel in the two editor views and five color settings. Each Museum copy had seven pages. |
| 9. OpenDocument picture size | We inspected the stored dimensions and measured pictures in LibreOffice’s printed pages. Percentage widths and proportions stayed within the 1% tolerance, including in a cell. |
| 10. PDF table placement | In 26 PDF cases we checked pictures, borders, cell text and page breaks. Tables following wrapped pictures cleared the pictures. |
| 11. OpenDocument table placement | The corresponding 26 LibreOffice printouts passed the same checks. We also checked that the cells remained editable. |
| 12. Markdown picture folders · Tester 03, finding 6 | In 0.7.0 a blue 45 × 60 picture beside the copy replaced a red 90 × 40 original. All three readers now show the original pixels beside the manuscript, in an empty subfolder and in a subfolder with unrelated namesakes. The readers also selected the extracted Word picture over an unrelated picture beside the Markdown copy. |
| 13. Markdown destinations · Tester 03, finding 5 | In 0.7.0 all ten web links worked and all ten return links failed. All twenty now have the intended destinations. We checked the rendered title, the second of two Notes headings and a paragraph. Pretty Writer restored the local links on import. An unresolved link kept its wording and produced a warning. |
| 14. Markdown picture names · Tester 02, finding 5 | All twenty pictures matched the originals. The short cases covered spaces, accents, parentheses, a literal number sign, a literal percent escape and a missing picture. Pretty Writer reopened the correct `deck view.png` and displayed it in the editor. |
| 15. Markdown emphasis · Tester 03, finding 7 | All three readers showed the 30 intended bold and italic phrases outside the literal tables. We checked linked words, headings, partial emphasis inside one link, combined styles and punctuation. |
| 16. Manuscript Statistics · Tester 01, finding 2 | Openbox moved the old dialog up 198 pixels in ten openings. On the combined build the frame and Copy button stayed still through twenty Ctrl+Shift+I and Esc cycles on each of Openbox and KWin. Copy returned the correct counts for Clock. The hidden dialog reopened in place. A fresh process restored the deliberate move and resize. FreeBSD with KDE Plasma is pending. |
| 17. Round bullets · Tester 01, finding 3 | Enter, typing, paste and Continue list preserved one round bullet, including in cells. We checked indentation, dismissal, Undo, a replacement for a number, other markers, disabled suggestions and literal text. Saving an unaccepted suggestion left it out of the manuscript. |
| 18. Prose below a block · Tester 01, finding 4 | File → New paragraph and Ctrl+N worked from inside the final block and earlier prose, with and without a final newline. The linked caption survived saving and reopening. Copy Block Contents returned only Clock. Undo, Redo, Down, Enter and New crumb passed. |
| 19. MacRoman · Tester 03, finding 8 | In 0.7.0 even A failed. Plain text and Fixed-width text now write A as hexadecimal 41 and Café as 43 61 66 8E. Python agreed on all 128 high bytes in both directions, all 16 choices and a custom ISO-8859-2 entry. Preview, Open and Import agreed. Failed conversions preserved the old files. |

**Settings and Help.** We compared 56 exports. The body and title fonts and all three actual blank-line heights reached Word, OpenDocument, PDF and HTML. Changing Pretty Text size from 12 to 21 points affected fixed-width blocks in the first three. HTML kept the chosen font without specifying that size. The extra paragraph margin, tab width, writing width, picture gap, smart lists and smart punctuation left the existing text and exports unchanged. The installed smoke test and the Help tests passed. The [manual](README.md) and offline Help cover these settings, missing pictures, moving the Markdown copy, retaining the anchors for reimport, list suggestions and the three ways to add prose around a block.

**Desktop evidence.** With a 1600 × 1200 display, Openbox kept the outer corner at (558, 444) and Copy at (849, 664). KWin with Breeze kept them at (558, 425) and (841, 651). Both restored the resized 530 × 260 dialog at its measured position after restart. The two desktop audits inspected 300 images and took 2,309 contrast measurements with no failures. The full window suite passed with Openbox, bare X11 and Qt’s offscreen display. Four installed editing scenarios checked 106 states. All eight release asset tests passed.

**What changed during verification.** The [first build](https://github.com/AlfredoLlaquet/prettywriterapp/commit/236f7ecd1de44e2c837d85dbae5ad838cdf3337b) exposed a test that recognized only an empty anchor with an identifier. The updated test checks the original manuscript address as well. A second check rejects a forged address that would turn a local jump into a file or web link. On X11, Qt could report an obsolete frame while the Copy button stayed put. Read margins from the native window and wait for desktop placement to settle before measuring the frame. The final tests compare both positions and the saved values.

### How to repeat Project 2

Use the [Project 1 commands](#how-to-repeat-the-checks) below on a Linux test desktop. We used an ordinary account on Debian 13 with Qt 6.8.2, GLib 2.84.4, Python 3.13, Openbox, KWin 6.3.6 with Breeze, Poppler, Pillow, LibreOfficeDev 26.8, Pandoc 3.1.11.1 and markdown-it 3.0.0. We ran Pandoc twice, once in CommonMark mode and once in GitHub Flavored Markdown mode. We also used the markdown-it command. On Debian the last command comes with python3-markdown-it. The application does not need these readers.

Run the additional commands in the same shell after the Project 1 tests. Each desktop audit needs its own X display. The Statistics test replaces the clipboard on that display. The KWin command needs KWin for X11 and the Breeze style. Run the tests on temporary copies. All 30 original checksums passed before and after the combined tests.

```sh
set -e
make -j4 tests/qt/test-gui-audit
python3 tests/regression/markdown.py ./tests/qt/test-formats-regression "$results/markdown"
xvfb-run -a python3 tests/regression/text_encodings.py ./tests/qt/test-interchange
xvfb-run -a python3 tests/regression/export_settings.py ./tests/qt/test-formats-regression "$results/settings"
xvfb-run -a -s "-screen 0 1600x1200x24" dbus-run-session -- sh tests/gui-audit-x11.sh openbox ./tests/qt/test-gui-audit "$results/openbox"
QT_STYLE_OVERRIDE=Breeze xvfb-run -a -s "-screen 0 1600x1200x24" dbus-run-session -- sh tests/gui-audit-x11.sh kwin_x11 ./tests/qt/test-gui-audit "$results/kwin"
(cd tests/regression/manuscripts && sha256sum --check SHA256SUMS)
```

[The Markdown test](tests/regression/markdown.py) writes the ten copies in `$results/markdown/copies`, the working manuscripts and pictures in `$results/markdown/manuscripts` and the rendered titles, destinations, emphasized phrases and pixel checksums in `$results/markdown/evidence.json`. Keep the copies and the picture folders at the same relative paths. Each desktop audit writes `statistics.log` in its output folder. The test environment here used separate authenticated local X displays because it did not provide Unix sockets. We also used a private local D-Bus session for KWin.

**Project 2 handoff.** The tests in this section ran locally. Project 3 records the later checks of the ten manuscripts, all seventy exports, the installed programs and upgrades.

### Decisions for both projects

- Give the Markdown writer the approved export name and the manuscript path. Resolve each local picture from the manuscript first. Make its address relative to the copy whenever possible. An unrelated picture beside the copy must never replace it. A reader that removes HTML anchors may disable links within the document. Explain both limitations in Help.
- Use the destination that Pretty Writer already matched, including repeated titles and paragraphs. Use the same Markdown writer for short manuscripts and for passages around tables, dividers and fixed-width blocks. Keep an entire link together while changing the emphasis inside it.
- Store window placement relative to the frame the desktop actually supplied. Continue a round bullet just like the other list markers. Enter adds a line inside a fixed-width block. Down on its last line moves below it. File → New paragraph appends after the last block.
- Use the same MacRoman table in the preview, import and both text exporters. The operating system’s alternative names for MacRoman can give the wrong characters for two bytes even though converting back recovers those bytes. Python provides an independent test reference. Pretty Writer does not need Python to run.
- Keep the existing rules for type sizes, blank lines, margins, picture gaps and tabs. [Settings](src/qt/preferences.cpp) and [Help](README.md) explain which choices affect exported copies.

## Pretty Writer™ 0.8.0, Project 1 · December 15, 2026

**Project 1 handoff.** [6823dc6](https://github.com/AlfredoLlaquet/prettywriterapp/commit/6823dc6aa935667b956400519dd054e2601fcfe3) is the combined revision we tested. The commit immediately after it updates this record only. Both branches started at [9ccd947](https://github.com/AlfredoLlaquet/prettywriterapp/commit/9ccd9479ea86b2b63d6a910c99466598568efbf1). The application and tests there matched [0.7.0](https://github.com/AlfredoLlaquet/prettywriterapp/tree/v0.7.0). We reproduced the eleven problems on 0.7.0 and kept Pretty Text v2 unchanged.

Projects 1 and 2 left the published version at 0.7.0. Project 3 covers all nineteen findings and release verification.

### Results for the eleven findings

Tester 01’s first report and Tester 02’s fourth report describe the same Save As error. The table counts that repair once.

| Finding | What we verified on the combined build |
| --- | --- |
| 1. Manuscript names | The first Save and Save As produced `Sample.pretty.txt` and `Harbor.v2.pretty.txt`. The default Open dialog listed both. A full path or an existing mixed-case ending worked. Enter and the Save button agreed. Cancel left the files intact. Replacing `Plan.v2.pretty.txt` left `Plan.v2` untouched. Regular Save retained an older filename. |
| 2. Companion files | Characters, Recurring, bookmarks, dictionary entries and an unfinished save each prevented a copy from taking over another manuscript’s data. South kept “Penguins” and its bookmarks. The suggested `South (2).pretty.txt` had neither. An unexpected file appearing during a save survived alongside the recovery record. After removal of the conflict, recovery could finish. Crumb Writer imports still require an unused name. |
| 3. Export names | Independent readers opened all seven formats from an unsaved tab. The 16 names included `Plan`, `Plan.v2`, `.htm` and `.markdown`. The dialogs proposed `Book.docx` for Word and `Pages.pdf` for PDF when the entered extension contradicted the format. They checked the corrected name for open files and replacement. Cancel preserved both files and the untitled edits. |
| 4. Keyboard focus | In 0.7.0 the Open dialog returned the keyboard to its original window after selecting another window’s tab. We now finish the dialog before activating the last successful selection. In all four desktop trials, typing `xyz` reached only the selected manuscript. We used the File menu and Ctrl+O from a blank tab and from a tab with prose. We also checked multiple selections, identical names in different folders, cancellation, failure, closing the tab and switching away. |
| 5. Save failures | With an ordinary account, removing folder write permission left the original bytes intact, kept the tab open and put the new text in a named recovery draft. Another process holding the lock produced a distinct warning. We checked the message for an unknown cause. When the draft was locked too, the earlier draft stayed intact and the warning explained how to save the open edits elsewhere. |
| 6. Retrying a save | A draft alone left the warning visible. Restoring permission and saving removed the draft, unsaved mark and warning. They stayed clear after six seconds and a tab switch. Another notice survived. Edits made during a write stayed unsaved. After an outside edit, Save As kept the two versions separate. |
| 7. Imported pictures | For each of Word and OpenDocument, we transferred only the document. We tried no nearby picture, a matching red picture and an unrelated blue 45 × 60 picture with the same name. All six cases retained the red 90 × 40 picture in the editor and every pixel in Word exports before saving, after draft recovery, after reopening and after Save As elsewhere. The originals and neighboring pictures stayed intact. We checked drawings in cells, repeated pictures, name collisions, genuine external links, damaged pictures and unwritable folders. Both Import and Open showed a warning and kept the text when extraction failed. |
| 8. PDF colors | The darkest “Reading” pixel in Light, Dark and Light again changed from 36, 242 and 36 to 0, 0 and 0, where 255 is white. In both views, all seven pages of *The Museum of Things Found in Books* matched pixel for pixel across five color settings. The smaller examples cover titles, links, tables, fixed-width text, picture colors and missing-picture labels. |
| 9. OpenDocument picture size | A 240 × 96 picture measured about 3.16 times as wide as it was high in 0.7.0. The ratios in the LibreOffice printout were 2.5016 at 25% width, 2.5003 at 50% and 2.4989 in a cell. Width and proportions stayed within 1% of the requested values. The tests also checked original size, explicit dimensions and preservation of the percentage on reimport. |
| 10. PDF table placement | In the right-aligned example the table top moved from 60 to 155.25 points from the page top, level with the picture’s lower edge. Both “Apples” and “Pears” and the cell borders were visible. We checked each alignment, text beside the picture, a picture alone, a picture in a cell and a table moving to the next page. |
| 11. OpenDocument table placement | In the corresponding LibreOffice printout the table started at 153.35 points, below the picture’s lower edge at 153 points. The same placement and page-break tests passed. The cells stayed editable and the manuscript retained its wrapping choice. |

**Two filenames for one file.** Open checks file identity to avoid opening a second copy in another tab. Save As checks the name to replace. Two hard links can point to the same manuscript but have different companion files. The new storage test failed when Save As updated the open name instead of checking the selected name. It now confirms that a conflicting list blocks replacement and that, once the list is removed, only the chosen name changes. For a symbolic link to a file, Save As suggests an unused name so the manuscript and lists stay together. A directory reached through a symbolic link still works.

### How Project 1 passed paths to Project 2

**Use the approved export destination.** In [fileconversion.cpp](src/qt/fileconversion.cpp), `chooseFile` applies the selected format to the whole name. [SaveDestinationDialog](src/qt/savedestination.h) updates the focused filename field and checks Qt’s selected path before asking about replacement. `MainWindow::exportDocument` passes that approved `destination` to [DocumentFormats::exportFile](src/qt/documentformats.cpp) as `path`. Project 2 passes that path on to [the Markdown writer](src/qt/markdown.cpp).

**Locate the picture before writing its Markdown address.** [The Office importer](src/qt/officeformats.cpp) reads the drawing’s embedded data before considering a genuine external link. [OfficeMedia::extract](src/qt/officemedia.cpp) puts the bytes of a picture from `Harbor.docx` in `Harbor.images` beside the received document. The name contains the SHA-256 digest and image extension. If an existing file has different contents, the importer tries a numbered name and leaves the existing file alone.

Use [ReferenceFormats::imageSource](src/qt/referenceformats.cpp) to read the address and [InlineReferences::resolve](src/qt/inlinereferences.cpp) with `editor->manuscriptFile()` to resolve it. A newly imported, untitled manuscript already contains the full path, or a file URL if the path would interfere with Pretty Text punctuation. For local pictures, calculate the Markdown address relative to the folder containing the approved export. Keep genuine web addresses. An unavailable picture is a placeholder. Never look for a substitute beside the export. To recover pictures lost in 0.7.0, import the intact Word or OpenDocument original again.

Use temporary copies of [the ten manuscripts and their twenty pictures](tests/regression/manuscripts). All 282,056 bytes matched the original archive. We opened all twenty pictures and checked all [30 SHA-256 digests](tests/regression/manuscripts/SHA256SUMS) before and after the tests. Keep each whole numbered folder together. The archive, reports and generated copies are outside the repository.

### How to repeat the checks

We used Debian 13, Qt 6.8.2, X11, Openbox, Poppler, Pillow, DejaVu fonts and LibreOfficeDev 26.8. The desktop tests ran under an ordinary account. Run the following commands at the repository root on a Linux test desktop with the build dependencies installed. The temporary folder keeps test exports and the test installation outside the checkout. The commands stop at the first failure.

```sh
set -e
results=$(mktemp -d)
echo "$results"
(cd tests/regression/manuscripts && sha256sum --check SHA256SUMS)
make -j4 prettywriter
xvfb-run -a make -j4 check
./tests/qt/test-window
QT_QPA_PLATFORM=offscreen ./tests/qt/test-window
python3 tests/regression/formats.py ./tests/qt/test-formats-regression "$results/formats"
python3 tests/regression/page_layout.py ./tests/qt/test-tableexports "$results/pages"
python3 tests/test-release-assets.py
make install PREFIX="$results/installation"
sh tests/installed-editing.sh build "$results/driver"
program="$results/installation/bin/prettywriter"
xvfb-run -a "$program" --smoke-test
for scenario in file-commands closing stale-confirmation application-close
do
    xvfb-run -a python3 "$results/driver/run.py" "$program" "$results/installed" --case "$scenario"
done
(cd tests/regression/manuscripts && sha256sum --check SHA256SUMS)
```

**Combined results.** Both core test programs and all 38 Qt test programs passed. The two image decoding errors printed during the Office table tests come from intentionally damaged pictures. The four installed scenarios checked 106 states. All eight release asset tests passed. The format checks covered 31 existing cases, 16 names and one illustrated import through Save As and export. The page checks compared 30 PDF copies and measured 26 direct PDFs and 26 OpenDocument copies printed by LibreOffice. We inspected all seven Museum pages. For a table on a red picture, the page test measures black ink in the red channel so a red rectangle cannot pass as a letter or a border.

**Independent checks.** We also used desktop keystrokes to test all four two-window combinations on the installed program. The default Open dialog listed both newly named manuscripts. We waited 6.2 seconds after retrying a failed save, switched tabs, and checked the warning again. For a separate Word document created with python-docx, we imported a red picture and four fruit names, selected Save As in another folder and entered `Market.v2`. New processes opened `Market.v2.pretty.txt` and wrote PDF and OpenDocument copies. We rendered both and checked the heading, prose, red picture, all four cell labels and the last sentence. The OpenDocument table contained four editable cells. The original document and the unrelated blue picture beside it remained byte-identical. LibreOffice-generated Word and OpenDocument documents with pictures in paragraphs and table cells also passed.

**Timing and coverage.** The first full run exposed a test that assumed a dialog already had the keyboard. We now wait for the intended window before sending a key. An older window test also timed out once under concurrent load. We repeated the complete window suite on its own with Openbox, without a window manager and using Qt’s offscreen display. A writing area test sometimes read the line layout before the display processed a resize. Ten consecutive runs passed after synchronizing with the display. The final clean build passed the full suite. There are no outstanding Project 1 failures.

Follow desktop used simulated light and dark Qt palettes. We did not run Microsoft Word itself or test other operating systems in this session. No GitHub Actions run was started for Project 1. All six workflows remain manual. Project 2 covers the remaining eight findings in Markdown, editing and MacRoman conversion. Repeat the checks above on the combined build before Project 3.

## Run GitHub workflows only when needed · December 15, 2026

A push for a single export test also started a full build. All six workflows now wait for a manual request. GitHub no longer starts a run when someone creates a branch or tag, changes a document, pushes code, or opens or updates a pull request. We restored the README for visitors and moved the instructions for maintainers to [GitHub workflows](#github-workflows).

Local checks covered the six workflow definitions, the three build choices, the release workflow’s calls to the platform builds, and the eight tests in `tests/test-release-assets.py`.

## Public release of Pretty Writer™ 0.7.0 · December 14, 2026

The [reader guide](README.md) also supplies offline Help. Its nested Contents follows the heading levels. Install lists six downloads and their expected compatibility. Update explains how to replace an installed copy when a newer release arrives. Import and export now covers the old manuscript format alongside the other formats. The Help viewer opens the public guide when no local copy is installed. The [navigation tests](tests/qt/test-release31.cpp) and [release tests](tests/test-release-assets.py) check the links, headings, package names, and installation and update topics.

The first public FreeBSD 15 package is revision `0.7.0_1`, so `pkg` can upgrade the previous 0.7.0 trial package. The [installation test](packaging/unix/test-install.sh) saves a report for every FreeBSD version. Only the two 15.1 desktops also save detailed editing sessions. The keyboard tests use the same modifiers as the editor on each platform and check the shortcut labels Qt displays there. The writing area test selects locally installed fonts and checks their actual metrics before measuring the layout. The Windows and macOS installers include the Qt plug-ins for JPEG and GIF pictures and HTTPS connections. The [installed program](src/qt/packagesmoke.cpp) checks these features without contacting a website. The [port](packaging/openbsd/port/Makefile) and its [checksum](packaging/openbsd/port/distinfo) must match the exact sources used for publication. Later edits to the project record do not change the published source archive.

**Published release.** GitHub published [Pretty Writer™ 0.7.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.7.0) from [baabe83](https://github.com/AlfredoLlaquet/prettywriterapp/commit/baabe830d55195b793c0df3233a20d5429fbe485) as an immutable release. The [publisher](packaging/release/publish.sh) verified the signed build record, the release and its tag, then downloaded all six packages and the checksum list and compared them byte for byte with the tested files. The [OpenBSD checksum](packaging/openbsd/port/distinfo) matches the [published source archive](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/prettywriter-0.7.0.tar.xz). The reader guide and release notes link to the same six files. The online guide and this record were updated after publication.

GitHub displays the new description and fourteen topics. The [Pretty Text](https://github.com/AlfredoLlaquet/prettytext) and [Crumb Writer](https://github.com/AlfredoLlaquet/crumbwriter) changes affect documentation only. The published Pretty Text v2 specification and the existing Crumb Writer installers are unchanged.

| Download | Bytes | SHA-256 |
| --- | ---: | --- |
| [PrettyWriter-0.7.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/PrettyWriter-0.7.0-Linux-x86_64.flatpak) | 8,528,336 | `08751cbae7ad60505ef89873e5d0edfcda1550f5af719342860282399510953f` |
| [PrettyWriter-0.7.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/PrettyWriter-0.7.0-Windows-x64-Setup.exe) | 41,971,877 | `3cfb4f6606bd9320b5b3b0d5c6ae59b05a2aa6934bf40dcf5e361b00c5a63766` |
| [PrettyWriter-0.7.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/PrettyWriter-0.7.0-macOS-Universal.dmg) | 45,700,730 | `532776ee85aac5333372c703d52af31a8ef74105d6d01f505c3bf0d2cbf29be6` |
| [prettywriter-0.7.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/prettywriter-0.7.0-FreeBSD-14-amd64.pkg) | 2,478,918 | `c6e1f5d3982bb995bd96a5ffe1f27828b1dd464df35c1e85e1da634870a5a958` |
| [prettywriter-0.7.0.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/prettywriter-0.7.0.tgz) | 7,792,336 | `c1ba6e92bca66bd575daf5e35dbf8a8e3174ac2f3e212093dbb6d730a3be86c1` |
| [prettywriter-0.7.0_1-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.7.0/prettywriter-0.7.0_1-FreeBSD-15-amd64.pkg) | 2,434,185 | `20365f269353ede65843907291be9473415ec74fd711860425bfdd210fc86f70` |

**Candidate 1.** [08472df](https://github.com/AlfredoLlaquet/prettywriterapp/commit/08472df7366831532279b2c36411b69844faf908) — [49204175688 for desktop installers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49204175688), [49204172633 for duplicate build skipped by design](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49204172633), [49204172581 for manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49204172581). This build did not publish. OpenBSD rejected a non-ASCII trademark sign in the port description. Two Mac tests lost window activation after a menu closed. The Linux tests disagreed about Unicode whitespace and the Wayland check observed two deleted letters. Windows reported failed checks for saving an imported document, embedded text, scrolling and window sizes. The Windows appearance check timed out. The next candidate must address those results and pass the full release workflow.

Windows checkouts now preserve the line endings of the [notices](docs/Product-Notices.txt), the [format specification](docs/Pretty-Text-Format.txt), and the other text resources. The [Mac workflow](.github/workflows/macos.yml) uses a [Homebrew revision with Intel packages](https://github.com/Homebrew/homebrew-core/commit/45664e46330aca20130f0859d9909dec26ae9ae3) on the disposable Intel runner. The unpinned installation started compiling a separate toolchain. Check that the selected recipes still provide prebuilt packages when changing the revision. The installer must include the sources for the libraries actually shipped for each processor.

**Corrections after the first build.** The manuscript regression run passed. Both Windows installer tests reproduced the same error when an imported document needed a bookmarks file. [The companion writer](src/qt/formatcompanion.cpp) now renames its own flushed temporary file. On Windows, asking a second object to rename the same file left the first handle in the way. The destination must still be unused. Local tests covered saving, restoring drafts, and leaving an existing companion untouched.

- OpenBSD requires an ASCII [package description](packaging/openbsd/port/pkg/DESCR). Use “Pretty Writer (TM)” in that field. Keep the usual trademark in the program, documentation and artwork.
- On Linux with glibc the [word test](tests/test-crumb.c) checks GNU word boundaries, including four extra Unicode separators, separately from the rules shared with other versions of `wc`. The [Wayland test](tests/check-wayland.py) waits for the editor to handle each view switch and checks what Delete does before and after editing is enabled.
- The [menu tests](tests/qt/commandwindow.h) restore window activation if Qt leaves the hidden popup active without a desktop. The editor must still give focus to the correct control. The [appearance checks](tests/qt/gui-audit-windows.cpp) wait until each blocking menu or dialog starts handling events before taking a screenshot and closing it.
- The [writing area tests](tests/qt/test-writingarea.cpp) put wide panes inside a smaller window so the desktop cannot shrink them to fit the screen. The [Undo test](tests/qt/test-editor.cpp) waits for the scrollbar to appear before measuring wrapped lines. Both passed locally at 100%, 125%, and 150% scaling.

**Candidate 2.** [d8c5a8a](https://github.com/AlfredoLlaquet/prettywriterapp/commit/d8c5a8a70dbf7b862e7354f981e3314cd49baaa9) — [49206711199 for desktop installers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49206711199), [49206705918 for duplicate build skipped by design](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49206705918), [49206705800 for manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49206705800). This candidate did not publish. Both FreeBSD builds passed. Linux passed X11 and the Flatpak tests. OpenBSD installed, ran and removed the package. All 40 Windows editor tests and the clean installation, upgrade and removal tests passed. The Windows appearance check timed out after the spelling menu closed. Both Mac processors passed 39 tests and stopped at the same Recent Searches focus check. The Wayland event log shows that the X11 test driver added Alt to Ctrl+Shift+F9. The view never switched, so both Delete keys changed the text.

The third candidate supplied the physical F9 and F12 keys on the virtual X11 keyboard. Local Wayland verified both views, Delete and Undo. The Mac tests now check the search field after each recent-search popup closes, then check the return to the editor. The appearance test compares a new edit with the startup backup before changing fonts or editing companion files, and it records each group of checks. All 40 tests passed locally on X11. The additional appearance test passed at 1024 × 768 with 147 screenshots and 1,147 contrast measurements.

**Candidate 3.** [4395297](https://github.com/AlfredoLlaquet/prettywriterapp/commit/4395297685307c628edb2ea844482c8b0e34ebff) — [49208885811 for desktop installers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49208885811), [49208880616 for duplicate build skipped by design](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49208880616), [49208880622 for manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49208880622). This candidate did not publish. The manuscript suite, the Windows and macOS packages, the OpenBSD port, the Flatpak, and the clean FreeBSD 14.5 and standard 15.1 installations passed. The [FreeBSD 14.4 host](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49208885811/job/151393807050) requested obsolete Ubuntu packages and never started FreeBSD. Both BSD workflows now refresh the host package list first.

**Desktop checks.** The [second candidate’s file picker](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49206711199/job/151383013627) and [third candidate’s picture dialog](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49208885811/job/151393807068) closed before Wayland finished transferring focus. The file picker failure recurred locally on the 32nd attempt. The [installed editor test](tests/regression/driver.cpp) and [picture test](tests/regression/area-observations.h) now wait for the desktop to display the dialog and deliver keyboard focus. They never assign focus to the editor. After opening a file, the [file commands test](tests/regression/run.py) types through the focused control and undoes the character. On Plasma X11, the clipboard had changed owners by the time the test read the thirteenth example. The [publication test](tests/regression/literal-observations.h) now checks the first clipboard contents supplied by the editor after a single Ctrl+C. It records a second checksum when the shortcut finishes.

**Local verification.** The revised file picker passed 100 local Wayland runs and ten X11 runs. The combined picture and file tests then passed 35 times on Wayland and 12 on X11. All 620 clipboard comparisons matched in Writing View and Help.

**Candidate 4.** [99ad966](https://github.com/AlfredoLlaquet/prettywriterapp/commit/99ad966e6a6160ba78290573e1d18a6d82e05192) — [49215339913 for desktop installers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215339913), [49215336293 for duplicate build skipped by design](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215336293), [49215336322 for manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215336322). This candidate did not publish. [The FreeBSD 14.4 host](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215339913/job/151404453573) downloaded Ubuntu’s own package lists but an unrelated Microsoft repository returned HTTP 403. The job stopped before starting the virtual machine. GitHub declined a single-job retry while the run was active.

**BSD build hosts.** The [FreeBSD](.github/workflows/check.yml) and [OpenBSD](.github/workflows/openbsd.yml) jobs now refresh only the Ubuntu package list before installing the virtual machine software. They retain the other lists and leave package authentication unchanged. The four shell commands passed syntax checks. A local test with both package list formats confirmed that the package manager requested only the designated source. The program and its tests are unchanged from 99ad966.

**Candidate 5.** [3e58958](https://github.com/AlfredoLlaquet/prettywriterapp/commit/3e589583c6baa81eb0dc32d63fa45d428ca531b7) — [49215699238 for desktop installers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215699238), [49215694111 for duplicate build skipped by design](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215694111), [49215694073 for manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215694073). The FreeBSD and OpenBSD hosts passed the new setup step. The Flatpak built successfully. The [clean Linux installation host](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49215699238/job/151408022505) contacted the same Microsoft repository and received HTTP 403 before installing Flatpak. The previous installation host had received the package list. This candidate did not publish.

**Linux build hosts.** The Linux build and clean Flatpak installation now use the same Ubuntu-only refresh as the four BSD jobs. All six commands passed syntax checks. The two Debian containers use Debian’s repositories. This change affects build machines only.

**Candidate 6.** [baabe83](https://github.com/AlfredoLlaquet/prettywriterapp/commit/baabe830d55195b793c0df3233a20d5429fbe485) — [49216758280 for desktop installers](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49216758280), [49216753254 for duplicate build skipped by design](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49216753254), [49216753296 for manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49216753296). All native builds and installation tests passed. The FreeBSD 14 package was installed on 14.4 and 14.5. Both FreeBSD 15.1 installations verified editing under Wayland and X11. The OpenBSD 8.0 package was built from the port. The Flatpak, universal macOS disk image and Windows x64 installer passed their installation tests. Windows 11 on Arm also ran the x64 program. The independent manuscript tests passed. Both FreeBSD builds, both Mac builds, Linux, and Windows passed all 40 native tests. In all four FreeBSD 15.1 desktop sessions the picture, clipboard, and file picker checks passed. The larger Linux batch verified 72,507 actions in 40 generated editing sessions.

## Project 6 complete · Right-click menu, Command Palette and FreeBSD delivery · December 13, 2026

### Release status

**Pretty Writer™ 0.7.0 passed final verification on December 13, 2026.** The [FreeBSD build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315) and [independent manuscript regression tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725887) passed on [development source 4b99bec](https://github.com/AlfredoLlaquet/prettywriterapp/commit/4b99bec964d24deb29e0845a98043f3b1bbdc464). Later commits for Project 6 update only this record. This earlier test covered only the FreeBSD 15 amd64 package.

The [build archive](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315/artifacts/16685678358) contains `prettywriter-0.7.0-FreeBSD-15-amd64.pkg` (2,426,553 bytes). The package itself has SHA-256 `808a950f1b76ca61eb4bb8141e209dbebedcffe9d49bf7fa75d33d28760db0e0`. Both clean installations passed `prettywriter --smoke-test`. The package, executable and About dialog all reported version 0.7.0.

| Completed checks on 4b99bec | Results |
| --- | --- |
| [FreeBSD build and native appearance](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315/artifacts/16685693175) | FreeBSD 15.1-RELEASE-p6 passed 40 native test programs. All 1,144 contrast measurements in 150 screenshots met their respective minimums. All input reached the final body when Krohnkite resized a 3,371-crumb manuscript during typing. |
| [FreeBSD 15.1 amd64 with KDE Plasma 6.6.4](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315/artifacts/16687440133) | Qt 6.10.2 passed 217 launches on Wayland and 217 on X11. Every Wayland launch received a native Shift press and release on the first attempt. All three link edits returned focus to the manuscript on both desktops. |
| [Stock FreeBSD 15.1 amd64](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315/artifacts/16686641633) | Qt 6.12.1 passed 217 launches on Cage Wayland and 218 on X11. The three previously failing link cases passed. In the two-link test, editing the first named link placed the caret at 18, the next typed character moved it to 19, and Undo and reopening returned it to 18. The other link was unchanged. |
| [Independent regression results](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725887/artifacts/16685984055) | Linux X11 passed 40 native programs, 31 file-format cases, 215 installed candidate launches and two Project 4 comparisons. The separate 40 generated sessions checked 71,656 actions, including 2,048 distinctly seeded sequences. The command inventory matched all 300 names and identifiers. Earlier builds reproduced 40 defects and this candidate passed those same checks. |
| Independent package inspection | Both manifests identify the tested source, version 0.7.0 and FreeBSD 15 amd64. All 18 file digests and permissions matched. The executable contained exact copies of all ten checked resources, including the 122,888-byte guide, 44,540-byte reference, logo and notices. |

Each FreeBSD desktop ran two comparisons with Project 4. Across the four desktops, the new package passed 817 cases and 44 restarts. All 123,046 expected values matched across 12,179 steps. The four 49-step editing sessions matched the Linux results at every step. All 248 comparisons of text copied from Writing View and offline Help passed, including the complete 100-character C++ and JavaScript openings.

The four desktops passed all 192 menu captures in Light, Dark and Follow desktop, including normal and tiled windows at 100%, 125%, 150% and 200% and 14-point Noto Serif at 150%. All 500 suggestion comparisons preserved the glyph outlines and vertical position. The lowest contrast was 4.67 to 1. Checks also passed for 288 footers, 192 logos, 99 selected picture outlines, 199 block rules and 231 end markers.

### Verification history

[The first build](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49128348760) and [the first regression run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49128348708) both reported the same native assertion on [8324b03](https://github.com/AlfredoLlaquet/prettywriterapp/commit/8324b037066356e539dc14495b07ad6b67cbf85a). On FreeBSD and Linux under X11, the underline color field was visible but lacked keyboard focus at line 139 of `palette-controls.h`. The Linux installed sessions, appearance checks and format tests passed independently. The FreeBSD audit measured 1,144 contrasts across 150 images without a failure. The failed native suite prevented the clean installations from starting.

New Settings, color, Help and shortcut windows now request activation just as existing windows do. The control test waits for actual activation before sending keys and still checks focus on the underline field. All 11 menu groups passed locally after the change.

[003a50e](https://github.com/AlfredoLlaquet/prettywriterapp/commit/003a50e8e8a23f6bd6ca7bea475af5dbf785cb72) passed the previously failing native assertions, [Linux regressions](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49132761359), the [FreeBSD build and clean Plasma installation](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49132761381) and all stock X11 sessions. On [stock Cage Wayland with Qt 6.12.1](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49132761381/artifacts/16684184379), three right-click link edits ended without keyboard focus. At step 7 of `link-dialogs`, the manuscript, position and anchor matched at 24, but Qt had no focused widget after nine seconds. The bare and named two-link cases showed the same result at step 4. The team rejected that build.

The test could answer a dialog just three milliseconds after selecting a menu item. It now requires an exposed, active dialog with keyboard focus on the intended address field. After a dialog closes, the editor also checks whether any widget has focus on the next pass through the event loop and restores keyboard focus only if the same active window still targets that editor. The test types through the focused widget, undoes the extra character, saves and reopens both links. These cases and the full local suite passed.

On 4b99bec, [the first Plasma job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315/job/151155572682) could not download the virtual machine helper from GitHub after four retries (HTTP 403). No Plasma test started. [The retry](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49135725315/job/151157944388) installed the same package and passed on Wayland and X11.

### Decisions and changes

Three agents worked from the [tested Project 5 source](https://github.com/AlfredoLlaquet/prettywriterapp/commit/9627773289eff0cbf589a0ab974f811500eec775). The following commit through `da691ed` changed this guide alone. The coordinator and palette author agreed before implementation to look up existing command identifiers, check availability at the requested location and invoke the same command with that location. The third agent specified expected results independently and tested the installed program.

- A right-click records the manuscript, view, text revision, selection direction, keyboard focus and scroll position. Text commands use a selection under the pointer or a word. Paste uses the insertion point outside a selection. Objects have their own targets. Only whole-table actions appear on a shared border. Menu and Shift+F10 use the caret or selected object. Opening or dismissing the menu never needs a temporary edit.
- The palette searches current names, paths and familiar alternatives. Local preferences keep distinct recent commands. The palette filters them by availability at the captured location. Commands check that location again when invoked. A changed manuscript, view or selection cancels a stale action. Highlighting alone leaves the text revision unchanged.
- Writing View copies the same plain text, HTML and native formatting by all four routes. A copied address or fixed-width block leaves the original selection alone. Removing a named link keeps its words and emphasis. Deleting a picture removes only the reference. The README supplies the installed Help and the shortcut chart. The editor keeps the software license, the reference license and the existing trademark and warranty notices.
- The bundled [Pretty Text reference](docs/Pretty-Text-Format.txt) matches the [accepted publication](https://github.com/AlfredoLlaquet/prettytext/commit/309e39819d24d41d4a52e4fd23062dc2b19d2a61) and both branches of that repository. Its SHA-256 is `d4e287fad2bcf89d892847962cbafb3140994170f96a137a5f321cfd7b19d9cd`. The installed tests compare Writing View and offline Help with independent paragraph and clipboard expectations. Separate copies of the C++ and JavaScript openings must preserve every space and all 100 code points.

### Checks and failure evidence

The incoming program lacked the first Tools command, the palette shortcut and the picture address command. With a personal Ctrl+Alt+9 shortcut, the Settings test reached the term color field on Project 5 without opening the picker. Giving the button the name used by the command made the same test open the picker. During integration the hyperlink edit produced the right text at position 24 but left keyboard focus outside the manuscript. The fixed-width copy moved the caret from 106 to 105, and the block dialog lost focus at step 17 of the combined session. The tests now check focus and the exact editing position after those actions. The local installed session passed all 49 states. A separate local run checked 20,886 states in 2,048 repeatable sequences.

Run `make check` with a graphical desktop. Run `python3 tests/test-release-assets.py` to check version and packaging inputs. Build the independent driver with `sh tests/installed-editing.sh build /tmp/driver`. Run `python3 /tmp/driver/run.py /usr/local/bin/prettywriter /tmp/evidence --seed 5659` against the installation. Use `--case menus` for the targeted sessions, `--case menu-appearance` for the two menus and `--case menu-sequences --operations 2048` for the larger generated set. A failure records the initial manuscript, seed and first differing state for replay. The manuscript regression workflow runs eight batches of 256 sequences alongside the earlier generated tests. It also runs the earlier failure examples and external file readers even if one session fails.

The FreeBSD workflow builds one package, checks a clean installation with KDE Plasma and a separate installation with stock packages, and runs Wayland before X11. Inspect the reported platform, scale and screenshots for Light, Dark and Follow desktop, normal and tiled widths, and 100%, 125%, 150% and 200% including 14-point Noto Serif at 150%. The separate platform checks on other systems remain due before a future cross-platform release.

## Project 5 complete · Text rendering and appearance · December 13, 2026

Project 6 can start from [tested development source 9627773](https://github.com/AlfredoLlaquet/prettywriterapp/commit/9627773289eff0cbf589a0ab974f811500eec775) and the following updates to this guide. The [FreeBSD build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159464) and [manuscript regression tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159462) passed on that source. Keep using the displayed positions for mouse and keyboard commands, including positions in table cells and beside pictures. Project 6 handles delivery of version 0.7.0.

The only application package is [prettywriter-0.7.0-FreeBSD-15-amd64.pkg in the test ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159464/artifacts/16680640704). Its SHA-256 is `9dc36d0ca3cca6d0d9592bcbc9a6787cf031d7464c672f638ac1cefca056d0f0`. The manifest identifies the tested source and FreeBSD 15 amd64. All 18 installed files matched their checksums. The executable contains one copy of the original logo and no copy of the retired font or separate completion label. Its 116,810 bytes of offline Help match the reader guide. Both copies of the 44,540-byte format reference match the copy in [Pretty Text](https://github.com/AlfredoLlaquet/prettytext).

| Evidence | Verified result |
| --- | --- |
| [Clean FreeBSD 15.1 amd64 with KDE Plasma 6.6.4](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159464/artifacts/16680063751) | Qt 6.10.2 passed 180 sessions on Wayland and 180 on X11. Each Wayland session received a native Shift press and release on the first attempt. On Wayland, both previously failing windows reached 350 pixels after Help closed and kept focus. On X11 in Follow desktop the narrow About dialog measured 286 × 631 and displayed the full logo. |
| [Clean FreeBSD 15.1 amd64 with stock packages](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159464/artifacts/16680063496) | Qt 6.12.1 passed 180 sessions on Cage 0.3.1 under Wayland and 181 on X11. Moving an open editor between virtual displays at 100%, 150% and back preserved selection, mouse targets, picture outlines, block rules, writing width and saved text. |
| [FreeBSD build and appearance audit](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159464/artifacts/16680098656) | FreeBSD 15.1-RELEASE-p6 passed 39 test programs. The audit recorded 150 images and 1,114 passing color measurements. KWin and Krohnkite resized a 3,371-crumb collection from 640 to 1,280 pixels during typing. The last crumb received every keystroke. |
| [Manuscript and export tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49122159462/artifacts/16679899831) | All 180 Linux sessions passed, including the two Project 4 comparisons. The 32 generated sessions checked 50,679 editing actions. The suite reproduced 40 earlier failures and checked their fixes. All 31 manuscript comparisons and 16 title exports matched Project 4. The comparison ignored temporary picture directories in HTML and checked PDF text, positions, fonts, sizes and styles. |

Both clean installations passed `prettywriter --smoke-test` and ran Wayland before X11. The virtual desktops covered Light, Dark and Follow desktop, normal and narrow windows, and 100%, 125%, 150% and 200% scaling. The four desktop configurations together covered 713 launches of the new application and eight of Project 4. Every one of the 104,312 expected values matched across 10,117 recorded steps. The installers preserved the manuscripts, companion files and settings through removal.

On Plasma Wayland with 14-point Noto Serif at 150%, accepting the ending of *María* in Project 4 moved its top edge from physical pixel 21 to 20 and changed 237 outline pixels. The corrected ending stayed at pixel 20. Both versions of the comparison are in the Plasma archive under `wayland/rendering-appearance/incoming-150` and `wayland/rendering-appearance/corrected-150`. The two images in each directory are `end-suggested.png` and `end-accepted.png`. The corrected suggestion and proposed list number both used `#60666b` on `#f7f7f7`.

A separate reading of the captured FreeBSD pixels confirmed zero movement, unchanged outlines and the same ink as the proposed list number in all 500 comparisons. The lowest contrast measured 4.67:1 for suggestions and 6.35:1 for the footer across 288 captures. The previous footer measured 1.20:1 after the desktop palette changed. All 192 About and Help logo captures retained the complete trademark. The tests covered clicks, keyboard activation, hover, focus and restoring the footer after a movement command.

The stock test desktop now includes Noto Serif. The picture in a table moved one pixel left at 100% and two at 150% compared with the earlier archive. Four additional local sessions isolated the font choice. With Noto Serif both versions placed the picture at horizontal pixels 15, 22 and 15 during the display changes. With DejaVu Serif both placed it at 16, 24 and 16. The picture sizes, positions and wrapping agreed for each font.

### Project 5 verification history

The three agents started from the tested [Project 4 source](https://github.com/AlfredoLlaquet/prettywriterapp/commit/8ae7257f31a93f3431b7514a752027be86025982). The intervening changes through `18bc7a8` affected only this guide.

[Development source 074bd38](https://github.com/AlfredoLlaquet/prettywriterapp/commit/074bd38df99a970bde229f20af8e6d7332dbe8db) started [FreeBSD run 49113089406](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49113089406) and [manuscript regression run 49113089404](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49113089404). The manuscript suite passed 180 installed sessions and 51,374 generated actions. All 16 title exports retained the Project 4 formatting. The FreeBSD build and the clean stock installation passed. All four FreeBSD sessions passed the autocomplete comparisons. The [Plasma captures](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49113089406/artifacts/16676727235) showed three window sizing failures.

- On X11 in Follow desktop at 100%, step 5 captured a 286 × 548 About dialog. The bottom of the logo was missing. The header now reserves its full two-row height as soon as the title moves above the logo. It releases that space when the dialog widens. A regression test failed on the earlier build and passed at all four scales after the change.
- On Wayland in Light at 100% and Dark at 200%, step 7 after closing Help reported a width of 1,140 instead of 350. The test driver now waits for exposed windows to hold their dimensions across frames. It requests the width again once if the desktop restores the old size. The test still requires the exact window width, keyboard focus, readable footer and complete artwork. The updated Make suite, 40 CMake tests, seven release checks, installation and smoke test passed locally.

[Development source bca8d70](https://github.com/AlfredoLlaquet/prettywriterapp/commit/bca8d7054a412d1902dcaf76dc3ebe638f96df82) started [FreeBSD run 49111342065](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49111342065) and [manuscript regression run 49111342067](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49111342067). Eight local generated batches passed 50,304 expected states in 32 sequences on the smaller display. The first runs exposed two issues.

- The title test stopped at line 319 on both FreeBSD and Linux when it checked the wrapping of an unmeasured source block. The test now verifies the line count, complete suggested wording and actual glyph family in the displayed title layout before and after the writer changes fonts.
- At step 7 of the accented and Arabic tests, switching to Pretty Text left the caret at the right manuscript position but reported its coordinates without the fitted left margin. The generated view switches failed for the same reason. A 1280 × 1024 local display reproduced all three failures. Both views now translate the input method’s anchor and caret into editor coordinates. The same cases passed, including a new test with a 352-pixel writing area in a 1060-pixel editor.

An additional check on `bca8d70` found Page Down moved from horizontal pixel 57 to 218 beside a long hidden address. It also found three incorrect character bounds in two Arabic examples. The editor now pages by visible rows at the original horizontal position. Screen readers use the displayed glyph bounds and separate positions within a joined glyph. Three pages down and back kept the caret at 57. Every tested character led back to its own position. The revised Make suite, 40 CMake tests, seven release-asset checks, local installation, 91 editing sessions and 79 appearance sessions passed. The focused writing-area and text tests passed at all four scales. Another eight generated batches on the wider display passed 50,620 expected states in 32 sequences.

### Project 5 decisions and local evidence

- Writing View shapes the visible text of a paragraph or cell. Use the same positions for painting, the caret, mouse input, selection, input methods, visual movement and assistive technology. Each picture occupies one position. Keep the fixed-width body literal. Pretty Text and Undo still use the same source document. The application no longer bundles a typeface to hide source marks.
- For a unique completion, shape the proposed ending with the prefix and change the ink after shaping. This preserves joined letters and line breaks. Only acceptance edits the manuscript. A proposed list number uses the same color on the same paper. Keep a readable theme suggestion when its contrast is at most 85% of ordinary text contrast. Otherwise choose the closest 8-bit mixture to two thirds of the contrast interval, with the 4.5:1 floor when ordinary text reaches 6:1.
- The footer checks its actual background on palette changes. The README, offline Help and About use the same supplied transparent logo with the trademark intact. Give the full-size link an accessible action name. Keep the artwork decorative and the creator credit separate.
- On Linux with Qt 6.8.2 offscreen, the incoming and integrated Make suites passed. All 40 integrated CMake tests, seven release-asset checks and 91 scripted editing cases with seed 5659 passed. At 14 points and 150%, the incoming Noto Serif ending moved up from physical pixel 21 to 20 on acceptance. The revised ending stayed at 20. All 125 comparisons retained the same outlines and proposed-number color. The lowest measured contrast was 5.079:1 for endings and 6.346:1 across 72 footer captures. The incoming dark footer measured 1.521:1. The local installation passed `prettywriter --smoke-test`.
- During integration, the tests caught a distant caret after resizing, six pixels painted twice at a wrap, navigation beyond a selected picture and a stale scrollbar for long fixed-width blocks. The editor now measures the destination page, uses disjoint ink regions, preserves picture movement at the boundary and updates the scroll range when literal lines wrap. All 18 writing-area sessions, 12 literal-appearance sessions, 10 new editing sessions and 43 new appearance sessions passed locally. The installed tests record the accessible text and image geometry. On the live development page, GitHub displayed the complete 150 × 150 logo at the upper right with 20 pixels of left padding, an empty image description, no tooltip and the accessible link name “Open the full-size image.” The browser check used the light theme. The local guide rendering covered both light and dark. In 48 checks of the installed Linux application, the accessibility interface exposed only the title and BSD first button in the About header. Help reported an unnamed object followed by the title and credits. The checks inspected accessibility data without recording synthesized speech.
- Side-by-side local tests of Projects 4 and 5 used identical fonts. They matched the fitted width after accounting for the scrollbar, the dimensions of all 24 picture selections, 49 fixed-width wrapping and rule checks, and 92 editing states for tables, pictures and literal text. The input method now receives the visible cell or picture rectangle. An in-memory test on a long collection checked 84 caret targets across three window widths and four scales. All 12 edits followed by a view switch and Undo reproduced the original UTF-8 bytes.

The [Project 5 file map](#project-5-rendering-and-appearance-files) identifies the implementation, tests and documentation.

## Project 4 complete · December 13, 2026

Project 5 can start from [tested development source 8ae7257](https://github.com/AlfredoLlaquet/prettywriterapp/commit/8ae7257f31a93f3431b7514a752027be86025982) and the following documentation updates. Use the same line breaks, caret positions, picture rectangles and title measurements when drawing inline suggestions. The [FreeBSD build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426938) and [independent regression tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426934) passed on this source. Version 0.7.0 remains in development. Project 6 will deliver the release.

The only application package is [prettywriter-0.7.0-FreeBSD-15-amd64.pkg in the test ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426938/artifacts/16673445906). Its SHA-256 is `8d3b1d7ac34e577364c051ac6b9929ee84bcb086fec042ac18cf3e722c84ba10`. The two manifests identify the tested commit, version, architecture and licenses. The checks verified the FreeBSD executable, permissions and all 18 installed files. The 114,239 bytes of offline Help match the reader guide. The installed and embedded copies of the Pretty Text reference match all 44,540 bytes on both branches of [Pretty Text at 309e398](https://github.com/AlfredoLlaquet/prettytext/commit/309e39819d24d41d4a52e4fd23062dc2b19d2a61).

| Evidence | Verified result |
| --- | --- |
| [Clean FreeBSD 15.1 amd64 with Plasma 6.6.4](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426938/artifacts/16673197895) | Qt 6.10.2 passed 127 launches on Wayland and 127 on X11. The startup window received six Shift presses and releases without losing focus. Every Wayland editor received its own press and release on the first attempt. All 16 screenshots of the Settings window showed “Settings — Pretty Writer™” once in the title bar. The desktop reported the same caption. |
| [Clean FreeBSD 15.1 amd64 with stock packages](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426938/artifacts/16673447070) | Qt 6.12.1 passed 127 launches under Cage on Wayland and 128 on X11. Moving an open editor between virtual displays at 100%, 150% and back changed the writing width from 960 to 734 to 960 logical pixels. The selected words, mouse targets, table picture, block rule, copy hint and marker matched at every stop. Saving and reopening preserved the final edit and companion files. |
| [FreeBSD appearance reports](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426938/artifacts/16673485678) | All 39 test programs passed. The appearance audit recorded 1,112 measurements and 150 screenshots without errors. KWin and Krohnkite resized a 3,371-crumb collection from 640 to 1,280 pixels while typing. The last crumb received every keystroke. |
| [Independent editing and export checks](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/49105426934/artifacts/16673860665) | The independent suite verified 127 launches, 40,905 recorded actions in 24 generated sequences and 40 before-and-after checks, including 11 against Project 3. The 16 DOCX, ODT, HTML and PDF exports retained the chosen family for all six title levels, the body font and italics in both views. Changing picture spacing from 0% to 25% left the exported content and manuscript bytes unchanged. |

The four FreeBSD sessions used virtual displays. Across 509 launches, the verifier compared 5,465 observed states and 47,948 expected values. The checks covered Light, Dark and Follow desktop, normal and narrow windows, and 100%, 125%, 150% and 200% scaling. The end label matched the center exactly in all 227 measurements. The tests verified 175 width measurements, 99 picture outlines and 195 continuous block rules. All 144 Navigation toggles preserved keyboard focus, including 32 checks of typing immediately after opening the panel. Both picture examples closed and reopened twice on every desktop.

Each desktop displayed all 323 reference paragraphs in Writing View and Help. Both readers copied all 29 examples exactly. The 232 clipboard comparisons include 58 native Ctrl+C operations on Plasma X11. Both Wayland installations opened the sample manuscript and produced byte-identical backups. No Project 4 checks remain open.

### Project 4 implementation and verification history

Project 4 began at the Project 3 handoff, `1486e07`. The original three agents integrated the writing area, title typeface, picture editing and end marker. The incoming and integrated Make suites and all 40 integrated CMake tests passed locally. Run focus tests one at a time on a shared display. The 18 editing scenarios, Settings restart, 12 theme and scale combinations, 16 title exports and 11 comparisons with Project 3 passed. On Linux, the team moved an open window between virtual displays at 100% and 150% and checked the visible targets and manuscript bytes.

The initial [FreeBSD run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48896742546) and [regression run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48896742552) used `9d62b45`. In the full editing session the earlier image status check requested a caret inside a picture reference. Writing View correctly moved the caret past the closing circle. The corrected check verifies the status at the opening circle. A separate test checks that the internal position moves past the reference. No application code changed for this correction.

[Source 77ba9c2](https://github.com/AlfredoLlaquet/prettywriterapp/commit/77ba9c2675c84acd06b2cf817982fb69a7ca7555) passed [the independent tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48898014070) and built the FreeBSD package. The [installed checks](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48898014117) found three problems on clean FreeBSD 15.1 amd64.

- On Plasma Wayland at 100%, both single-paragraph picture examples passed Save at step 9. The process stopped on signal 11 while closing the tab at step 10. Both examples also failed on the preceding build. The logs contain no stack trace.
- On Plasma X11 at 150%, the desktop returned 749 logical pixels when the test requested 750 at step 6 in both modes.
- On stock Wayland at 150%, the scrollbar narrowed the Generic source viewport from 748 to 734 logical pixels. At step 21 the marker was still centered at physical pixel 561 instead of 550.5.

**December 12 · Resuming from `3a52d09`.** `src/qt/manuscripteditor.cpp` now detaches the syntax highlighter while the fonts and illustrated layout are still available. The tab crashes have not recurred in the repeated closing tests. The original failures had no stack trace, so their precise cause remains unconfirmed. `editorviewport.cpp` updates the marker width during a resize, before the next repaint. `tests/qt/test-writingarea.cpp` checks that interval. The installed tests hold the requested tile at 750 logical pixels, keep the one-physical-pixel marker limit and close and reopen both picture examples twice. If execution stops, `run.py` keeps the interrupted step and collects a stack trace when FreeBSD supplies a core dump and LLDB.

[Source 9c7a363](https://github.com/AlfredoLlaquet/prettywriterapp/commit/9c7a363013784b6d646990f2005a708d5372ffe2) passed [regression run 48909620474](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48909620474). In [FreeBSD run 48909620551](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48909620551), both picture examples closed and reopened twice on each Plasma desktop. The 750-pixel checks passed in both modes, and all 112 Plasma marker measurements matched their centers exactly. On Plasma Wayland at 100%, step 2 of `insert-and-navigate` found the right picture, selection, text and status. The editor still lacked keyboard focus at the end of the test's 140-millisecond interval.

**December 12 · Keyboard focus after the image dialog.** Starting from `0811c0d`, `src/qt/referencecommands.cpp` returns keyboard focus to the original editor after insertion or cancellation when that manuscript is still active. The reader guide and offline Help describe the result. The driver no longer activates the manuscript window on behalf of the application after the dialog closes. It waits for the desktop and checks editor focus and the exact selection before sending another keystroke.

[Source 7fc21f4](https://github.com/AlfredoLlaquet/prettywriterapp/commit/7fc21f482ff9f864a5bdcbe3b81dd959c0a952f6) passed [FreeBSD run 48912048431](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48912048431) and [regression run 48912048421](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48912048421). The package passed 508 launches across the four installed sessions. All 224 measurements placed the end label exactly at the center of the writing area. Both picture examples closed and reopened twice on every desktop, the keyboard focus checks passed and all 16 Plasma screenshots showed the same Settings caption. The 18 installed files matched the package manifest.

**December 12 · Moving between displays.** The FreeBSD checks above changed scale between launches. The earlier test that moved one window ran on Linux. On the stock FreeBSD installation, [source e69054f](https://github.com/AlfredoLlaquet/prettywriterapp/commit/e69054f1c1953add8567b4c101ba1746d6075bb4) passed all 35 steps in one open window. Its writing area went from 960 logical pixels to 734 and back to 960. The picture in the table measured 96 × 64, 144 × 96 and 96 × 64 physical pixels. The selection, block rule, copy hint, marker and saved manuscript all matched. [Regression run 48916285154](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48916285154) passed. [FreeBSD run 48916285218](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48916285218) passed the build and three installed sessions. In [the Plasma results](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48916285218/artifacts/16591487421), Wayland at 100% showed Navigation but reported no editor focus after F9 at step 8 of `generic-sidebar-100`. The screenshot and trace do not identify the focus owner.

**December 12 · Keep typing after opening a panel.** Starting from `6e2ca8a`, the editor keeps the manuscript as the keyboard target when the writer opens either panel while typing. Commands that deliberately focus a search field still do so. The reader guide and offline Help explain both shortcuts. The revised checks repeat the original steps, wait for the panel and focus together, record any initial loss of focus and type through the focused widget immediately after F9. The driver leaves keyboard focus to the application.

[Source 13b2d46](https://github.com/AlfredoLlaquet/prettywriterapp/commit/13b2d46861cdd4a90a05b0a1749b1cdb7c30d033) passed [regression run 48919343795](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48919343795). In [FreeBSD run 48919343803](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48919343803), all four desktops passed all 144 Navigation toggles, including 32 checks of typing immediately after opening the panel. On [Plasma X11](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48919343803/artifacts/16593726765), the separate publication check stopped at the first example, “The Moon Ferry.” The selection matched the expected 202 characters and SHA-256. Qt reported that it could not take ownership of the X11 selection. The test called Copy directly. The process log did not identify the other owner.

**December 12 · Copying the published examples.** After `d4d5a4a`, only the tests and this guide changed. The isolated Plasma X11 test sends Ctrl+C once per example, waits for the clipboard to change and checks its contents against the independent SHA-256. Other desktops invoke Copy directly. All record the expected and observed hashes for both Writing View and Help. The X11 script retains the appearance evidence even if an editing check fails and preserves the failure status.

**December 13 · Repeat only the Plasma installation.** [Source 2c0a5ba](https://github.com/AlfredoLlaquet/prettywriterapp/commit/2c0a5ba26b7413e8fcb2a6624d751af367e5ca4d) passed [regression run 48922545085](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48922545085), the FreeBSD build and the stock installation in [run 48922545040](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48922545040). In the [first Plasma job](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48922545040/job/150474969324), all 58 X11 copies matched. All 127 X11 sessions and 126 of 127 Wayland sessions passed. Before the first editing step of `generic-sidebar-100`, Wayland delivered a native Shift press but no release. The evidence is in `wayland/area/generic-sidebar-100/native-input.json`. [Attempt 2, Plasma job 151049390546](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48922545040/job/151049390546) used the same package. The first Wayland scenario received the key pair, but its window became inactive while resizing at step 6. The editor was still the keyboard target in that window. No control in the application had gained focus. Both attempts failed in the first Wayland scenario and passed every other editing scenario.

**December 13 · Wait for the Plasma desktop before editing.** The first frame confirms that Plasma can draw. It does not confirm that Plasma can deliver keyboard input continuously. From `9f28570`, the test opens a disposable Wayland window on the private display before any manuscript test. That window must retain focus for six complete Shift presses and releases a second apart. Only the startup window may be reopened, up to five attempts. Every actual editor must still receive its own native key press and release on its first launch. The test saves the result in `plasma-keyboard.log`. No application code changed. The shell checks covered a ready desktop, delayed readiness, persistent failure and the stock desktop. The final FreeBSD job passed the startup check on its first attempt. The earlier failed resize and sidebar steps both retained focus, with the window at 750 logical pixels.

## Project 3 complete · December 11, 2026

Project 4 starts from [tested development source cf0418f](https://github.com/AlfredoLlaquet/prettywriterapp/commit/cf0418fbdaf6364f19f5422ebf260f1e80c14f44) and the following documentation commit. Project 3 delivered amended Pretty Text v2 block boundaries, literal editing, Enter behavior and whitespace reports. The application stays at version 0.7.0. The [FreeBSD build and installed-package tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864379) and [independent regression tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864361) passed on that source.

The only application package is [prettywriter-0.7.0-FreeBSD-15-amd64.pkg in the build ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864379/artifacts/16562712853). Its SHA-256 is `bd4682ac9af8a96097a54964fc58670210a714ecafc477735a456e95e3a7a0c4`. Two agents verified all 18 installed files, the FreeBSD executable and its source annotation.

The published reference in `AlfredoLlaquet/prettytext` came from [309e398](https://github.com/AlfredoLlaquet/prettytext/commit/309e39819d24d41d4a52e4fd23062dc2b19d2a61). The publication agent fetched both files and the copy in the tested application. All 44,540 bytes match. The Git blob is `0628b727c52846a77b229823caef101f44541140` and the SHA-256 is `d4e287fad2bcf89d892847962cbafb3140994170f96a137a5f321cfd7b19d9cd`. The installed package contains those same bytes. Writing View and Help each displayed all 323 expected paragraphs and both intended links, and copied all 29 examples exactly on every tested desktop.

| Evidence | Verified result |
| --- | --- |
| [Clean FreeBSD 15.1 amd64, KDE Plasma](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864379/artifacts/16561399794) | The package passed its smoke test and 87 scenarios plus nine restarts on Wayland, then on X11, using Qt 6.10.2. The verifier compared 913 observed states on Wayland and 846 on X11. All 96 Wayland launches recorded a native key press and release. |
| [Clean FreeBSD 15.1 amd64, stock packages](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864379/artifacts/16560574738) | Qt 6.12.1 passed the same 96 launches on each display system, with 902 observed states on Wayland and 860 on X11. Both clean installations preserved the manuscripts and companions through package removal. |
| [Native appearance reports](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864379/artifacts/16562627987) | The build retained 150 screenshots and 1,104 measurements. Each installed desktop also passed 48 checks of the uninterrupted block rule across wrapped and blank lines, including after scrolling, in Light, Dark and Follow desktop, at both window widths and at 100%, 125%, 150% and 200%. All eight literal Enter cases left the next line visibly empty. |
| [Linux editing and file evidence](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48857864361/artifacts/16562359935) | The installed executable passed 87 scenarios and nine restarts. The independent suite checked 15 import/export cases, 4,096 generated editing operations across eight seeds and 29 before-and-after comparisons. |

Across the four FreeBSD sessions, the independent verifier checked 384 launches, 3,521 observed states and 26,302 expected fields on virtual displays.

All 38 incoming CMake suites passed on the [Project 2 handoff](https://github.com/AlfredoLlaquet/prettywriterapp/commit/cd2a3e51f5057f01d7c6064a1890dc4c3ddfdce1). All 39 final CMake suites and the GNU Make test targets passed. The inherited Crumb Writer import test opened the v1 manuscript and its four authored companions, then checked the originals and the converted files. The first implementation, [d3254c0](https://github.com/AlfredoLlaquet/prettywriterapp/commit/d3254c01fbde18664844035da960a8db4a220266), reproduced four additional failures with bold spaces and Apply All in Find and Replace. The [next Linux run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48856305667) caught a link dependency omitted by the standalone Make target. Keep count maintenance independent of the editor’s text conversion code. The final tests exercised both build systems and the installed package.

## Project 2 complete · December 11, 2026

Project 2 delivered the editing commands, view switching, clipboard feedback and crumb counts. Project 3 starts from this verified development build. Project 2 began at [45970d8](https://github.com/AlfredoLlaquet/prettywriterapp/commit/45970d828ee2c3d6f1b2287879b78aab53ac84e6). The [tested source e3f8075](https://github.com/AlfredoLlaquet/prettywriterapp/commit/e3f8075a6d42ff2bf91d79923e1ed291e6b41051) passed the [FreeBSD build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074737) and the [independent regression tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074682). The documentation commit that follows records the results. The application version is 0.7.0.

Install the [FreeBSD 15 amd64 package](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074737/artifacts/16557485173) to reproduce this build. The SHA-256 of `prettywriter-0.7.0-FreeBSD-15-amd64.pkg` is `1fe7ba4d6fd809e9814bb3b9dc2907137dd9bfcd1df2b289d0a58fbc2b0bc1d4`. Both agents checked its source annotation, executable, documentation and all 18 installed files.

| Test evidence | What passed |
| --- | --- |
| [FreeBSD 15.1 amd64 with KDE Plasma](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074737/artifacts/16556967313) | The installed editor passed 45 scenarios and nine restarts under Wayland, then under X11. KWin delivered a native Shift press and release to each of the 54 Wayland processes. The tests compared 644 observed states on Wayland and 537 on X11. |
| [Stock FreeBSD 15.1 amd64](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074737/artifacts/16556886250) | The same package passed the same 54 launches on each display system, with 493 observed states on Wayland and 560 on X11. The tests checked the installed editor, its backups, and preservation of the writer’s files after uninstalling. |
| [Appearance reports](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074737/artifacts/16556341296) | The native audit retained 150 screenshots and 1,104 measurements. On each installed desktop, 120 additional screenshots cover normal and narrow windows, Light, Dark and Follow desktop, and display scales of 100%, 125%, 150% and 200%. |
| [Linux editing and file tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48844074682/artifacts/16557415483) | The independent suite checked 15 import and export cases, 2,048 generated operations across eight seeds, and 16 identical tests that failed on the Project 1 source and passed on the Project 2 source. The local CMake build passed all 38 suites. |

The four FreeBSD sessions used virtual displays. Across 216 launches, the independent verifier compared 2,234 observed editing steps and 20,612 individual fields with the expected results. The [command inventory](tests/regression/command-coverage.tsv) distinguishes registry checks from functional tests and identifies the project assigned to each command.

Project 2 changed two menu directions in [the published Pretty Text specification](https://github.com/AlfredoLlaquet/prettytext/commit/a8a8a9cfb5fa76aec3ac62a04accff54dee99c71). The complete specification is byte-identical in the application and on both prettytext branches. Its Git blob is `9fb037b7dc7196fb8dac80884ee6dd89fbfd072f`. Project 3 owns the format amendment. See the [editing decisions](#change-history) and the [file map](#project-2-editing-and-verification-files) for the commands and tests.

## Project 1 complete · December 11, 2026

The Project 1 source was [`e4403ab7a87b35049f00155818d7158e7354b471`](https://github.com/AlfredoLlaquet/prettywriterapp/commit/e4403ab7a87b35049f00155818d7158e7354b471). The following documentation commit records these results and adds the verified download link. Preserve that commit and any subsequent work. The intermediate build stays at 0.7.0. Project 1 made no change to `main` or to the Pretty Text specification.

[FreeBSD build and installation run 48809858516](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858516) and [independent regression run 48809858195](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858195) passed at that source revision. The only application package was [`prettywriter-0.7.0-FreeBSD-15-amd64.pkg` in the build ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858516/artifacts/16535998126). Its SHA-256 checksum is `cbc4fa12fd7e660aa0bc05c3daa8e47d09df9898347f61d55ea68ace523c91e9`. Both agents verified the source annotation, executable and all 18 installed files.

| Evidence | Verified result |
| --- | --- |
| [FreeBSD 15.1 amd64 with Plasma](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858516/artifacts/16537628852) | All 15 installed scenarios and nine restarts passed on Wayland, then again on X11. Qt 6.10.2 recorded 360 and 408 editor states respectively. |
| [Stock FreeBSD 15.1 amd64](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858516/artifacts/16536918267) | The same package passed all 15 scenarios and nine restarts on each display system. Qt 6.12.1 recorded 227 Wayland and 225 X11 states. Both installations preserved the manuscripts, companions and preferences after removal. |
| [Native appearance reports](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858516/artifacts/16535613374) | The Light, Dark and Follow desktop reports contain 1,108 measurements and 150 screenshots with no reported errors. The installed screenshots show all three Unsaved Changes buttons. |
| [Linux editing, file and visual tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48809858195/artifacts/16537601011) | All 36 inherited suites, 15 installed scenarios and 15 import and export cases passed. Eight new seeds produced 2,048 operations and 26,668 observations. The tests caught the incoming dialog labels and a deliberately wrong first step. At 100% and 150% scaling they also caught deliberately missing suggestion text, a one-pixel shift and low footer contrast. The rendering changes belong to Project 5. |

The four FreeBSD configurations used virtual displays and automated Qt input. Across 96 launches, the driver checked 1,220 editor states. Plasma Wayland reported that the simulated menus could not take exclusive control of the pointer. The commands ran and produced the expected results. These tests do not establish how a physical mouse interacts with those menus. Retain the distinction when adding mouse tests in Project 6.

Start the [regression workflow](.github/workflows/regression.yml) manually when a change needs the full batch of generated editing sessions. Use the [command inventory](tests/regression/command-coverage.tsv) to add the next project's tests. Run `make check`, extend the independent cases and review both workflows before handing over the next project. The installed traces and screenshots have limited retention. To reproduce them, use the test commands in the two workflows with the matching source commit. The bundled reference and both branches of `AlfredoLlaquet/prettytext` have the same Git blob, `673c90cac29358256a2245e5f9e7c5b57d8f524a`.

## Current development guide

Pretty Writer™ continues Crumb Writer 4.1.3 from commit [2e1e85d](https://github.com/AlfredoLlaquet/crumbwriter/tree/2e1e85d82920cf66d398d7a0b4e84593e95b0a38). Use the Crumb Writer reference when reviewing inherited behavior. The [reader manual](README.md) also supplies offline Help. The [Pretty Text v2 specification](docs/Pretty-Text-Format.txt) gives exact manuscript syntax and examples.

- [Decisions and maintenance directives](#decisions-and-maintenance-directives) · [Pretty Writer™ decisions](#decisions-and-implementation) · [Working rules](#software-project-working-rules)
- [Build and verification](#build-and-verification) · [Change history](#change-history) · [Current repository file map](#repository-file-map)
- [Crumb Writer decisions at the fork](#decisions-at-the-fork) · [Original release history](#crumb-writer-change-history) · [Version 4](#version-4-development-guide) · [Version 3.3](#version-33-implementation-guide)
- [Historical search](#search-and-replacement) · [Writing panels](#characters-and-recurring) · [Word counts](#word-counts-statistics-and-daily-totals) · [Save and recovery](#saving-closing-and-recovery) · [Native appearance checks](#visual-checks-for-controls-and-windows)

## Decisions and maintenance directives

Before starting a workflow, the coordinating agent must make sure everyone has committed and pushed their work. Record the current revision, unfinished work, unresolved problems, pending tests, and next step here and push that record before the run. As soon as GitHub assigns a run ID, add the ID and a link to the run to the same entry. Replace the pending status with verified results when the work finishes. Documentation updates need no special commit message.

Read this document before changing the repository. When changing behavior, record the change, date, affected files and verification here. Keep private discussions out of published material. Update the file map in the same change. The README is for visitors and doubles as offline Help for writers. Update it when a change affects those readers. Keep instructions for maintaining the repository, running GitHub Actions, and publishing releases in BETTER_AGENTS.md. Keep the earlier decision and identify what superseded it. For a continuation, compare the previous guide and its actual implementation before retiring a feature, test or instruction.

| Inherited decision and reason | How it applies in Pretty Writer™ | Files and checks |
| --- | --- | --- |
| The November 30 consolidation made one maintenance guide responsible for the project record, technical reference and file map. | Keep this document’s prescribed opening verbatim, and keep the one-sentence pointer in the root AGENTS.md. The reader manual opens with the project title, the exact bold-name attribution and original logo. It explains installation and use, then gives the prescribed **About the Author** immediately before the final **Nerd Section**. This replaces the earlier instruction to end the README with an invitation to read The Crumbs. If a manual is renamed, update its links, embedded resource, both installation rules (Make and CMake), and the tests for the installed paths. | [Agent pointer](AGENTS.md), [reader guide](README.md), [Qt resources](data/prettywriter.qrc), [Makefile](Makefile), [CMake](CMakeLists.txt), [package smoke test](src/qt/packagesmoke.cpp) |
| A physical manuscript line records a crumb or an ordinary prose paragraph, independently of its wrapped screen lines. | Detect Crumb mode from the first line. Count a single crumb using its own header, title and body, excluding the first line’s collection title and separator. Keep disk bytes, Qt’s UTF-16 offsets, graphemes and display columns distinct. In v2, a table row spans physical lines, a cell can contain several paragraphs, and a code block preserves its physical lines. Search, selection, counts and navigation must use the representation appropriate to the operation. | [C parser](src/crumb.c), [model](src/qt/crumbmodel.cpp), [Qt mapping](src/qt/manuscripttext.cpp), [table model](src/qt/prettytable.cpp), [model tests](tests/qt/test-model.cpp) |
| Several manuscripts may remain open while a save is in flight. | Keep each editor, undo history, selection, pending save and companion snapshot with its own session. On accepted close, save the latest revision. Detect outside changes before replacing a manuscript or companion. Save As and recovery must preserve the authored Characters, Recurring, bookmarks and dictionary data at their correct destinations. The app owns preferences in settings.ini. | [Session](src/qt/manuscriptsession.cpp), [save coordinator](src/qt/documentstore.cpp), [atomic disk writes](src/storage.c), [companion transactions](src/qt/formatcompanion.cpp), [save tests](tests/qt/test-documentstore.cpp) |
| Crumb Writer 4 moved Generic title markers from separate underline rows onto the title line. One parser served the editor, outline and rich export. | Keep the single-line title and shared interpretation in v2. Main title and Title 1 have closing bars. Title 2–5 have their level’s opening bars. Small triangles now mark emphasis. Preserve literal punctuation and prior spelling of authored words. Use the explicit **Crumb Writer** file type for 4.1.3’s Pretty Text v1. Ordinary Open and text import keep their own interpretations. Keyboard and input-method events must reach the same active Style or lookup command. | [v2 parser](src/qt/prettytext.cpp), [v1 interpretation](src/qt/crumbwriterimport.cpp), [outline](src/qt/titleoutline.cpp), [rich export](src/qt/formatprose.cpp), [title workflow](tests/qt/test-titleworkflow.cpp) |
| Writers use the same detailed guide on GitHub and in offline Help. The keyboard reference also teaches controls. | When a command, dependency or installation procedure changes, update the manual, help resources and relevant instructions here. Describe working inherited features in full. F1 now opens the editable shortcut registry by default. On-screen menus, hints and status prompts reflect live bindings, while explanatory examples identify factory defaults. Exercise changed commands through the controls a writer uses and check visual changes on the relevant desktop. | [Help](src/qt/helpwindow.cpp), [shortcut editor](src/qt/shortcuteditor.cpp), [live hints](src/qt/shortcuthints.cpp), [references and licenses](data/prettywriter.qrc), [keyboard tests](tests/qt/test-shortcuts.cpp) |
| A published installer must identify its source, version, notices and release. | Take the app version from its header and package revisions from the release asset rules. The first FreeBSD 15.1 amd64 test package for a new application version uses that version. For the six intermediate development projects, identify test builds by source commit, workflow run and SHA-256. Increment the package revision when replacing a published FreeBSD package at the same application version. Build, install and test the actual candidate. Match its filename and SHA-256 in the download instructions when published. For an OpenBSD release, stage the final tracked inputs before refreshing the port checksum. Publishing a release or moving main requires Alfredo’s explicit direction. | [Version](src/qt/buildinfo.h), [asset names](packaging/release/assets.py), [package verification](tests/test-release-assets.py), [FreeBSD packaging](packaging/unix/build.py), [OpenBSD distfile](packaging/openbsd/dist.py), [release workflow](.github/workflows/release.yml) |

### Decisions and implementation

- **Branches and builds.** Start only the checks needed for the change. Follow the [manual workflow rules](#github-workflows) for new branches and temporary tests. Identify each test build by its source commit and Actions run. Commit messages no longer select builds.
- **Documents.** The writer works in Writing View. Pretty Text shows the serialized text with decoded line endings, including unsaved edits. Each visit opens read-only. Source editing requires a separate command. Reserved signs typed as text are escaped anywhere in prose. Main title and Title 1 have closing bars. The three emphasis combinations use the small triangle pairs. Keep source offsets and visible selections consistent at escaped characters, title bars, and opening/closing marks.
- **Identity and settings.** Pretty Writer™ has its own executable, desktop ID, recovery directory and application preferences. GNU GPL-3.0-only covers the software. CC BY 4.0 covers the Pretty Text v2 specification and its examples. Use `data/RSC_prettywriter_symbol.png` as the original artwork for desktop and installer icons. The README, offline Help and About use the supplied logo in `data/prettywriter-mascot.png`. The two guides wrap the title and opening text to the left of the logo. A native manuscript is `name.pretty.txt`. `ManuscriptPath` derives the four optional siblings, retaining every period in the base name. They store names, recurring terms, bookmarks and dictionary words. All preferences, including font and spacing, live in the account's `settings.ini`. Save As, cleanup and crash recovery use the same path rules and safeguard external changes.
- **Crumb Writer import.** Only an explicit choice of **Crumb Writer** in File → Import interprets a text file as 4.1.3 Pretty Text v1. Read the original manuscript and its four optional authored companions into a new unsaved session. Keep their source paths separate from the new save destination. Derive all output filenames from the selected base and check the entire set for collisions, including a companion left over from a different manuscript. Omit retired manuscript settings. The [import instructions](README.md#import-and-export) explain how to choose the older format and save the copy.
- **Paragraphs.** Keep written spaces and trailing blank lines outside tables. Paint the EOF tildes after all real lines and materialize virtual lines on input. Tabs advance to configured source-column stops. Automatic blank lines after prose and list items are independent. Shared title-adjacent blank lines acquire the configured height. Distinguish an existing blank line from the fresh paragraph opened by Enter. Repaint its full old and new extents when it becomes empty again.
- **Tables.** Source grids and the normal-font Writing View have independent wrapping. Row visits and highlighting use logical rows. Keep gutters, paragraph indentation and exact-width words round-trippable. Table operations, cell paragraphs, clipboard selections, exports and spell checking must use the logical content. The insert dialog starts at 100 characters. Ctrl+Up and Ctrl+Down traverse paragraphs in row and column order. Tab and Shift+Tab traverse cells.
- **Writing and interchange.** Resolve local addresses from the containing manuscript, including after Save As. Preserve rich clipboard selections, image geometry, paragraph targets, table structure and literal blocks in the formats that support them. Native file opens bypass prose-import reflow heuristics. Wrap fixed-width body lines in Writing View. Preserve physical lines and horizontal scrolling in Pretty Text. Use KDE Syntax Highlighting for the chosen language. Keep code punctuation, tabs and trailing spaces literal. A code boundary occupies 100 Unicode code points and a divider contains 100 identical strokes. The default total width of a table is 100 display columns, including its padding and borders.
- **Interface.** Use the live shortcut registry for menu entries, dispatch, context help and hints. Keep layout preferences stable when changing modes and tabs. Only the focused bookmark field shows a caret. Onslaughts first warn at 35 words and other crumbs at 121. Maintain the prominent logo, reader-first introduction, required attribution and About the Author section in the README.
- **Repository ownership.** Alfredo and ChatGPT maintain this repository. Fetch source, release tags and documentation from upstream as needed. Keep changes, issues, reviews, support requests and automation communications in Alfredo’s repositories. Confirm the base repository belongs to Alfredo before opening a pull request.
- **Publication.** Prepare and check changes on the working branch. Documentation edits need no automatic build. If the README changes, check its links and headings with `python3 tests/test-release-assets.py` because the editor also uses the README for offline Help. When Alfredo requests a software release, verify the published files, update their public links and fast-forward the default branch. A change to repository documentation alone needs no software release.

### Working across inherited features

| Editing path | What to preserve | Checks |
| --- | --- | --- |
| Search, spelling and selections | Find and Replace can use regular expressions and captures. Live movement selections preserve the original anchor on cancel. Visible positions in escaped text, styled titles and wrapped cells must map to the right saved characters. | [Search](tests/qt/test-search.cpp), [spelling](tests/qt/test-spelling.cpp), [Vi motions](tests/qt/test-vi.cpp), [cell editing](tests/qt/test-tableediting.cpp) |
| Crumb counts and writing tools | Genre extraction, the first collection title, per-crumb totals, statistics, daily counts, and whole-word matching in Characters and Recurring remain available. The onslaught warning starts at 35 words, the ordinary warning at 121. Suggested completions stay outside the saved text until accepted. | [Word-count parser](tests/test-crumb.c), [model](tests/qt/test-model.cpp), [names](tests/qt/test-synonyms.cpp), [typing and completion](tests/qt/test-synonymwriting.cpp), [writing commands](tests/qt/test-writingcommands.cpp) |
| Sessions, names and recovery | Save copies and reopened drafts retain their own content, companions and anchors. Compare a disposable copy of a manuscript before and after an unedited save, including line endings and trailing blank lines. Exercise conflicts and recovery with a Characters list or bookmark file as well as the manuscript. | [Document store](tests/qt/test-documentstore.cpp), [bookmarks](tests/qt/test-bookmarks.cpp), [sessions](tests/qt/test-window.cpp) |
| Rich source, layout and exchange | Compare Writing View, literal v2 text and reopened documents. Follow a formatted item through clipboard, the appropriate Office/HTML/PDF export and direct source editing. Use the writing font in cells, reserve padding for the serialized grid, and highlight whole logical rows. | [Pretty Text examples](docs/Pretty-Text-Format.txt), [clipboard and editing](tests/qt/test-prettyediting.cpp), [tables](tests/qt/test-prettytable.cpp), [Office tables](tests/qt/test-officetables.cpp), [exports](tests/qt/test-tableexports.cpp), [references](tests/qt/test-references.cpp), [code blocks](tests/qt/test-monoblocks.cpp) |

### Build and verification

On FreeBSD, use base make or CMake with Qt 6, KF6 Syntax Highlighting, GLib, libarchive and Hunspell. `cmake --build build` builds the complete native suite. Run `ctest --test-dir build --output-on-failure` with a graphical platform, or set `QT_QPA_PLATFORM=offscreen` for the widget suites. `prettywriter --smoke-test` verifies the installed application, artwork, offline help, spelling, thesaurus, PDF conversion, storage and filename handling. The package builder checks the executable version against `src/qt/buildinfo.h`, records the FreeBSD ABI and runtime dependencies, and stages installation under `/usr/local`. Use the source and lifecycle tests for the active platform. The development package command is `python3 packaging/unix/build.py packages`; pass `--build-dir build` when staging a configured CMake build.

For a FreeBSD test package, select **FreeBSD 15 only** in [Build and test](.github/workflows/check.yml). Check that GitHub used the intended commit and that the [installation test](packaging/unix/test-install.sh) used the package from that run. Select **Linux Flatpak only** to test the Linux bundle by itself. The default runs the full FreeBSD, OpenBSD and Linux checks.

Run [Manuscript regression tests](.github/workflows/regression.yml) separately for changes to editing or document formats. Before an authorized release, check the manuscript results for the intended source and the [package names](packaging/release/assets.py). Start [Publish desktop installers](.github/workflows/release.yml) on the approved branch. It calls the full build, Windows and macOS workflows. The full build calls OpenBSD. Starting those same package checks separately would duplicate the work.

### Change history

**December 11, 2026 · Version 0.7.0 · Project 4 of 6 · Writing area, titles and pictures.** Center the manuscript viewport within the space left by the panels, frame and scrollbar. The maximum starts at 960 logical pixels. Zero uses the full pane. Keep the padding inside the viewport. When a table or source line is wider, scroll only the content that needs the space. Measure all six Generic title levels from the writing size and use the chosen family for layout, suggestions and exports. Remember an unavailable family while displaying the regular writing font. These choices belong to the installation, so changing them leaves native manuscript bytes intact.

Use the same picture rectangle for painting, selection, clicks and keyboard movement in prose and cells. The two legal caret stops are the edges of the entire reference. Preserve existing words beside a picture. An empty segment beside a picture contributes no text line. In Generic mode, direct typing on a selected standalone picture creates a paragraph and groups the initial typing with it for Undo. Keep table paragraphs inside the same cell. Wrapped pictures reserve 25% of the regular font height on each side by default. The preview uses the same preference. Draw the accessible end marker in the viewport so no display characters enter the manuscript. Keep this geometry for Project 5.

**December 11, 2026 · Version 0.7.0 · Project 3 of 6 · Pretty Text and literal editing.** Generate and recognize exactly the amended 100-code-point opening. The leading ordinary space is part of the opening in every language. Parse the published file, the live editor, imported fragments, and exports with the same pairing rule. A valid line count identifies an outer block whose literal contents would otherwise change its boundaries. Validate the exact closing line before interpreting a count. Uncounted openings pair from the inside out, and a complete outer pair owns its contents. Work from a sparse index of physical boundary lines so routine prose edits do not rescan the manuscript.

Keep the source characters of selected lines when creating a block. A block’s clipboard text and its displayed lines preserve literal characters. Maintain the body-line count and a change to its contents in one Undo operation, including across live saves. Draw the rule for each visible body line, including wrapped and empty lines. Expose the complete source in Pretty Text. Enter inserts one break inside a block, throughout editable Pretty Text, and on existing blank lines in both modes. Apply the individual spacing preferences only to populated paragraphs, titles and list items in Generic Writing View. Decide whether a paragraph is blank from its visible characters, including styled whitespace in a table cell. When applying multiple search replacements, retain each affected block’s original boundaries until all its replacements have run. Updating the count afterward keeps earlier matches in the same block aligned and preserves a single Undo.

Compute cleanup totals while editing eligible prose and logical table-cell paragraphs. Preserve table padding, hidden addresses and fixed-width content. Report actual changes to the entire active manuscript. A second pass on clean text must preserve the previous Undo. All callers use the same command and dismissing its report returns focus to the active manuscript.

**December 11, 2026 · Version 0.7.0 · Project 2 of 6 · Editing commands and their targets.** Preserve each existing command identifier across moves and renames. A menu path tells the writer where to find a command. Its shortcut context says where the keys work. Keep both in the registry. A detached text cursor identifies the manuscript and range for an explicit invocation. A table address refers to the logical row and column in that manuscript. An explicit copy reads the requested range without replacing the editor’s active cursor. Recheck the manuscript, exact text revision, selection, and view when applying an editing dialog. A change to syntax highlighting alone leaves the command valid.

Keep Hyperlink and Edit Hyperlink together under Insert. The original shortcut edits one whole link at the caret or under a complete label selection. Partial or crossing selections create a link. Preserve the emphasis and the destinations of the surviving label fragments. Changing a bare address keeps the address visible until the writer supplies a separate label. Image editing from the menu, a double-click, or the picture menu uses the same dialog. Group the three divider commands and the five fixed-width block commands under Insert. Table follows Insert.

A writer can edit a Generic-mode table in Writing View or editable Pretty Text. Check that the view still matches the one in which the writer opened the dialog. Requiring Writing View unconditionally rejected valid width changes made in editable Pretty Text. The test changes the second column through the menu, checks both cell contents and both column widths, and confirms that the editor stays in editable Pretty Text. Read-only Pretty Text disables the Table menu.

The [first Linux run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48826385896) caught a missed double-click near the left edge of an image. With a percentage width, the calculated edge can fall between pixels. Qt paints the first pixel at the rounded position. Use the same bounds when deciding which picture received the click. Check the first painted pixel separately from the double-click and picture-menu tests. Use enough wrapped paragraphs for a real scroll even on a large desktop. When checking a saved link, wait for the Saved confirmation and compare the bytes before closing and reopening. The operating system can show the new file before the editor receives the save result.

The [first FreeBSD run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48826385831) reproduced the image miss. The tiled desktop test also still expected copying a crumb to move the caret to the end of the line. On the tiled desktop, put the caret immediately before the final period, copy the header and the crumb, then type a letter. Expect the letter before the period. Check the exact saved bytes again after deletion, both Undo commands and pasting.

On the [second FreeBSD run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48829297817), all 45 scenarios and nine restarts passed on stock Wayland, stock X11 and Plasma X11. On Plasma Wayland, Qt refused popup windows and the clipboard stayed empty. KWin's virtual display had never delivered a keyboard event to the manuscript window. Give KWin a private virtual X display with a keyboard. The installed editor still connects to KWin through Wayland. Before each scenario, send Shift to the compositor and record the press and release received by the editor. Check that the manuscript, caret, selection, scroll position and focus survive the keystroke. Keep the menu and clipboard assertions. The [next Plasma install test](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48839686761/job/150186056486) started KWin but could not find its output window by title. KWin writes the title in `_NET_WM_NAME`. The test tool searches the older `WM_NAME` property. KWin and the test tool both use `_NET_WM_PID`, so find the mapped output by KWin’s process ID, give it keyboard focus, and verify the resulting window ID.

The two Format menu entries switch views even when the writer clicks the checked entry. The separate Show commands in the registry choose specific destinations. Move the former Pretty Text shortcut list to Switch Manuscript View once, including an empty list. A direct Writing View assignment remains independent. Restore both selection endpoints on a return to unedited source. A view switch must never rewrite a grid or create an Undo step. Repair of a recognizable grid on initial opening remains separate.

The status bar describes the current object before the containing cell. A movement prompt, temporary message or save confirmation can take its place. The complete address is available to keyboard and screen-reader users. Keep the two-second copy hint beside the original caret. A new copy replaces the hint and restarts its timer. Moving away clears it. Preserve the X11 selection clipboard. The navigation panel counts the header, title and body using the existing word counter. Only the digits turn bold red, starting at 121 for ordinary crumbs or 35 for Onslaughts.

The [Pretty Text reference update](https://github.com/AlfredoLlaquet/prettytext/commit/a8a8a9cfb5fa76aec3ac62a04accff54dee99c71) changed two menu directions. Both published branches and the bundled manuscript have Git blob 9fb037b7dc7196fb8dac80884ee6dd89fbfd072f and SHA-256 32e5ad53327aa7dce3a44c12063cfea67a3153e5d41d97b972b5efb9e29cfa62. Keep the current boundaries and all examples intact until the format amendment.

**Version 0.7.0 · Project 1 of 6 · Saving, closing, and regression testing.** The incoming revision was [0.6.2, cab2a67](https://github.com/AlfredoLlaquet/prettywriterapp/commit/cab2a678efe4aa6193b4be2cc0628b9a389a2d8e). Each tab takes its first save deadline from its earliest unsaved edit. After the deadline, allow 300 milliseconds of quiet, capped at five additional seconds of continuous typing. Even at that limit, wait for an indivisible edit or Undo to finish before capturing the text. An input method’s uncommitted letters belong to its display. Only committed text enters the manuscript. A manual save has priority. Writing the files does not move the selection, change the scroll position, or end a typing Undo group.

Each manuscript owns its worker, revision numbers and private recovery draft. Edits made while the worker is busy start the next interval. An explicit save or the next eligible live save captures the newest revision. Publish that revision’s manuscript and companion changes together. Record recovery failures per draft revision and suppress repeated automatic warnings while the same problem persists. A failed write must retain the original path and backup even if the worker fails before it opens the destination.

Use the same three buttons for closing tabs, windows, and the application. **Save and Close** is the default. List the names of untitled drafts that will reopen in the dialog body. Take the revision numbers for **Discard and Close** when the dialog opens. At the writer’s choice, cancel all unpublished writes in the group before deleting an individual draft. Recheck the revisions before closing. A newer edit keeps the document open. **Keep Editing**, Escape, and the dialog’s window-close button return to the editor. The README supplies the same instructions to offline Help.

Project 1 originally ran the inherited suite and the independent interface and file tests on every push. Maintainers now start those tests manually. Use the same FreeBSD package for the clean installation checks on X11 and Wayland. Keep the matching commit, package checksum, environment, exact actions, first unexpected result, and screenshots with the Actions run. Hand the tested commit to Project 2. Later projects add their assigned command cases and run this suite again. Project 1 leaves the published Pretty Text v2 reference intact.


The implementation and independent tests were checked together. The [first checkpoint](https://github.com/AlfredoLlaquet/prettywriterapp/commit/766bf954a7d221864ab094f695ce81efabe2de34) preserved both agents’ work. The [first integrated build](https://github.com/AlfredoLlaquet/prettywriterapp/commit/90b3ec9d925f38a10582aae5ecdefc9d741896ef) passed the FreeBSD build and the inherited suites. The 0.6.2 starting commit was `cab2a678efe4aa6193b4be2cc0628b9a389a2d8e`.

**Earlier local verification.** The incoming and revised full suites passed on Linux. Independent checks covered 15 import/export cases, Crumb Writer companions, a blocked write with twenty newer edits, a blocked untitled draft discarded before publication, the eight save/discard combinations for restoration and live saving, and restarting after a settings change. The installed editing and closing scripts passed. Eight generated batches exercised 2,048 operations and 27,964 editor-state assertions. The visual detector recognized missing suggestion ink, a one-physical-pixel displacement, and unreadable footer text at two display scales. The command inventory lists 292 commands and identifies who will complete each remaining case.

**December 11, 2026.** Both clean FreeBSD desktops lacked the Python interpreter used by the independent checks. The workflow now installs Python on the test machines only. The installation scripts run both desktop checks even if one fails. The Linux tests assumed that every desktop takes keyboard focus away from the editor when a nonmodal window opens. The driver now checks the actual Unsaved Changes window, records where focus went, captures the dialog and requires editor focus when editing resumes. The first regression run passed all 15 format cases and eight generated batches.

[The next Linux run](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48805754914) reached the three buttons. At step 9 of the window-close test with live saving on and restoration off, the driver tried to dismiss the filename dialog before the named manuscript finished saving. It now waits for the correct window’s Save As dialog and checks that cancellation preserves the untitled text and keyboard focus.

[FreeBSD Plasma](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48805754933) reproduced the same early cancellation on Wayland and X11. The revised tests check the dialog before dismissal and confirm that Keep Editing, Escape and the dialog’s close button preserve a backward selection. All 80 local repetitions of the eight close and restart cases passed. The Make build passed all 36 inherited suites. CMake passed the same suites and the independent document format checks.

A local Wayland test with no keyboard could not focus the editor. The stock FreeBSD virtual desktop now supplies Cage with a virtual keyboard and pointer through Xvfb. Only Cage receives that display address. The editor uses Wayland. The separate Plasma job uses KWin’s virtual display. The installed tests record Qt’s actual platform, verify it again on restart and report a startup failure without trying to shorten an editing sequence that never began.

**December 11, 2026 · Project 1 verification.** The document store tests block the first writer while another manuscript saves with its own Characters list. They then verify all 20 newer edits and both lists with an automatic follow-up and with a manual save. They also hold a recovery file lock across two attempts, count notices, release the lock and check the next recovery. The window test inserts Unicode text on line 145 in editable Pretty Text. It verifies both ends of a backward selection, caret location, scroll position, keyboard focus, trailing blank lines, an unchanged companion and the bytes after reopening.

Six deliberately faulty local builds tested the checks themselves. Each changed one behavior in a disposable copy of the development sources. The Project 1 code passed the same tests with each deliberate fault removed. The following table records the first failure in each copy on Linux with Qt 6.8.2.

| Deliberate change | First failure in `tests/qt/test-documentstore.cpp` |
| --- | --- |
| Remove the quiet pause. | At 1,010 milliseconds the next save was due immediately. The expected delay was 210 milliseconds. |
| Allow six extra seconds of continuous input. | At 6,000 milliseconds the scheduler allowed more than the remaining 10 milliseconds. |
| Ignore an unfinished paste. | The test saw a snapshot before the paste finished. The original bytes should still have been on disk. |
| Acknowledge the newest revision when an older write ends. | The store reported Saved with no pending edits. The second write never started. |
| Ignore cancellation when publishing an untitled draft. | The store published a draft after Discard and Close. The test expected zero publications. |
| Repeat automatic error notices. | The second blocked recovery attempt produced a third warning. Only the original conflict and the first recovery failure should have raised warnings. |

**December 9, 2026 · Version 0.6.2.** The reader guide and offline Help adopted the trademarked logo at the upper right. Project 5 revised the presentation and kept the original desktop icons.

The [0.6.2 FreeBSD build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48314432814) passed for [source commit `a840ebc`](https://github.com/AlfredoLlaquet/prettywriterapp/commit/a840ebcdadb0e10e47c39d1ba771fe40bc532df5). The native build tested the layout of the opening Help page. The stock FreeBSD 15.1 and KDE Plasma installations both checked the packaged logo. The [package ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48314432814/artifacts/16292151575) contains `prettywriter-0.6.2-FreeBSD-15-amd64.pkg` and `SHA256SUMS`. The package SHA-256 is `09ed3e7fbca941ad0d0014a5b043226bd145eae64320591818de1062c3bd6d84`.

**December 9, 2026 · Version 0.6.1.** A monospaced block preserves every source character, including backslashes and complete inner block boundaries. Creating a block wraps the selected manuscript source. The editor displays only the outer pair as formatting. Clipboard, editing, search, paste, and supported exports must agree on the literal contents. The specification in `docs/Pretty-Text-Format.txt` matches `AlfredoLlaquet/prettytext` and gives each set of worked examples its own text block. Verify the nested fruit and C++ example in the native FreeBSD 15 package.

The [0.6.1 FreeBSD build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48299786956) passed for [source commit `a214e26`](https://github.com/AlfredoLlaquet/prettywriterapp/commit/a214e2639959ad5a003cb168b860f1e7ca1db8b8). The stock FreeBSD 15.1 and KDE Plasma installations both tested the nested block in the installed editor. The [verified package ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48299786956/artifacts/16284531375) contains `prettywriter-0.6.1-FreeBSD-15-amd64.pkg` and `SHA256SUMS`. The package SHA-256 is `c426c4ad2b114fd2f508ef3e3f8a9ae2c1a1fe1ec941bb1d137d25710720eb2b`.

**December 9, 2026 · Version 0.6.0.** Version 0.6.0 included the complete desktop editor, character and bookmark companions, Pretty Text v2 editing and interchange, and the Crumb Writer 4.1.3 manuscript importer. The Software License and Help menus, package metadata, documentation and distribution recipes identify GNU GPL-3.0-only. The independent format specification is published at [AlfredoLlaquet/prettytext](https://github.com/AlfredoLlaquet/prettytext) under CC BY 4.0. Keep its published bytes identical to `docs/Pretty-Text-Format.txt`. Use the complete name Pretty Writer™ throughout the interface and public material. Include Alfredo’s warranty and trademark notices in About, the reader guide, the offline notices and the installed package.

The [FreeBSD 15.1 build and installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48285870311) passed for [source commit `aed9f23`](https://github.com/AlfredoLlaquet/prettywriterapp/commit/aed9f232d027825c270ba6818f08a571bcdb53e5). The workflow installed the same package on a stock system and on KDE Plasma. On each system it opened a manuscript, checked its companions, imported a Crumb Writer manuscript, and removed the package after checking the installed editor on Wayland. The [downloadable package ZIP](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/48285870311/artifacts/16273973962) contains `prettywriter-0.6.0-FreeBSD-15-amd64.pkg` and `SHA256SUMS`. The package SHA-256 is `f19b004249700213019f3ba75d43736792710535b4b51ee6f9ebd9d0e526a222`.

### Manuscript references

Writing View keeps labels and illustrations in their original paragraphs, including illustrated crumbs. Follow a link with Ctrl+click or the configured Follow Link command. A named link can carry different emphasis across its label. An image can keep its own line or allow text on either side. Its original path, size, placement, and flow survive temporary loss of the file or server. PDF and Office exports use the image bytes available at export time.

Resolve a relative reference against the file containing it. Match a title by its whole visible wording and level. Match a paragraph by whole opening words, omitting a generated list number. Count duplicates from the top. The clipboard's plain-text flavor gives only the filename and fragment. Its private source-path flavor lets the Hyperlink dialog recalculate a relative address even across folders. An untitled manuscript can use an absolute file path or a web address immediately. A typed relative file address becomes available when the manuscript receives a folder. Save As and reopening both resolve it from the new location. Keep image fetching outside the parser and the writer's undo history. Collect remote export images concurrently and allow cancellation while the desktop keeps processing input. Use the same image geometry for paper text and table cells. Foreign Office archives store standalone imported illustrations beside the archive in a deduplicated image directory.

Run `test-references` with a Qt display or `QT_QPA_PLATFORM=offscreen`. It includes a real HTTP fixture, cancellation of a stalled transfer, Qt painting, native package inspection, foreign RTF links and images, and actual link, tab and Save As actions. The [format reference](docs/Pretty-Text-Format.txt) gives the full source notation.

## Software Project Working Rules

Only Alfredo and ChatGPT work on this repository. Read upstream source and published documentation as needed. Direct contributions, requests, issues, and pull requests only to Alfredo’s repositories. Check the owner and base repository before using GitHub. Write technical material in plain American English, explain each operation from the reader’s point of view, and name the program, file, and action explicitly.

Design the code for ChatGPT agents who will maintain it. Prioritize application performance, reliability, and robustness. Apply the following priorities in order.

1. Treat the current code and documentation as a description of the implementation. Replace any part when a better approach serves the project and the priorities below. Update conflicting maintenance rules accordingly.
2. Trace each change through the entire application, including configuration, input, layout, selection, undo, native storage, reopening, export, auxiliary operations, help and tests. A cell, word or paragraph must represent the same content wherever it is used.
3. Collect decisions at the beginning of a process or in its configuration. Display noncritical errors and warnings as work proceeds and collect them for a final report.
4. Recover from unexpected failures, bypass a failing item when possible, and complete the remaining work. Preserve partial results when doing so is safe for critical existing data. The output being generated is replaceable. Protect existing manuscripts and their companions.
5. Use everyday language and make the result of each action visible at the point of use. Show progress during every automatic process, including short ones. Let writers pause, resume, and cancel processes. Collect and reuse data where it speeds subsequent work.
6. Compare related features and their specifications. Design their controls and behavior together to give the writer a consistent, flexible experience that incorporates the best of those features.

These priorities take precedence over architecture and style. Give each component a recognizable purpose, keep its dependencies discoverable, and minimize the context a ChatGPT agent needs to change it safely. Avoid unnecessary complexity, abstraction, fragmentation, and duplication. Use a single agent unless Alfredo directs otherwise.

Maintain extensive, detailed, organized, navigable documentation for human readers. Select tests according to the risk and scope of each change. Exercise affected behavior thoroughly and reuse reliable results for unaffected features. Use the QEMU desktops for independent BSD and Linux desktop tests and GitHub machines for releases, Windows and macOS. Use each feature through the same entry points a writer uses. Review the result against the request, repair substantive defects or omissions, and update the change history, decisions, directives, and affected file descriptions together.

## Repository file map

### Files changed for the second 0.8.0 project

- [Makefile](Makefile) builds the new Markdown writer and tracks the shared conversion table. CMake already collects the Qt source files.
- [documentformats.cpp](src/qt/documentformats.cpp) and [its header](src/qt/documentformats.h) pass the source and destination paths, conversion notices and text encoding to the relevant readers and writers. [fileconversion.cpp](src/qt/fileconversion.cpp) shows the preview and collects warnings at the end of a conversion.
- [markdown.cpp](src/qt/markdown.cpp) handles Markdown paragraphs, headings, links, styles, pictures and special blocks. [formattables.cpp](src/qt/formattables.cpp) retains the table helpers. [formattables.h](src/qt/formattables.h) declares the common entry points. [referenceformats.cpp](src/qt/referenceformats.cpp) and [its header](src/qt/referenceformats.h) handle picture references and Markdown addresses.
- [genericlist.cpp](src/qt/genericlist.cpp) recognizes typed and pasted round bullets. [manuscripteditor.cpp](src/qt/manuscripteditor.cpp) finds the end of a final block. [windowlayout.cpp](src/qt/windowlayout.cpp) handles window placement.
- [macroman.h](src/macroman.h) supplies one conversion table for the C and C++ readers and writers. [storage.c](src/storage.c) uses the same conversion when opening text. [preferences.cpp](src/qt/preferences.cpp) and [README.md](README.md) describe export settings and writing commands in Settings and offline Help.
- In [tests/qt](tests/qt), test-references.cpp checks destinations and pictures. test-window.cpp records statistics window positions and a restart. test-layout.cpp checks desktop placement. test-smartlists.cpp, test-tableediting.cpp, test-monoblocks.cpp and test-writingcommands.cpp exercise list and block editing. test-interchange.cpp and test-manuscriptoptions.cpp check conversion and the settings dialogs. test-release31.cpp checks Help. test-formats-regression.cpp supplies the chosen settings and reports warnings for the independent readers.
- Under [tests/regression](tests/regression), [formats.py](tests/regression/formats.py) follows an embedded picture from an imported document to a Markdown copy and back. [markdown.py](tests/regression/markdown.py) produces ten copies and checks their rendered content. [export_settings.py](tests/regression/export_settings.py) compares seven formats as individual settings change. [text_encodings.py](tests/regression/text_encodings.py) compares MacRoman and the other menu choices with Python.
- [The desktop test](tests/gui-audit-x11.sh) checks the position of Manuscript Statistics under a window manager. [The manual manuscript workflow](.github/workflows/regression.yml) installs the independent Markdown readers and runs the new format and encoding checks.

The paths below belong to the current checkout. The [Crumb Writer source map at the fork](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#repository-file-map) describes the original tree.

Each entry gives the file’s role. Paired headers and implementations share a row. When adding or moving files, compare these paths with the output of `git ls-files` from the repository root.

- [Files changed for the first 0.8.0 project](#files-changed-for-the-first-080-project)
- [Ten illustrated test manuscripts](#ten-illustrated-test-manuscripts)
- [Project 6 command and verification files](#project-6-command-and-verification-files)
- [Project 5 rendering and appearance files](#project-5-rendering-and-appearance-files)
- [Project 4 writing area and picture files](#project-4-writing-area-and-picture-files)
- [Project 3 format, editing, and verification files](#project-3-format-editing-and-verification-files)
- [Project 2 editing and verification files](#project-2-editing-and-verification-files)
- [Manuscript references and illustrations](#manuscript-references-and-illustrations)
- [Pretty Text, editor controls and tests](#pretty-text-editor-controls-and-tests)
- [Project files](#project-files)
- [GitHub workflows](#github-workflows)
- [Artwork, desktop integration and data](#artwork-desktop-integration-and-data)
- [Platform packaging](#platform-packaging)
- [Release and shared packaging tools](#release-and-shared-packaging-tools)
- [C core and platform I/O](#c-core-and-platform-io)
- [Qt application, windows and layout](#qt-application-windows-and-layout)
- [Manuscript model, editing and formats](#manuscript-model-editing-and-formats)
- [Navigation, search and writing tools](#navigation-search-and-writing-tools)
- [Tests and desktop fixtures](#tests-and-desktop-fixtures)
- [Vendored MyThes engine](#vendored-mythes-engine)

### Files changed for the first 0.8.0 project

| Files | Purpose |
| --- | --- |
| [Save and Export dialogs](src/qt/savedestination.h), [manuscript sessions](src/qt/manuscriptsession.cpp), [file conversion](src/qt/fileconversion.cpp) | Set the full name in the dialog before checking for another open manuscript or asking about replacement. Finish the Open dialog before giving the selected tab the keyboard. |
| [Document storage](src/qt/documentstore.cpp), [manuscript paths](src/qt/manuscriptpath.h), [save records](src/qt/formatcompanion.cpp), [lists](src/qt/textcompanion.cpp), [synonyms](src/qt/synonymfile.cpp), [bookmarks](src/qt/bookmarkfile.cpp), [window notices](src/qt/mainwindow.cpp) | Protect companion files across Save As and recovery. Keep save failures visible on the affected tab until the manuscript is saved or the writer dismisses the notice. |
| [Document conversion](src/qt/documentformats.cpp), [Office documents](src/qt/officeformats.cpp), [picture files](src/qt/officemedia.cpp), [Office tables](src/qt/officetables.cpp) | Read the picture named by the drawing inside a Word or OpenDocument file. Preserve picture options and use the space between the page margins or inside the cell to set the picture size. |
| [Reference formatting](src/qt/referenceformats.cpp), [PDF pictures](src/qt/pdfimages.cpp), [table layout](src/qt/formattables.cpp) | Give each PDF page its own print colors and keep a following table clear of the picture. |
| [Format driver](tests/qt/test-formats-regression.cpp) and [independent readers](tests/regression/formats.py) | Use the application’s dialogs and check the filenames, manuscript text, exported pictures, printed page and editable cells. |
| [Window](tests/qt/test-window.cpp), [storage](tests/qt/test-documentstore.cpp), [bookmarks](tests/qt/test-bookmarks.cpp) and [list tests](tests/qt/test-synonyms.cpp) | Exercise the dialogs, inspect what each window receives, and check the original, copy, companion files and recovery draft after success and failure. |
| [Picture tests](tests/qt/test-references.cpp) and [Office cell tests](tests/qt/test-officetables.cpp) | Compare picture dimensions, pixels, placement, repetition, links and notices through import, recovery, Save As and export. |
| [Writing area tests](tests/qt/test-writingarea.cpp) | Wait for the display to process pending changes before measuring the layout. |
| [Table and page driver](tests/qt/test-tableexports.cpp) and [rendered page tests](tests/regression/page_layout.py) | Export both views in five color settings. Measure printed letters, borders, picture proportions and page breaks in direct PDFs and LibreOffice printouts. |

### Ten illustrated test manuscripts

Each numbered folder under [tests/regression/manuscripts](tests/regression/manuscripts) contains a Pretty Text manuscript and its two PNG pictures. The [checksum list](tests/regression/manuscripts/SHA256SUMS) names all 30 originals. From that folder run `sha256sum --check SHA256SUMS` before and after each series of tests. Copy the complete folders into a temporary directory before opening, editing or exporting any manuscript. Keeping the pictures beside the manuscript preserves its relative picture addresses.

### Project 6 command and verification files

| Files | Purpose |
| --- | --- |
| [Command definitions](src/qt/commandshortcuts.h), [registration and dispatch](src/qt/commandshortcuts.cpp), [local commands](src/qt/shortcutcommands.cpp), [targets](src/qt/commandtargets.cpp) | Share identifiers, shortcuts, availability, reasons and invocation across menus and keyboard commands. Capture and validate the manuscript and editing position. |
| [Right-click menu](src/qt/manuscriptmenu.cpp), [Command Palette](src/qt/commandpalette.cpp) | Resolve the word, selection, insertion point or object. Search, rank, remember and run commands. |
| [Window](src/qt/mainwindow.h), [focus restoration](src/qt/mainwindow.cpp), [window commands](src/qt/windowcommands.cpp), [session](src/qt/manuscriptsession.cpp), [editor](src/qt/manuscripteditor.h), [editing](src/qt/manuscripteditor.cpp), [input](src/qt/editorinput.cpp), [viewport](src/qt/editorviewport.cpp) | Connect the menu bar, session, keyboard and pointer to the command definitions. Preserve editing state when a menu closes. |
| [Clipboard](src/qt/editorclipboard.cpp), [fixed-width blocks](src/qt/editormonoblock.cpp), [formatting](src/qt/formattingtoolbar.cpp), [table edits](src/qt/tablecommands.cpp), [table projection](src/qt/editortableview.cpp), [table geometry](src/qt/tableview.h) and [drawing](src/qt/tableview.cpp) | Copy the requested range, return focus from dialogs and distinguish a cell from a shared border using the painted table. |
| [Reference declarations](src/qt/manuscriptreferences.h), [anchor lookup](src/qt/manuscriptreferences.cpp), [reference commands](src/qt/referencecommands.cpp), [spelling controller](src/qt/spellcheck.h) and [implementation](src/qt/spellcheck.cpp), [term settings](src/qt/synonymsettings.cpp) | Use the clicked word or object for spelling, links, addresses and pictures. Connect the personalized color shortcut to the picker. |
| [Settings](src/qt/preferences.cpp), [Terms](src/qt/synonymsettings.cpp), [offline readers](src/qt/helpwindow.cpp), [keyboard shortcut editor](src/qt/shortcuteditor.cpp) | Activate newly displayed dialogs so writers can use the keyboard immediately after choosing a command. |
| [Reader guide and Help](README.md), [release notes](packaging/release/changes/0.7.0.md) | Explain the menus, keyboard shortcuts, clipboard formats and FreeBSD installation. |
| [Make](Makefile), [CMake](CMakeLists.txt), [editing fixtures](tests/qt/commandwindow.h), [editing tests](tests/qt/test-editingcommands.cpp), [menu tests](tests/qt/test-commandmenus.cpp), [control tests](tests/qt/palette-controls.h), [shortcut tests](tests/qt/test-shortcuts.cpp) | Build and exercise both menus, their destinations, the controls they open and the shortcuts shown in Help. |
| [FreeBSD workflow](.github/workflows/check.yml), [driver build](tests/installed-editing.sh), [installed driver](tests/regression/driver.cpp), [session runner](tests/regression/run.py), [inventory](tests/regression/command-coverage.tsv), [observations](tests/regression/menu-observations.h), [menu sessions](tests/regression/menu_sessions.py) | Package the test driver separately, observe the installed editor and compare it with independent scripted and generated expectations. |
| [Literal editing](tests/regression/literal_sessions.py), [reference observations](tests/regression/literal-observations.h), [expected publication](tests/regression/pretty-text-reference.json), [earlier failures](tests/regression/literal-witnesses.py) | Verify live saving of literal openings, individual clipboard copies in both readers and earlier defects against known results. |

### Project 5 rendering and appearance files

Application paths in this table start in `src/qt/`. The other paths start at the repository root.

| Files | Responsibility |
| --- | --- |
| [editoraccessible.cpp](src/qt/editoraccessible.cpp) | Provide screen readers with visible text, selections, coordinates and editing positions. Reuse the map until the document or view changes. |
| `manuscripteditor.cpp`, `manuscripteditor.h`, `editorillustrations.cpp`, `editortableview.cpp`, `editortable.cpp`, `tableview.cpp`, `tableview.h`, `imageflow.cpp` | Measure, wrap and paint ordinary paragraphs, titles, cells and text beside pictures. Match scrolling and hit testing to the displayed rows. |
| `editorinput.cpp`, `editorviewport.cpp`, `editorcolors.h`, `synonymmatch.cpp`, `synonymmatch.h`, `synonymwriting.cpp`, `synonymwriting.h` | Match visible prefixes, compose text and preview, accept or dismiss a suggestion. Resolve the common suggestion color against the line background. |
| `wordselection.cpp`, `guillemetediting.cpp`, `viselection.cpp` | Keep word selection, punctuation and visual-line navigation consistent with visible positions and literal text. |
| `mainwindow.cpp`, `aboutdialog.cpp`, `helpwindow.cpp`, `packagesmoke.cpp`, `Makefile`, `data/prettywriter.qrc` | Draw the footer and logo, embed the supplied artwork, check the installed resources and omit the former font and caption wrapper. |
| `README.md`, `NOTICE.md`, `packaging/release/changes/0.6.2.md` | Document writing commands, appearance, artwork and notices. The reader guide also supplies Help. |
| [rendering_sessions.py](tests/regression/rendering_sessions.py), [rendering-observations.h](tests/regression/rendering-observations.h), [control-observations.h](tests/regression/control-observations.h) | Generate editing sequences, compare actual letter outlines and colors, and inspect accessible text, footer activation and logo layout in the running editor. |
| `tests/regression/` files `run.py`, `driver.cpp`, `area-observations.h`, `editing-observations.h`, `literal-observations.h`, `command-coverage.tsv` | Drive the installed editor, use visible bounds for clicks and record the result of each action. |
| `tests/qt/` tests for appearance, editor, prettyediting, release31, synonymwriting, titlespacing, titleworkflow and writingarea | Verify visible lines, source preservation, completion exclusions, undo, exports, typography, accessibility and geometry. |
| `tests/test-release-assets.py`, `tests/installed-editing.sh`, `.github/workflows/check.yml`, `.github/workflows/regression.yml` | Inspect release inputs and installed files. Build a comparison executable from Project 4 and capture both versions in the same display session. |

### Project 4 writing area and picture files

The application source paths in this table are relative to `src/qt/`.

| Files | Purpose |
| --- | --- |
| `preferences.cpp`, `preferences.h`, `writingspacing.h` | Preview width and image spacing in open documents. Apply or cancel changes. Store the title font choice separately from the checkbox. Supply the Settings caption once. |
| `manuscripteditor.cpp`, `manuscripteditor.h`, `editorviewport.cpp` | Center the viewport, retain alignment when the scrollbar changes, measure title styles and expose the display-only End of Manuscript label. |
| `prettytext.cpp`, `editorillustrations.cpp`, `editorinput.cpp`, `editorclipboard.cpp` | Map a picture to one visible character. Handle movement, typing, pasting and deletion without splitting a reference or creating an unintended line. |
| `imageflow.cpp`, `tableview.cpp`, `tableview.h`, `editortable.cpp`, `editortableview.cpp` | Share picture and line positions between paragraphs and cells. Reserve space, paint the selection outline and navigate across real text lines. |
| `referencecommands.cpp`, `referencedialogs.cpp`, `referencedialogs.h`, `windowcommands.cpp` | Select inserted pictures, use the same editing target on double-click and show the chosen spacing in the preview. |
| `synonymwriting.cpp`, `synonymwriting.h`, `formatprose.cpp`, `officeformats.cpp`, `documentformats.cpp` | Preserve the title family in suggestions and formatted output from either view. |
| [README.md](README.md) | Explain the settings, marker and picture editing in the reader guide and in offline Help. |
| [test-writingarea.cpp](tests/qt/test-writingarea.cpp), [marker-measurement.h](tests/regression/marker-measurement.h), `CMakeLists.txt`, `Makefile` | Run repeatable Qt checks of wrapped text, caret positions, preferences, glyphs and the marker drawn on screen. |
| [area_sessions.py](tests/regression/area_sessions.py), [area-observations.h](tests/regression/area-observations.h), [capture-desktop.cpp](tests/regression/capture-desktop.cpp) | Drive the installed editor, compare expected text and positions, inspect picture pixels and capture the Settings title bar on the virtual desktop. |
| `tests/installed-editing.sh`, `tests/regression/driver.cpp`, `run.py`, `literal-witnesses.py`, `.github/workflows/check.yml`, `regression.yml` | Build and transport the driver. Repeat the editing sessions, generated sequences, baseline comparisons and appearance checks. |
| [test-installed-x11.sh](packaging/unix/test-installed-x11.sh), [editing-observations.h](tests/regression/editing-observations.h) | Start two virtual displays on the stock FreeBSD installation. Move one editor between them and record the display, window scale and writing area scale at each stop. |
| [test-plasma-wayland.sh](packaging/unix/test-plasma-wayland.sh), [capture-desktop.cpp](tests/regression/capture-desktop.cpp) | Verify stable keyboard delivery in a disposable Wayland window before launching the Plasma editing sessions. Keep that check separate from every manuscript and the normal desktop screenshots. |
| [literal-observations.h](tests/regression/literal-observations.h), [test-installed-x11.sh](packaging/unix/test-installed-x11.sh) | Check every reference example on the clipboard, capture the expected and observed hashes and run the remaining appearance checks even if an editing check fails. |
| `manuscripttools.cpp`, [driver.cpp](tests/regression/driver.cpp), [editing-observations.h](tests/regression/editing-observations.h), [area_sessions.py](tests/regression/area_sessions.py) | Preserve the writing target when a panel opens. Check the panel’s visibility, keyboard focus, typed characters and saved text. Record which window and widget have focus if the editor loses it. |
| [test-formats-regression.cpp](tests/qt/test-formats-regression.cpp), [formats.py](tests/regression/formats.py) | Check the actual title and body fonts in DOCX, ODT, HTML and PDF. Compare exports from both views with different display spacing. |

### Project 3 format, editing, and verification files

| Files | Purpose |
| --- | --- |
| `src/qt/monoblock.{h,cpp}`, `editormonoblock.cpp` | Generate exact openings, validate line counts and match boundaries. Keep block bodies, counts and Undo together when the writer edits. |
| `src/qt/editorinput.cpp`, `editortable.cpp`, `editorclipboard.cpp`, `manuscripttext.cpp`, `manuscriptspacing.h`, `searchpanel.cpp` | Apply the Enter rules and preserve literal text, selections, clipboard formats, and logical cell paragraphs. |
| `src/qt/manuscripteditor.{h,cpp}`, `editorviewport.cpp` | Measure fixed-width lines, wrap them for Writing View, project source positions and draw the leading rule. |
| `src/qt/formatprose.cpp`, `formattables.cpp`, `prettytable.cpp`, `textimport.cpp` | Retain literal bodies and their boundaries across import, export, table detection and text reflow. |
| `src/qt/manuscriptwhitespace.cpp`, `mainwindow.h`, `windowcommands.cpp` | Count eligible changes and show the result of the cleanup command. |
| [Reference](docs/Pretty-Text-Format.txt), [writer’s guide](README.md), `src/qt/helpwindow.cpp` | Supply the offline documentation and display examples, headings and links in Help. |
| `CMakeLists.txt`, `Makefile`, `tests/qt/test-literalediting.cpp`, `test-monoblocks.cpp`, `test-prettytext.cpp`, `test-smartlists.cpp`, `test-writingcommands.cpp` | Run the independent character, pairing, Enter and clipboard tests alongside the inherited suites. |
| `tests/installed-editing.sh`, `tests/regression/driver.cpp`, `literal-observations.h`, `editing-observations.h`, `pretty-text-reference.json` | Drive the installed editor, inspect the actual rule and reports, and compare both readers with the independently specified text, styles and example bytes. |
| `tests/regression/literal_sessions.py`, `literal-witnesses.py`, `run.py`, `witnesses.py`, `editing-witnesses.py`, `command-coverage.tsv`, `.github/workflows/regression.yml`, `.github/workflows/check.yml` | Replay scripted and generated actions, compare the incoming executable with the candidate, and retain the first failing step and its screenshot. |

### Project 2 editing and verification files

| Files | Responsibilities |
| --- | --- |
| [commandshortcuts.h](src/qt/commandshortcuts.h), [commandshortcuts.cpp](src/qt/commandshortcuts.cpp), [shortcuteditor.cpp](src/qt/shortcuteditor.cpp) | Keep menu paths, command names, target checks, direct destinations and user bindings together. Keyboard Shortcuts can find commands by menu path. |
| [mainwindow.h](src/qt/mainwindow.h), [windowcommands.cpp](src/qt/windowcommands.cpp), [formattingtoolbar.cpp](src/qt/formattingtoolbar.cpp), [tablecommands.cpp](src/qt/tablecommands.cpp) | Build and synchronize the menus, check dialog targets, switch views, and use the intended cell for table operations. |
| [mainwindow.cpp](src/qt/mainwindow.cpp), [manuscriptsession.h](src/qt/manuscriptsession.h), [manuscriptsession.cpp](src/qt/manuscriptsession.cpp) | Display temporary prompts, save confirmation and location in the active tab. Preserve the complete link destination for keyboard focus, hover and accessibility. |
| [referencecommands.cpp](src/qt/referencecommands.cpp), [referencedialogs.h](src/qt/referencedialogs.h), [referencedialogs.cpp](src/qt/referencedialogs.cpp), [editorinput.cpp](src/qt/editorinput.cpp), [tableview.cpp](src/qt/tableview.cpp) | Resolve web addresses and named links, retain overlapping styles, match clicks to the painted picture, and edit a picture through each of its three entry points. |
| [manuscripteditor.h](src/qt/manuscripteditor.h), [manuscripteditor.cpp](src/qt/manuscripteditor.cpp), [editormonoblock.cpp](src/qt/editormonoblock.cpp), [navigation.cpp](src/qt/navigation.cpp) | Restore source positions, track actual edits, display copy feedback, validate block operations and show the current crumb’s warning at the correct length. |
| [README.md](README.md), [searchpanel.cpp](src/qt/searchpanel.cpp), [Pretty-Text-Format.txt](docs/Pretty-Text-Format.txt) | Keep offline Help, search messages and the published menu directions consistent. |
| [Makefile](Makefile), [CMakeLists.txt](CMakeLists.txt), [test-editingcommands.cpp](tests/qt/test-editingcommands.cpp) | Register and exercise the new independent command, caret, navigation, dialog and accessibility cases through Qt. |
| [test-editor.cpp](tests/qt/test-editor.cpp), [test-interchange.cpp](tests/qt/test-interchange.cpp), [test-monoblocks.cpp](tests/qt/test-monoblocks.cpp), [test-references.cpp](tests/qt/test-references.cpp), [test-release31.cpp](tests/qt/test-release31.cpp), [test-tablecommands.cpp](tests/qt/test-tablecommands.cpp), [test-window.cpp](tests/qt/test-window.cpp) | Check the revised commands and Help, exact source on view changes, unchanged selections, count boundaries and menu order alongside inherited behavior. |
| [driver.cpp](tests/regression/driver.cpp), [editing-observations.h](tests/regression/editing-observations.h), [run.py](tests/regression/run.py), [command-coverage.tsv](tests/regression/command-coverage.tsv) | Drive the installed executable, measure its visible controls, and compare the results with independent expectations and the command inventory. |
| [editing-witnesses.py](tests/regression/editing-witnesses.py), [regression.yml](.github/workflows/regression.yml) | Keep evidence that the regression checks detect the original failures. |
| [check-krohnkite.py](tests/check-krohnkite.py) | Check what happens when the writer copies a crumb and types in a tiled window. Read the saved bytes after each edit. |
| [test-plasma-wayland.sh](packaging/unix/test-plasma-wayland.sh), [test-installed-x11.sh](packaging/unix/test-installed-x11.sh) | Exercise the installed package on a 2560 by 1600 virtual display. Run the normal and narrow layouts in three themes and four Qt scale factors. |

### Project 1 saving and verification files

| File | Purpose |
| --- | --- |
| [livesaveschedule.h](src/qt/livesaveschedule.h) | Calculate the next eligible save from the first and most recent edit using a monotonic clock. |
| [documentstore.h](src/qt/documentstore.h), [documentstore.cpp](src/qt/documentstore.cpp) | Schedule snapshots and serialize publication, recovery and discard for one manuscript. The optional worker callback lets a test hold an actual save in progress. |
| [manuscriptsession.cpp](src/qt/manuscriptsession.cpp), [manuscripttools.cpp](src/qt/manuscripttools.cpp), [bookmarkfile.cpp](src/qt/bookmarkfile.cpp) | Capture committed editor text and companion changes for the same revision, identify the manuscript in a failure notice, and acknowledge only published bookmark positions. |
| [manuscripttabs.cpp](src/qt/manuscripttabs.cpp) | Show the close choices, verify the revision covered by a discard, and coordinate decisions for multiple tabs. |
| [test-documentstore.cpp](tests/qt/test-documentstore.cpp), [test-window.cpp](tests/qt/test-window.cpp) | Force slow and failed writes, compare the selected revisions and companion files, and verify focus, selection, Undo and view position during saving and closing. |
| [test-installed-x11.sh](packaging/unix/test-installed-x11.sh), [test-plasma-wayland.sh](packaging/unix/test-plasma-wayland.sh), [test-install.sh](packaging/unix/test-install.sh) | Install the native package on a clean FreeBSD machine and drive its actual executable from a desktop account. The Plasma job checks its window manager and desktop shell. |
| [regression.yml](.github/workflows/regression.yml), [check.yml](.github/workflows/check.yml) | Run development regression checks independently of packaging. Build the FreeBSD package and test that exact download on clean installations. |
| [draft.c](src/draft.c), [draft.h](src/draft.h), [storage-platform.h](src/storage-platform.h), [storage.c](src/storage.c), [storage-posix.c](src/storage-posix.c), [storage-windows.c](src/storage-windows.c) | Give each private draft the same last-moment cancellation check as a named save. A named write and its recovery attempt have separate permission to publish. New drafts are private to the account. |
| [installed-editing.sh](tests/installed-editing.sh), [driver.cpp](tests/regression/driver.cpp), [plugin.json](tests/regression/plugin.json), [run.py](tests/regression/run.py) | Load a test-only Qt driver into the installed executable. Follow real menu commands and key events, record each editor state, restart with the same profile, and compare the results with independent fixtures. |
| [command-coverage.tsv](tests/regression/command-coverage.tsv) | Match the names exposed by Keyboard Shortcuts with their independent tests or the project responsible for adding them. |
| [generated.sh](tests/regression/generated.sh), [witnesses.py](tests/regression/witnesses.py) | Run fresh generated sequences and retain the shortest reproduction found. Test the screen and editor-state detectors against known good and deliberately incorrect results. |
| [test-formats-regression.cpp](tests/qt/test-formats-regression.cpp), [formats.py](tests/regression/formats.py) | Exercise the visible import/export dialogs with external fixtures and independently read each resulting file. |

### Manuscript references and illustrations

| File | Purpose |
| --- | --- |
| [inlinereferences.h](src/qt/inlinereferences.h), [inlinereferences.cpp](src/qt/inlinereferences.cpp) | Parse and write named links, image references, size and flow options, and manuscript address fragments. Resolve local and web locations. |
| [manuscriptreferences.h](src/qt/manuscriptreferences.h), [manuscriptreferences.cpp](src/qt/manuscriptreferences.cpp) | Match titles, numbered list items and regular paragraphs, find the reference at a caret, and edit logical cell or paper text in one undo operation. |
| [referencecommands.cpp](src/qt/referencecommands.cpp) | Run hyperlink, image and address commands and open a target manuscript in its existing or new tab. |
| [referencedialogs.h](src/qt/referencedialogs.h), [referencedialogs.cpp](src/qt/referencedialogs.cpp) | Edit link destinations and image placement, preview wrapping, and rebase addresses copied from another manuscript. |
| [manuscriptimages.h](src/qt/manuscriptimages.h), [manuscriptimages.cpp](src/qt/manuscriptimages.cpp) | Retrieve local and web images and paint an unavailable image's address. |
| [editorillustrations.cpp](src/qt/editorillustrations.cpp), [imageflow.cpp](src/qt/imageflow.cpp) | Lay out text and pictures in a manuscript paragraph or table cell. The same geometry drives display, wrapping, hit testing, and caret placement. |
| [referenceformats.h](src/qt/referenceformats.h), [referenceformats.cpp](src/qt/referenceformats.cpp) | Translate Pretty Text references to and from rich text, HTML links, pictures, and document bookmarks. |
| [officemedia.h](src/qt/officemedia.h), [officemedia.cpp](src/qt/officemedia.cpp) | Write native word processor image drawings, archive members and relationships, and recover foreign embedded images. |
| [pdfimages.cpp](src/qt/pdfimages.cpp) | Fit images to the real PDF page or cell, including the two reading spans beside a centered picture. |
| [test-references.cpp](tests/qt/test-references.cpp) | Exercise reference syntax, editing, copy/paste path calculation, image rendering and Office/PDF interchange. |


### Pretty Text, editor controls and tests

| File | Purpose |
| --- | --- |
| [data/RSC_prettywriter_symbol.png](data/RSC_prettywriter_symbol.png) | Approved transparent square logo. The desktop and installer artwork is derived from these pixels. |
| [data/prettywriter-mascot.png](data/prettywriter-mascot.png) | Original transparent logo including the ™ for the README, offline Help and About. |
| [docs/Pretty-Text-Format.txt](docs/Pretty-Text-Format.txt) | Defines the UTF-8 manuscript notation with literal source examples for titles, emphasis, dividers, tables, code, links, images, escaping, and conversion from Crumb Writer 4.1.3. The Help menu opens the embedded copy. |
| [packaging/macos/highlighting.py](packaging/macos/highlighting.py) | Builds the pinned KDE highlighting library for both macOS architectures. |
| [packaging/release/changes/4.0.md](packaging/release/changes/4.0.md) | Preserves the Crumb Writer 4.0 release notes introducing Pretty Text v1, heading controls and its original spacing settings. |
| [packaging/release/changes/0.6.2.md](packaging/release/changes/0.6.2.md) | Records the introduction of the trademarked logo in the README and Help. |
| [packaging/release/changes/0.6.1.md](packaging/release/changes/0.6.1.md) | Describes literal monospaced blocks, nested examples, and the updated format specification. |
| [packaging/release/changes/0.6.0.md](packaging/release/changes/0.6.0.md) | Supplies version-specific release notes for importing Crumb Writer 4.1.3 manuscripts and companions into Pretty Writer™. |
| [src/qt/commandshortcuts.cpp](src/qt/commandshortcuts.cpp) | Owns live bindings, context conflicts, sequence recording and dispatch, restoration, and persistence. |
| [src/qt/commandshortcuts.h](src/qt/commandshortcuts.h) | Owns live bindings, context conflicts, sequence recording and dispatch, restoration, and persistence. |
| [src/qt/editorclipboard.cpp](src/qt/editorclipboard.cpp) | Copies visible and formatted selections and handles native, HTML, and RTF paste. |
| [src/qt/editormonoblock.cpp](src/qt/editormonoblock.cpp) | Creates, edits, copies and removes blocks in Writing View and coordinates their unwrapped layout. |
| [src/qt/formatcompanion.cpp](src/qt/formatcompanion.cpp) | Converts explicitly identified legacy titles and emphasis, remaps bookmark positions and coordinates recoverable publication of a manuscript and its authored companions. |
| [src/qt/formatcompanion.h](src/qt/formatcompanion.h) | Defines conversion coordinates, authored companion snapshots and the staging, completion and recovery interface for companion transactions. |
| [src/qt/manuscriptwhitespace.cpp](src/qt/manuscriptwhitespace.cpp) | Expands tabs at source-column stops and cleans spaces across logical paragraphs and table cells. |
| [src/qt/monoblock.cpp](src/qt/monoblock.cpp) | Recognizes and emits 100-code-point boundaries, parses an optional language name and maintains opening/closing pairs across document edits. |
| [src/qt/monoblock.h](src/qt/monoblock.h) | Defines block boundaries, language and content ranges and the per-document block index used in the editor and export. |
| [src/qt/monoblockexport.h](src/qt/monoblockexport.h) | Groups rich-text code paragraphs and preserves their language and group identity in Office paragraph styles. |
| [src/qt/monohighlighter.cpp](src/qt/monohighlighter.cpp) | Applies KDE language definitions to block lines, preserving inter-line syntax state. |
| [src/qt/monohighlighter.h](src/qt/monohighlighter.h) | Applies KDE language definitions to block lines, preserving inter-line syntax state. |
| [src/qt/prettytext.cpp](src/qt/prettytext.cpp) | Recognizes v2 titles, dividers, literal escapes and inline reference/emphasis spans. Maps displayed text, style changes and caret edits back to manuscript source. |
| [src/qt/prettytext.h](src/qt/prettytext.h) | Declares the v2 notation, divider styles, source-position tables and visible fragments shared by editing, navigation and export. |
| [src/qt/shortcutcommands.cpp](src/qt/shortcutcommands.cpp) | Registers local manuscript, panel, table, lookup and style commands, their identifiers, defaults and dispatch actions. |
| [src/qt/shortcuteditor.cpp](src/qt/shortcuteditor.cpp) | Builds the keyboard-shortcut settings dialog, reverse lookup, reassignment, alternates and restores. |
| [src/qt/shortcuthints.cpp](src/qt/shortcuthints.cpp) | Refreshes active keyboard sequences in menus, hints and controls. |
| [src/qt/textimport.cpp](src/qt/textimport.cpp) | Measures display columns and likely wrap widths. In plain- and fixed-text import, recognizes structural lines and joins wrapped prose while retaining their boundaries. |
| [src/qt/titleemphasis.h](src/qt/titleemphasis.h) | Resolves visible bold and italic emphasis in each title font, with an underline fallback. |
| [src/qt/writingspacing.h](src/qt/writingspacing.h) | Defines separate prose/list blank-line settings, the before/after title heights, ordinary blank height, Crumb and Generic margins, and tab-stop width. |
| [tests/qt/test-interchange.cpp](tests/qt/test-interchange.cpp) | Checks encoding detection, ordinary and fixed-width text import, export, and the Crumb Writer import dialog through saving and reopening the converted files. |
| [tests/qt/test-manuscriptwhitespace.cpp](tests/qt/test-manuscriptwhitespace.cpp) | Exercises virtual lines, source-column tabs, cleanup, list spacing, punctuation and actual blank-line repaint. |
| [tests/qt/test-monoblocks.cpp](tests/qt/test-monoblocks.cpp) | Exercises literal editing and copying, nested boundaries, preserving source when a block is created, highlighting, scrolling, and interchange. |
| [tests/qt/test-prettyediting.cpp](tests/qt/test-prettyediting.cpp) | Exercises typing, deletion, caret placement and rich copy/paste across visible prose, folded source symbols, title and divider lines, and direct source editing. |
| [tests/qt/test-prettytext.cpp](tests/qt/test-prettytext.cpp) | Verifies v2 marks, escaped literals, source offsets, styles, dividers, title parsing, and exact v1-to-v2 examples. |
| [tests/qt/test-shortcuts.cpp](tests/qt/test-shortcuts.cpp) | Exercises native keystrokes, assignment conflicts, settings, scoped dispatch, and hints across windows. |
| [tests/qt/test-smartlists.cpp](tests/qt/test-smartlists.cpp) | Types and pastes prefixes, accepts or cancels proposed list items, checks numbering across blanks and edits, and verifies the saved text through Undo. |
| [tests/qt/test-titlespacing.cpp](tests/qt/test-titlespacing.cpp) | Checks title-side and ordinary blank lines, configured heights, conversions and restoration of adjacent text, source locations and caret geometry. |
| [tests/qt/test-titleworkflow.cpp](tests/qt/test-titleworkflow.cpp) | Runs each title style through the controls, keyboard and save/reopen cycle, including neighboring titles and shared blank lines. |
| [tests/qt/test-writingcommands.cpp](tests/qt/test-writingcommands.cpp) | Exercises menu commands, Find/Replace, direct additions to Characters and Recurring, focus and scrolling in the panels, and navigation between genres. |

### Project files

| File | Purpose |
| --- | --- |
| [AGENTS.md](AGENTS.md) | Directs every contributor acting as an agent to the maintenance document. |
| [BETTER_AGENTS.md](BETTER_AGENTS.md) | Maintains the project history, decisions, working rules, manuscript reference, verification procedures and file map. |
| [README.md](README.md) | Introduces writing in both modes, installation, file formats, controls and licenses. Its Markdown supplies the offline Help topics. |
| [LICENSE](LICENSE) | Contains the GNU General Public License, version 3. The application uses GPL-3.0-only. |
| [docs/CC-BY-4.0.txt](docs/CC-BY-4.0.txt) | Contains the full Creative Commons Attribution 4.0 International license for the format specification. |
| [docs/Product-Notices.txt](docs/Product-Notices.txt) | Supplies the exact warranty, copyright, and trademark wording in About and in the installed package. |
| [NOTICE.md](NOTICE.md) | Identifies third-party components, their licenses, and where to find their notices and source. |
| [Makefile](Makefile) | Builds, tests and installs the editor with FreeBSD make or GNU make, including the desktop files and manual. |
| [CMakeLists.txt](CMakeLists.txt) | Defines the C core, Qt editor, native storage backend, resources, position-independent Qt code on ELF, test targets and platform-specific installation layouts. |
| [.gitattributes](.gitattributes) | Keeps the reference, notices and Help files byte-identical when Git checks them out on Windows. |
| [.gitignore](.gitignore) | Excludes local objects, generated Qt resources, test executables, Python caches and build output. |

### GitHub workflows

Start only the workflow needed for the task. Documentation edits and routine branch updates need no run. To start a test or an authorized release, open [Actions](https://github.com/AlfredoLlaquet/prettywriterapp/actions), select the workflow, and click **Run workflow**. Choose the branch and any test options, then click **Run workflow** again. Check that the run shows the intended commit.

Keep all workflows manual, including temporary tests. Use `workflow_dispatch` for direct requests and `workflow_call` for checks shared with another workflow. GitHub requires a [manually started workflow](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/manually-run-a-workflow) to exist on the default branch. For a test confined to a separate branch, use an existing manual workflow on that branch. Start new branches from a revision that contains the manual workflows. An older commit carries its own workflow definitions.

| Workflow and file | Purpose |
| --- | --- |
| [Build and test](.github/workflows/check.yml) | Checks FreeBSD, OpenBSD, and Linux by default. Choose **FreeBSD 15 only** or **Linux Flatpak only** for a smaller run. The release workflow always requests the full checks. |
| [Manuscript regression tests](.github/workflows/regression.yml) | Runs independent editing checks and reads all seventy exports on Linux. Retains the files, measurements and screenshots. Start it separately from the package checks. |
| [OpenBSD ports package](.github/workflows/openbsd.yml) | Builds the checksummed source archive and native OpenBSD 8.0 port, then checks an upgrade and a fresh installation in a separate virtual machine. |
| [macOS build and installer](.github/workflows/macos.yml) | Builds and tests on Intel and Apple silicon, collects the native audit artifacts, makes a universal disk image and exercises installation. |
| [Windows installer](.github/workflows/windows.yml) | Builds the x64 editor and installer, captures native appearance, and exercises installation and upgrade on Windows. |
| [Publish desktop installers](.github/workflows/release.yml) | On an explicit publication request, checks the version and commit, calls the platform builds, verifies the manuscript tests on the same revision, signs the build records and publishes the verified installers. |

### Artwork, desktop integration and data

| File | Purpose |
| --- | --- |
| [bsd-first.svg](data/bsd-first.svg) | Provides the BSD first badge shown in the README. |
| [bsd-first-about.png](data/bsd-first-about.png) | Provides the offline BSD first badge for the light About dialog. |
| [bsd-first-about-dark.png](data/bsd-first-about-dark.png) | Provides the badge variant for a dark About dialog. |
| [bsd-first-LICENSE](data/bsd-first-LICENSE) | Carries the CC0 dedication for the BSD first artwork. |
| [prettywriter.qrc](data/prettywriter.qrc) | Assigns Qt resource paths to the application icons, symbols, badges, licenses, component notices and README. |
| [16×16](data/icons/16x16/apps/org.thecrumbs.PrettyWriter.png), [24×24](data/icons/24x24/apps/org.thecrumbs.PrettyWriter.png), [32×32](data/icons/32x32/apps/org.thecrumbs.PrettyWriter.png), [48×48](data/icons/48x48/apps/org.thecrumbs.PrettyWriter.png), [64×64](data/icons/64x64/apps/org.thecrumbs.PrettyWriter.png), [128×128](data/icons/128x128/apps/org.thecrumbs.PrettyWriter.png), [256×256](data/icons/256x256/apps/org.thecrumbs.PrettyWriter.png) | Provides the application icon rasterized at each listed size for the desktop and Qt resources. The macOS icon builder uses this artwork too. |
| [org.thecrumbs.PrettyWriter.desktop](data/org.thecrumbs.PrettyWriter.desktop) | Defines the desktop launcher, application icon, executable and supported file type. |
| [symbols.tsv](data/symbols.tsv) | Supplies the offline Insert Symbol catalog, including glyphs, code points, names, search terms and themes. |
| [update-symbols.py](data/update-symbols.py) | Regenerates the Unicode symbols and emoji sequences from local Unicode 18.0 data, retaining the curated catalog. |
| [unicode-LICENSE.txt](data/unicode-LICENSE.txt) | Preserves the Unicode data license that ships with the symbol catalog. |

### Platform packaging

| File | Purpose |
| --- | --- |
| [Info.plist.in](packaging/macos/Info.plist.in) | Template for the app bundle identifier, version, executable, icon and document associations. |
| [Read-me.txt](packaging/macos/Read-me.txt) | Gives Finder installation, first-launch, verification, upgrade and removal instructions inside the disk image. |
| [build.sh](packaging/macos/build.sh) | Builds, deploys, signs and tests one native CPU build, then archives the bundle and matching dependency sources. |
| [bundle.py](packaging/macos/bundle.py) | Relocates linked libraries, combines Intel and Apple silicon binaries and notices, signs the app and verifies bundle contents. |
| [dmg.sh](packaging/macos/dmg.sh) | Assembles the two native builds into the drag-to-Applications disk image. |
| [icon.sh](packaging/macos/icon.sh) | Converts the shared application artwork into the Finder icon. |
| [test-dmg.sh](packaging/macos/test-dmg.sh) | Tests mounting, installing, opening, upgrading and removing the packaged app on a native Mac. |
| [test-window.swift](packaging/macos/test-window.swift) | Identifies the installed app’s visible window and frame, or requests a normal quit, for the disk-image tests. |
| [dist.py](packaging/openbsd/dist.py) | Builds a deterministic ports distfile from tracked sources and pinned word data and verifies or regenerates its checksum. |
| [Makefile](packaging/openbsd/port/Makefile) | Defines the native OpenBSD port, dependencies, CMake options and installation of bundled dictionaries and notices. |
| [distinfo](packaging/openbsd/port/distinfo) | Records the SHA-256 digest and byte size of the distfile expected by the port. |
| [DESCR](packaging/openbsd/port/pkg/DESCR) | Supplies the package’s description for the OpenBSD ports and package tools. |
| [PLIST](packaging/openbsd/port/pkg/PLIST) | Lists the files installed by the port and the desktop database and icon-cache updates. |
| [org.thecrumbs.PrettyWriter.json](packaging/flatpak/org.thecrumbs.PrettyWriter.json) | Pins modules, runtime, application ID and desktop permissions for the Linux Flatpak. |
| [org.thecrumbs.PrettyWriter.metainfo.xml.in](packaging/flatpak/org.thecrumbs.PrettyWriter.metainfo.xml.in) | Provides the installed app’s AppStream metadata, release version and date. |
| [build.sh](packaging/flatpak/build.sh) | Exports the x86_64 Linux bundle and its corresponding sources from the checked-out git revision. |
| [test-install.sh](packaging/flatpak/test-install.sh) | Installs, launches, upgrades and removes the Flatpak in an isolated account. |
| [build.py](packaging/unix/build.py) | Builds a FreeBSD pkg from the Unix installation tree with the manifest, notices and matching upgrade fixture. |
| [test-install.sh](packaging/unix/test-install.sh) | Tests FreeBSD pkg contents, clean install, launch, upgrade and removal while preserving the writer’s files. |
| [test-plasma-wayland.sh](packaging/unix/test-plasma-wayland.sh) | Runs the installed editor as an ordinary FreeBSD account under Plasma Wayland or headless Cage. Verifies the application ID, the buffer displayed for its window, and its byte-identical manuscript backup. |
| [PDF-HELPER.txt](packaging/windows/PDF-HELPER.txt) | Documents the separate Poppler PDF reader, its build and the source and notices shipped with it. |
| [prettywriter.ico](packaging/windows/prettywriter.ico) | Supplies the Windows executable and installer icon. |
| [prettywriter.manifest](packaging/windows/prettywriter.manifest) | Declares the executable’s Windows compatibility and runtime settings. |
| [prettywriter.rc.in](packaging/windows/prettywriter.rc.in) | Templates the version, icon and application manifest into the Windows executable’s resources. |
| [deploy.py](packaging/windows/deploy.py) | Stages the Windows Qt plugins, runtime DLLs, PDF helper data and related deployment files. |
| [installer.ps1](packaging/windows/installer.ps1) | Reads the app version, invokes Inno Setup and supplies the installer license and upgrade fixture. |
| [setup.iss](packaging/windows/setup.iss) | Defines the installer’s files, wizard pages, shortcuts, file registration and uninstall behavior. |
| [test-install.ps1](packaging/windows/test-install.ps1) | Exercises the Windows setup, installed files, window activation, upgrade and uninstall while checking personal files. |

### Release and shared packaging tools

| File | Purpose |
| --- | --- |
| [assets.py](packaging/release/assets.py) | Reads the version from the application header and supplies installer filenames and expanded release notes. |
| [3.0.md](packaging/release/changes/3.0.md) | Records the 3.0 release changes to tabs, structured prose, backup comparison and package coverage. |
| [3.1.md](packaging/release/changes/3.1.md) | Records the 3.1 changes to menus, document conversion, restoration, offline help and the OpenBSD package. |
| [3.2.md](packaging/release/changes/3.2.md) | Records the 3.2 changes to folded heading markers, new tabs and choosing a name to insert. |
| [4.1.3.md](packaging/release/changes/4.1.3.md) | Summarizes 4.1.3 features and Linux Flatpak distribution. |
| [3.3.md](packaging/release/changes/3.3.md) | Records the 3.3 changes to explicit first-line titles and two-key commands. |
| [notes.md](packaging/release/notes.md) | Provides the shared release-page text with placeholders for versioned downloads and release-specific changes. |
| [prepare.py](packaging/release/prepare.py) | Collects the installers and matching source archives, splits oversized source downloads and writes the checksum list. |
| [publish.sh](packaging/release/publish.sh) | Publishes the tested assets from a draft, checks uploaded digests and verifies the immutable release and installer assets. |
| [brew_sources.py](packaging/shared/brew_sources.py) | Finds matching sources, recipes, patches and notices for the Homebrew libraries and Qt deployed on macOS. |
| [msys_sources.py](packaging/shared/msys_sources.py) | Identifies the MSYS2 packages supplying the deployed Windows binaries and collects their notices, source and build recipes. |
| [source_files.py](packaging/shared/source_files.py) | Downloads and hashes archives, extracts upstream notices and indexes source files for the native packagers. |
| [stage.py](packaging/shared/stage.py) | Stages the pinned American English spelling dictionary and coordinates thesaurus, source and third-party notice collection. |
| [thesaurus.py](packaging/shared/thesaurus.py) | Stages the pinned American English MyThes/WordNet data, index and redistribution notices. |

### C core and platform I/O

| File | Purpose |
| --- | --- |
| [crumb.h](src/crumb.h), [crumb.c](src/crumb.c) | Defines and implements UTF-8 crumb header parsing, field offsets, word counting and detection of candidate web links. |
| [spacing.h](src/spacing.h), [spacing.c](src/spacing.c) | The inherited C helper collapses ordinary spaces and tabs and normalizes line ends when explicitly called. Native v2 manuscript serialization preserves the authored horizontal space and trailing lines. |
| [draft.h](src/draft.h), [draft.c](src/draft.c) | Defines and implements writing, finding and removing a writer’s private UTF-8 recovery drafts. |
| [storage.h](src/storage.h), [storage.c](src/storage.c) | Defines and implements shared manuscript reads, newline preservation, conflict checks, write gates, Save As and backup handling. |
| [storage-platform.h](src/storage-platform.h) | Defines the native disk snapshot and the contract for path resolution, reading, backup and atomic replacement. |
| [storage-posix.c](src/storage-posix.c) | Implements file identity, backups and checked atomic replacement on POSIX systems. |
| [storage-windows.c](src/storage-windows.c) | Implements the same disk operations with Windows paths, handles and file identities. |
| [pdftext.cpp](src/windows/pdftext.cpp) | Runs the separate Poppler C++ helper that extracts UTF-8 text from a PDF supplied on standard input. |

### Qt application, windows and layout

| File | Purpose |
| --- | --- |
| [main.cpp](src/qt/main.cpp) | Starts Qt, handles command-line options and package diagnostics, and enters the application event loop. |
| [application.h](src/qt/application.h), [application.cpp](src/qt/application.cpp) | Handles single-instance activation, command-line documents, window creation, recovery and application-wide quit. |
| [mainwindow.h](src/qt/mainwindow.h), [mainwindow.cpp](src/qt/mainwindow.cpp) | Defines the main window, assembles active-session controls and manages shared focus, appearance, footer and status. |
| [windowcommands.cpp](src/qt/windowcommands.cpp) | Builds the menus, toolbar, shortcuts and navigation focus commands for the main window. |
| [formattingtoolbar.cpp](src/qt/formattingtoolbar.cpp) | Creates and synchronizes the writing font, size and line-style controls and applies a chosen style to the active document. |
| [manuscripttabs.cpp](src/qt/manuscripttabs.cpp) | Opens, selects, moves, closes and reopens sessions in tabs, including save confirmation and path reuse. |
| [workspacestate.cpp](src/qt/workspacestate.cpp) | Saves and restores tab order, active session, named or recovery paths, selections and scroll positions. |
| [manuscriptsession.h](src/qt/manuscriptsession.h), [manuscriptsession.cpp](src/qt/manuscriptsession.cpp) | Owns one manuscript’s editor, file store and tools. Coordinates loading, saving, jumping and status for that document. |
| [manuscripttools.cpp](src/qt/manuscripttools.cpp) | Connects a session’s writing panels, symbols, statistics and authored companion lifecycle to its window. |
| [manuscriptcommands.cpp](src/qt/manuscriptcommands.cpp) | Reports or cancels a pending key sequence for the active manuscript through the window’s live shortcut registry. |
| [preferences.h](src/qt/preferences.h), [preferences.cpp](src/qt/preferences.cpp) | Stores application settings, including writing and mode options, and presents the Settings window with an entry point to the shortcut editor. |
| [buildinfo.h](src/qt/buildinfo.h) | Supplies the version and repository URL used by the app and build tooling. |
| [aboutdialog.cpp](src/qt/aboutdialog.cpp) | Builds About with project credits, the repository link, the BSD first badge and its offline license. |
| [helpwindow.cpp](src/qt/helpwindow.cpp) | Builds searchable offline Help, the v2 format reference and license views from the embedded manual, specification, software license and third-party notices. |
| [controltheme.h](src/qt/controltheme.h), [controltheme.cpp](src/qt/controltheme.cpp) | Applies native, light and dark control palettes and keeps theme and standard button icons in sync. |
| [editorcolors.h](src/qt/editorcolors.h) | Computes foreground, warning, title-spacing hint, selection and paper colors from the active palette. |
| [commandicons.h](src/qt/commandicons.h), [commandicons.cpp](src/qt/commandicons.cpp) | Draws scalable command icons and supplies keyboard-aware menu buttons, search clear buttons and file-dialog icons. |
| [promptlineedit.h](src/qt/promptlineedit.h), [promptlineedit.cpp](src/qt/promptlineedit.cpp) | Keeps search prompts readable as the widget and its ancestors change style, palette or focus. |
| [layoutcolumns.h](src/qt/layoutcolumns.h) | Applies saved column visibility to the columns available in the current mode and keeps at least one available column visible. |
| [layoutparts.h](src/qt/layoutparts.h), [layoutparts.cpp](src/qt/layoutparts.cpp) | Adapts panels and table columns to the layout editor’s ordering, sizing and visibility controls. |
| [layoutdialog.cpp](src/qt/layoutdialog.cpp) | Presents the controls for moving, resizing and showing or hiding the available layout parts. |
| [windowlayout.h](src/qt/windowlayout.h), [windowlayout.cpp](src/qt/windowlayout.cpp) | Tracks, persists and restores dialog and manuscript window geometry, panels, columns and their default layout. |
| [packagesmoke.h](src/qt/packagesmoke.h), [packagesmoke.cpp](src/qt/packagesmoke.cpp) | Checks an installed editor’s exposed window, resources, syntax definitions, US English dictionaries, PDF round trip, Unicode saves, backups and companion paths. |

### Manuscript model, editing and formats

| File | Purpose |
| --- | --- |
| [crumbmodel.h](src/qt/crumbmodel.h), [crumbmodel.cpp](src/qt/crumbmodel.cpp) | Classifies lines and modes, indexes crumb headers and genres, tracks numbering warnings, heading roles and word totals. |
| [crumbwriterimport.h](src/qt/crumbwriterimport.h), [crumbwriterimport.cpp](src/qt/crumbwriterimport.cpp) | Reads v1 prose, title prefixes, emphasis, footnotes, and dividers, escapes literal v2 signs, and maps original lines to the converted manuscript. |
| [crumbwriterprogress.h](src/qt/crumbwriterprogress.h), [crumbwriterprogress.cpp](src/qt/crumbwriterprogress.cpp) | Runs the Crumb Writer import in the background and lets the writer pause, resume, or cancel a long import. |
| [crumbwritertable.h](src/qt/crumbwritertable.h), [crumbwritertable.cpp](src/qt/crumbwritertable.cpp) | Reads 4.1.3 padding and cell paragraphs, converts inline emphasis, renders the v2 grid at its existing widths, and maps the source rows. |
| [crumbwritercompanions.h](src/qt/crumbwritercompanions.h), [crumbwritercompanions.cpp](src/qt/crumbwritercompanions.cpp) | Reads the four optional v1 companions, resolves and remaps bookmark locations, and reports missing or unreadable inputs to the import dialog. |
| [genericparagraph.h](src/qt/genericparagraph.h) | Defines title size scales and helpers for recognizing the old separate underline rows used by earlier manuscripts and their bookmark anchors. |
| [manuscripteditor.h](src/qt/manuscripteditor.h), [manuscripteditor.cpp](src/qt/manuscripteditor.cpp) | Owns the writing widget, text highlighting, presentation of hidden source marks, typography, and editing/caret behavior. |
| [editorinput.cpp](src/qt/editorinput.cpp) | Dispatches native key and input-method events to editing, punctuation, completion, spacing, word deletion and undo handling. |
| [prettytable.h](src/qt/prettytable.h), [prettytable.cpp](src/qt/prettytable.cpp) | Parses, repairs, wraps and renders a grid, maps positions and validates row, column and width edits. |
| [editortable.cpp](src/qt/editortable.cpp) | Edits cells through the source mapping, navigates the grid and applies lists within a column. |
| [tableview.h](src/qt/tableview.h), [tableview.cpp](src/qt/tableview.cpp) | Shapes each cell at the writing font size, measures logical rows, resolves visual line navigation, and paints styled text, selections and borders. |
| [editortableview.cpp](src/qt/editortableview.cpp) | Connects logical screen rows to the manuscript cursor, viewport, scrollbars, current-row highlighting, hit tests and input methods. |
| [tablecommands.cpp](src/qt/tablecommands.cpp) | Implements table insertion, style changes, row/column/width operations, validation, deletion and conversion to ordinary paragraphs. |
| [formattables.h](src/qt/formattables.h), [formattables.cpp](src/qt/formattables.cpp) | Maps source grids to formatted document tables, supports Markdown fenced grids and supplies the shared export table representation. |
| [officetables.h](src/qt/officetables.h), [officetables.cpp](src/qt/officetables.cpp) | Reads and writes native Word and OpenDocument table rows, cell content, widths and border properties. |
| [editorviewport.cpp](src/qt/editorviewport.cpp) | Paints the active paper, caret, completion and spacing hints, and the virtual end marker. Handles scrolling, resizing and positions beyond the final line. |
| [committedpunctuation.h](src/qt/committedpunctuation.h), [committedpunctuation.cpp](src/qt/committedpunctuation.cpp) | Tracks newly committed characters and resolves smart punctuation, including elisions, in the current typing context. |
| [genericlist.h](src/qt/genericlist.h), [genericlist.cpp](src/qt/genericlist.cpp) | Recognizes and continues bullet, number, letter and Roman-numeral prefixes and reconciles an explicitly typed or pasted prefix. |
| [guillemetmarkup.h](src/qt/guillemetmarkup.h) | Reads paired double guillemets in legacy conversion. Pretty Text v2 gives ordinary guillemets to the writer. |
| [guillemetediting.cpp](src/qt/guillemetediting.cpp) | Applies v2 bold and italics to visible selections, including table cells, and maintains the style for subsequent typing. It also stores and clears pending list proposals for the editor to paint. |
| [manuscripttext.h](src/qt/manuscripttext.h), [manuscripttext.cpp](src/qt/manuscripttext.cpp) | Converts between manuscript text and Qt blocks, preserves literal characters, and maps source positions for editing and selections. |
| [manuscriptspacing.h](src/qt/manuscriptspacing.h) | Detects empty or horizontal-whitespace-only blocks and decodes CRLF and CR to Qt paragraph breaks. Horizontal spaces and terminal blank lines survive. |
| [manuscriptcase.h](src/qt/manuscriptcase.h) | Provides full Unicode case folding with an ASCII fast path for manuscript comparisons. |
| [manuscriptnumbers.h](src/qt/manuscriptnumbers.h) | Formats grouped counts and fixed-point values for the display locale. |
| [textkeys.h](src/qt/textkeys.h) | Recognizes printable AltGr and macOS Option input so the editor can distinguish composed text from shortcuts. |
| [wordselection.h](src/qt/wordselection.h), [wordselection.cpp](src/qt/wordselection.cpp) | Computes word-selection boundaries for a pointer gesture and for the keyboard caret. |
| [vimotion.h](src/qt/vimotion.h), [vimotion.cpp](src/qt/vimotion.cpp) | Parses suffix-count movement commands and computes destinations for graphemes, words, lines, wrapped rows and literal searches. |
| [viselection.h](src/qt/viselection.h), [viselection.cpp](src/qt/viselection.cpp) | Manages the live selection preview, command text, input-method composition, acceptance and restoration on cancel. |
| [documentstore.h](src/qt/documentstore.h), [documentstore.cpp](src/qt/documentstore.cpp) | Queues revisioned saves, moves disk work off the GUI thread and coordinates recovery, conflicts and closing. |
| [manuscriptpath.h](src/qt/manuscriptpath.h) | Derives native manuscript and authored companion names, preserves dotted base names, and compares file identity and prospective save paths for duplicate detection. |
| [textcompanion.h](src/qt/textcompanion.h), [textcompanion.cpp](src/qt/textcompanion.cpp) | Locks UTF-8 companion files, detects changes against the last read and atomically writes or carries them to a new path. |
| [manuscriptoptions.h](src/qt/manuscriptoptions.h), [manuscriptoptions.cpp](src/qt/manuscriptoptions.cpp) | Applies the selected line style and manages the startup-backup comparison dialog for one session. |
| [backupcomparison.h](src/qt/backupcomparison.h), [backupcomparison.cpp](src/qt/backupcomparison.cpp) | Compares live paragraphs with the startup backup and displays changed passages side by side. |
| [fileconversion.cpp](src/qt/fileconversion.cpp) | Presents import/export choices and encoding previews, dispatches explicit Crumb Writer imports to an unsaved session, and reports the outcome. |
| [documentformats.h](src/qt/documentformats.h), [documentformats.cpp](src/qt/documentformats.cpp) | Defines the import/export formats and dispatches text conversion, fixed-width handling, PDF and Qt document I/O. |
| [formatprose.cpp](src/qt/formatprose.cpp) | Maps v2 titles, dividers, emphasis, references, code and tables into formatted paragraphs and back for supported interchange formats. |
| [officeformats.cpp](src/qt/officeformats.cpp) | Reads Office XML from ZIP entries and writes DOCX and ODT containers with paragraphs and styles. |
| [rtfimport.cpp](src/qt/rtfimport.cpp) | Interprets RTF input for import into an editable document. |
| [pdfimport-macos.mm](src/qt/pdfimport-macos.mm) | Extracts text from PDF pages on macOS using PDFKit. |

### Navigation, search and writing tools

| File | Purpose |
| --- | --- |
| [navigation.h](src/qt/navigation.h), [navigation.cpp](src/qt/navigation.cpp) | Builds the current-piece and visit panels, tracks back/forward positions, and presents Genres or Titles with mode-specific, multiline shortcut hints. |
| [crumbtitlelabel.h](src/qt/crumbtitlelabel.h), [crumbtitlelabel.cpp](src/qt/crumbtitlelabel.cpp) | Displays a two-line preview of the current title and opens the complete title. |
| [titleoutline.h](src/qt/titleoutline.h), [titleoutline.cpp](src/qt/titleoutline.cpp) | Builds the generic heading tree, supports document or alphabetical order, and follows the active heading. |
| [panelsearch.h](src/qt/panelsearch.h), [panelsearch.cpp](src/qt/panelsearch.cpp) | Provides in-place list and tree search, keyboard traversal and activation for sidebar panels. |
| [searchengine.h](src/qt/searchengine.h), [searchengine.cpp](src/qt/searchengine.cpp) | Matches literal text and regular expressions, maps offsets, expands captured text and plans replacements. |
| [searchpanel.h](src/qt/searchpanel.h), [searchpanel.cpp](src/qt/searchpanel.cpp) | Presents Find, Replace and number navigation, handles focus, and indexes, highlights and previews matches for the active document. |
| [searchtext.h](src/qt/searchtext.h), [searchtext.cpp](src/qt/searchtext.cpp) | Maps visible prose and complete logical cells to literal document positions and per-line highlight fragments for Find, Replace, and spelling review. |
| [searchhistory.h](src/qt/searchhistory.h), [searchhistory.cpp](src/qt/searchhistory.cpp) | Persists queries with their search options and imports earlier history entries. |
| [bookmarkanchors.h](src/qt/bookmarkanchors.h), [bookmarkanchors.cpp](src/qt/bookmarkanchors.cpp) | Tracks named bookmarks through edits and undo and relocates moved lines by their saved text and neighbors. |
| [bookmarkfile.h](src/qt/bookmarkfile.h), [bookmarkfile.cpp](src/qt/bookmarkfile.cpp) | Reads, migrates and atomically writes the versioned JSON bookmark companion with conflict checks, and manages bookmark names and categories. |
| [bookmarks.h](src/qt/bookmarks.h), [bookmarks.cpp](src/qt/bookmarks.cpp) | Connects the bookmark manager and editing dialogs to the active manuscript and its save lifecycle. |
| [dailycount.h](src/qt/dailycount.h), [dailycount.cpp](src/qt/dailycount.cpp) | Maintains daily crumb identities or net word baselines and checkpoints them across saves and reopened documents. |
| [statisticsdialog.h](src/qt/statisticsdialog.h), [statisticsdialog.cpp](src/qt/statisticsdialog.cpp) | Displays manuscript count, word total and average and copies the figures to the clipboard. |
| [todaycountdialog.h](src/qt/todaycountdialog.h), [todaycountdialog.cpp](src/qt/todaycountdialog.cpp) | Provides keyboard-accessible adjustment of the daily count. |
| [synonymentry.h](src/qt/synonymentry.h) | Holds the aliases in a Character or Recurring group and its exclusion flag for autocomplete. |
| [synonymfile.h](src/qt/synonymfile.h), [synonymfile.cpp](src/qt/synonymfile.cpp) | Parses and writes quoted, comma-separated alias groups in the Characters and Recurring companions and applies edits and Save As. |
| [synonymmatch.h](src/qt/synonymmatch.h), [synonymmatch.cpp](src/qt/synonymmatch.cpp) | Indexes aliases for complete mentions, neighboring occurrences and name completion. |
| [synonympanel.h](src/qt/synonympanel.h), [synonympanel.cpp](src/qt/synonympanel.cpp) | Builds the Characters and Recurring panels and their menus and connects groups, genre occurrences and companion edits. |
| [synonymresults.h](src/qt/synonymresults.h), [synonymresults.cpp](src/qt/synonymresults.cpp) | Lists the matching passages for a group, shows its whole paragraph on hover with all hits in bold, refreshes results after edits and jumps to the chosen occurrence. |
| [synonymsettings.cpp](src/qt/synonymsettings.cpp) | Presents the marking and autocomplete preferences for names in the manuscript. |
| [synonymwriting.h](src/qt/synonymwriting.h), [synonymwriting.cpp](src/qt/synonymwriting.cpp) | Applies alias highlighting and inline suggestions, lets the writer choose a name and navigates occurrences. |
| [spellwords.h](src/qt/spellwords.h), [spellwords.cpp](src/qt/spellwords.cpp) | Loads the American English Hunspell data, identifies words and phrase exemptions, and supplies issues and suggestions. |
| [spellcheck.h](src/qt/spellcheck.h), [spellcheck.cpp](src/qt/spellcheck.cpp) | Coordinates spelling scans, correction at the caret, review, and persistence of a manuscript’s dictionary. |
| [spellreview.h](src/qt/spellreview.h), [spellreview.cpp](src/qt/spellreview.cpp) | Implements the review and manuscript dictionary dialogs and their actions. |
| [thesaurus.h](src/qt/thesaurus.h), [thesaurus.cpp](src/qt/thesaurus.cpp) | Locates the offline English thesaurus data and looks up a word’s senses and alternatives with MyThes. |
| [wordtools.h](src/qt/wordtools.h), [wordtools.cpp](src/qt/wordtools.cpp) | Provides selection and replacement from the offline thesaurus and constructs Merriam-Webster lookup URLs. |
| [manuscriptlinks.h](src/qt/manuscriptlinks.h), [manuscriptlinks.cpp](src/qt/manuscriptlinks.cpp) | Resolves web-link hit ranges in UTF-16 text and opens validated browser targets. |
| [symbolcatalog.h](src/qt/symbolcatalog.h), [symbolcatalog.cpp](src/qt/symbolcatalog.cpp) | Loads and indexes the bundled symbol catalog for name, literal and Unicode code-point lookup. |
| [symbolpicker.h](src/qt/symbolpicker.h), [symbolpicker.cpp](src/qt/symbolpicker.cpp) | Displays the symbol grid, preview, search and favorites and inserts the selected character. |

### Tests and desktop fixtures

| File | Purpose |
| --- | --- |
| [test-crumb.c](tests/test-crumb.c) | Checks the C parser, field positions, first-line delimiters in text containing URLs and word counts against the native shell rule. |
| [test-storage.c](tests/test-storage.c) | Checks normalization, backups, conflicts, newline and BOM handling, and guarded publication of manuscript bytes. |
| [test-release-assets.py](tests/test-release-assets.py) | Checks package naming and revisions, README navigation, platform identity, versioned download names and checksums of staged release files. |
| [build-krohnkite.sh](tests/build-krohnkite.sh) | Builds the KWin tiling extension used by the native desktop tests. |
| [check-krohnkite.py](tests/check-krohnkite.py) | Drives writing and navigation in tiled Plasma windows and checks geometry, focus, text and native keyboard behavior. |
| [check-wayland.py](tests/check-wayland.py) | Sends desktop input through Weston and checks the native Wayland editor, selections, saves and manuscript bytes. |
| [sample-x11-paper.c](tests/sample-x11-paper.c) | Samples a pixel from an X11 window for active and inactive manuscript paper checks. |
| [gui-audit-x11.sh](tests/gui-audit-x11.sh) | Runs the native appearance audit in an X11 session with a window manager. |
| [gui-audit-windows11.ps1](tests/gui-audit-windows11.ps1) | Installs the x64 package and captures the native Windows 11 appearance audit and environment details. |
| [gui-audit.h](tests/qt/gui-audit.h) | Declares the shared capture, measurement and assertion interface for the native GUI audit. |
| [gui-audit-windows.cpp](tests/qt/gui-audit-windows.cpp) | Drives the editor’s windows, dialogs, searches and popups through their normal controls for cross-platform screenshots. |
| [test-gui-audit.cpp](tests/qt/test-gui-audit.cpp) | Runs the native audit, captures rendered views and reports contrast measurements and failed checks by theme. |
| [test-appearance.cpp](tests/qt/test-appearance.cpp) | Checks palettes, themed command icons and readable native prompts. |
| [test-bookmarks.cpp](tests/qt/test-bookmarks.cpp) | Checks bookmark persistence, conflicts, live anchors, manager dialogs, and bookmark locations and metadata after importing Crumb Writer companions. |
| [test-documentstore.cpp](tests/qt/test-documentstore.cpp) | Exercises save revisions, in-flight writes, cancellation, conflicts, recovery, and preservation of a new import’s companion files. |
| [test-editor.cpp](tests/qt/test-editor.cpp) | Exercises manuscript input, spacing, punctuation, editing, undo, selection and folded-marker behavior. |
| [test-layout.cpp](tests/qt/test-layout.cpp) | Exercises panel and column order and visibility, tiled versus floating windows and recovery after a display disappears. |
| [test-manuscriptoptions.cpp](tests/qt/test-manuscriptoptions.cpp) | Checks global mode preferences across manuscripts, Undo-preserving emphasis controls, and read-only startup-backup comparisons. |
| [test-model.cpp](tests/qt/test-model.cpp) | Checks mode detection, parsing, headings, numbering and counts. Can report per-line counts or whole-manuscript statistics for a file. |
| [test-navigation.cpp](tests/qt/test-navigation.cpp) | Exercises history, genre and title navigation, multiline shortcut hints, panel searches and keyboard selection. |
| [test-release31.cpp](tests/qt/test-release31.cpp) | Covers editing controls, import/export formats and session and draft restoration introduced around 3.1. |
| [test-resize.cpp](tests/qt/test-resize.cpp) | Measures completed paints during typing and resizing with large manuscripts and verifies the resulting text and caret. |
| [test-search.cpp](tests/qt/test-search.cpp) | Exercises literal and regex search, history, focus, previews, replacement and offsets across hidden headings. |
| [test-spelling.cpp](tests/qt/test-spelling.cpp) | Checks dictionary lookup, exemptions, review actions and companion persistence and failures. |
| [test-prettytable.cpp](tests/qt/test-prettytable.cpp) | Verifies native and imported v1 grids, widths, padding, Unicode display positions, wrapping, repair, and row/column edits. |
| [test-tableediting.cpp](tests/qt/test-tableediting.cpp) | Exercises cell editing through real input events, including cursor movement, emphasis, smart lists, undo and raw views. |
| [test-tablecommands.cpp](tests/qt/test-tablecommands.cpp) | Drives the real Table menu, dialogs, availability, selection, sizing, deletion and conversion commands. |
| [test-officetables.cpp](tests/qt/test-officetables.cpp) | Covers native Word and OpenDocument table structure and cell content. |
| [test-tableexports.cpp](tests/qt/test-tableexports.cpp) | Verifies table representation and text preservation across document export formats. |
| [test-symbols.cpp](tests/qt/test-symbols.cpp) | Checks catalog lookups, symbol picker navigation, insertion and favorites. |
| [test-synonyms.cpp](tests/qt/test-synonyms.cpp) | Tests alias-group grammar, persistence, overlap matching, panel behavior and the full, scrollable occurrence hint. |
| [test-synonymwriting.cpp](tests/qt/test-synonymwriting.cpp) | Exercises name suggestions, completion, highlighting and navigation while writing. |
| [test-vi.cpp](tests/qt/test-vi.cpp) | Tests movement parsing, previews, input methods, selection across folded or wrapped rows, and restoring the caret and viewport. |
| [test-window.cpp](tests/qt/test-window.cpp) | Exercises commands and focus through the main window, including tabs, recovery, dialogs and duplicate manuscript paths. |
| [test-wordtools.cpp](tests/qt/test-wordtools.cpp) | Checks word selection, thesaurus actions and dictionary web targets. |

### Vendored MyThes engine

| File | Purpose |
| --- | --- |
| [.gitattributes](third_party/mythes/.gitattributes) | Preserves upstream whitespace conventions for the vendored source and license during Git checks. |
| [README.md](third_party/mythes/README.md) | Identifies the upstream revision, source files, license and separately staged word data. |
| [COPYING](third_party/mythes/COPYING) | Preserves the upstream MyThes license for redistribution. |
| [mythes.hxx](third_party/mythes/mythes.hxx), [mythes.cxx](third_party/mythes/mythes.cxx) | Declares and implements the vendored thesaurus lookup engine used by Pretty Writer™. |

## Crumb Writer history and inherited technical record

This is the historical record through Crumb Writer 4.1.3. The release names, checksums, instructions, defaults and examples below describe those releases. Historical source links open the files at the fork point. The [current development guide](#current-development-guide) and [current file map](#repository-file-map) describe Pretty Writer™.

### Decisions at the fork

Read this document before changing the repository. In the same change, enter the date, the decision, its reason, and the affected files in the history or decision record. Revise the corresponding directive or technical section. Add, rename or remove paths in the file map as the tree changes. Record what was verified so the next maintainer can reproduce the check. Retain superseded decisions in the history and keep the operational guidance current.

| Decision and reason | Directive for subsequent work | Files that carry the decision |
| --- | --- | --- |
| One maintenance document. The November 30 migration brought the former manual and the project record together. | Keep the opening paragraph verbatim and first. The entire root AGENTS.md is the one-sentence pointer to this guide. Keep the README’s exact bold-name attribution immediately after its title and its prescribed invitation to read The Crumbs at the end. Present purpose, scope, installation and use first, with technical details collected in the final Nerd Section. Maintain these rules, the history, technical reference and complete file map together. For a manual rename, update its README link, both installation paths and every platform check that expects the installed filename. | [AGENTS.md](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/AGENTS.md), [BETTER_AGENTS.md](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md), [README.md](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/README.md), [Makefile](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/Makefile), [CMakeLists.txt](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/CMakeLists.txt), [platform packaging](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#platform-packaging), [workflows](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#github-workflows) |
| One physical line carries one crumb or prose paragraph. A paragraph can wrap around Saturn and still count as one file line. | Derive the mode from the first line. Preserve the distinction between disk bytes, parser character offsets and Qt cursor offsets when changing count, selection, search or formatting behavior. Check the first-line work title separately when counting a single crumb. | [C parser](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/crumb.c), [model](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/crumbmodel.cpp), [Qt text adapter](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripttext.cpp), [model tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-model.cpp) |
| A writer can keep several documents open while a save is in flight. | Keep each document’s state with its session, save its latest revision on an accepted close, protect against external file changes, and carry the companion data to the correct destination on Save As or recovery. | [Session](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscriptsession.cpp), [document store](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/documentstore.cpp), [disk operations](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/storage.c), [companion writer](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/textcompanion.cpp), [save tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-documentstore.cpp) |
| Version 4 places each Generic heading marker on the same line as the title. Earlier editions used separate underline rows. | Use the Pretty Text parser in the editor, outline, and rich export. Restrict earlier rules to import and conversion. Accept both keyboard and input-method events for Style and lookup sequences. | [Pretty Text](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytext.h), [legacy conversion](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formatcompanion.cpp), [editor](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripteditor.cpp), [formatted export](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formatprose.cpp), [editor tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-editor.cpp) |
| Writers read the same README on GitHub and in offline Help. The F1 keyboard reference also describes the controls. | When a command, dependency or build instruction changes, update the relevant reader instructions, shortcut reference and maintenance section. Exercise changed controls through their normal entry points and use the native appearance checks for visual changes. | [README](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/README.md), [Help](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/helpwindow.cpp), [shortcuts](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/preferences.cpp), [Qt resources](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/data/crumbwriter.qrc), [visual checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#visual-checks-for-controls-and-windows) |
| Published installers are versioned with matching source and notices. | Take the version from the application header. Check installer names against the README and release notes. Stage the final tracked files before regenerating the OpenBSD distfile checksum. Verify a release on its intended source revision. | [Version](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/buildinfo.h), [asset names](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/release/assets.py), [release checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/test-release-assets.py), [port distfile builder](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/openbsd/dist.py), [release workflow](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/release.yml) |

### Crumb Writer change history

GitHub published [Crumb Writer 4.1.3](https://github.com/AlfredoLlaquet/crumbwriter/releases/tag/v4.1.3) as an immutable release from [f7e2c49f](https://github.com/AlfredoLlaquet/crumbwriter/commit/f7e2c49fd9ce99e8cd0d932a78b80bf2cfde4846). The [release workflow](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47214884229) built and tested six installers, compared the uploaded assets with the local SHA-256 checksums, and verified GitHub’s signed release record. Linux ships one x86_64 Flatpak and a matching source archive. The [FreeBSD 15.1 upgrade run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47214869758) also exercised the previous development package. The public revision is 4.1.3_3. The [download table](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/README.md#download-crumb-writer) links directly to the verified assets.

| Published download | SHA-256 |
| --- | --- |
| [crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.1.3/crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg) | `fa97c18e6a81f57fc7e8802029f50aaee63fefce1372c294cc6386da72f941cb` |
| [CrumbWriter-4.1.3-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v4.1.3/CrumbWriter-4.1.3-Linux-x86_64.flatpak) | `b7e62736030f1657b2ae362a57de13afdae0c60faeb53ca576e893d2a95f841e` |

The 4.1.3 release candidate lists a single Linux x86_64 Flatpak and its matching sources. FreeBSD 15 uses revision 3 to upgrade the previously distributed revision 2. The release checkout contains the installation and verification instructions shown in offline Help. Direct asset links are added to the public guide after publication. The release also updates the OpenBSD port version and distfile checksum. [Install guide](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/README.md#download-crumb-writer) · [Release filenames](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/release/assets.py) · [Download tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/test-release-assets.py) · [OpenBSD port](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/openbsd/port/Makefile)

The first cross-platform release run exposed a crash on both Mac architectures when the About window closed. Its layout handler now leaves deferred deletion entirely to Qt. The theme and window tests open, size, close and destroy the dialog. The Flatpak build trusts the exact checkout directory mounted in its SDK container, and release checks may read the previous FreeBSD package for upgrade testing. A development commit marked `[flatpak]` runs the bundle build and its installation test. A commit marked `[release]` is exercised by the full release workflow on the matching release branch. [About window](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/aboutdialog.cpp) · [Appearance tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-appearance.cpp) · [Build checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/check.yml) · [Release workflow](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/release.yml)

Native release checks exercise Generic Enter and the separately inserted title-side blank lines on Wayland, measure the complete painted caret at the screen’s device-pixel ratio with blinking disabled, compare input-method rectangles in widget coordinates on Windows, and wait for the Saved notice before opening the table manuscript to verify the exact bytes. This lets Windows replace the destination without a concurrent test reader holding the file open. The FreeBSD 15.1 builder uses the signed 15.1 package snapshot for its Qt libraries and for a complete X11 KWin, Breeze and Plasma TaskManager installation. The separate clean installation VM uses its normal repositories to check the resulting package with current dependencies. [Wayland](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/check-wayland.py) · [Input method](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripteditor.cpp) · [Table saves](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-tablecommands.cpp)

On December 3, 2026, FreeBSD 15.1 development revision 4.1.3_2 separated the writing view’s table layout from the native character grid. Each cell shapes its own styled paragraphs at the writing font’s natural size. The row supplies the active highlight and one Visit history destination. Ordinary empty paragraphs keep their configured height while visited. Enter opens a full-height typing line, and composition temporarily expands an existing blank. See the [row layout](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/tableview.cpp), [writing view](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editortableview.cpp), [history](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/navigation.cpp), [blank-line checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-titlespacing.cpp), [table interaction checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-tableediting.cpp), and [history checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-navigation.cpp).

Blank lines and titles containing only their hidden prefix draw the caret to the measured line height even with a DejaVu-only font configuration. The revision 2 interaction checks revisit a regular blank, compose and cancel text there, leave an Enter-created line and return, and compare the actual caret heights. Table checks measure a glyph at three window widths, move through a row taller than the viewport, sample the highlight in its empty neighbor, use genuine mouse events to select a word spanning source lines, exercise text replacement by an input method, and restore a row visit after resizing. Run `tests/qt/test-titlespacing`, `tests/qt/test-tableediting`, and `tests/qt/test-navigation` alongside the full suite. The X11 appearance check captures the same table in both representations and both themes.

The [verified 4.1.3_2 FreeBSD package](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47175911066/artifacts/15762515347) was built from [d0c4748a](https://github.com/AlfredoLlaquet/crumbwriter/commit/d0c4748af0681732992ecdc3a9098fce572d3833). The [FreeBSD 15.1 run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47175911066) exercised the editor suite, both desktop themes and real keyboard input. A clean FreeBSD 15.1 system installed the package, tested the upgrade from 4.1.3_1 to 4.1.3_2, opened the installed application, and removed it. The amd64 package SHA-256 is `c785a40cb76299977ef8bbdc3444a8ebb766a7c0058559a79fd6f9637b32b260`.

The FreeBSD 15.1 revision 4.1.3_1 uses the same logical cell and emphasis rules for typing, deletion, search, spelling, and export. Distinct padding preserves significant spaces and explicit line breaks without changing grid width. Generic mode gives the current writing line its regular height, independently of the real separator left behind it. The caret, proposed list prefix, and title-spacing hint draw with the line’s actual font. The Writing tab groups the live-save interval directly below its switch. Regression checks use exact reopened and exported text, painted glyphs, actual cursor geometry, and desktop keyboard input. [Editor](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripteditor.cpp) · [Cell edits](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editortable.cpp) · [Search and spelling offsets](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/searchtext.cpp) · [Physical keyboard checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/check-krohnkite.py)

The [4.1.3_1 package](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47158813039/artifacts/15753881143) was built from [a2fb091a](https://github.com/AlfredoLlaquet/crumbwriter/commit/a2fb091a8ccef25720dc39737615006b1617106f). The [native FreeBSD 15.1 run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47158813039) exercised physical keyboard entry under KWin and Krohnkite. A second FreeBSD 15.1 installation verified installation, upgrading, opening the installed editor, and removal while preserving the sample manuscript, companions, and settings. The amd64 package SHA-256 is `7a846ac4818d89f23d9d96ef75d599929fd3bb1595dbfa5aa2f2f741d813e200`.

The CMake build on ELF now compiles the editor and its consumers with the same position-independent C++ code as the make build. Previously, a binary built against Qt 6.8 could copy Qt objects into the executable and crash during startup with a newer Qt library. The same CMake binaries pass all 32 suites with Qt 6.8.2 and Qt 6.11.3. A separate deterministic check rendered and reopened 20,000 grids with variable widths, Unicode, spaces, and hard breaks and compared every cell and the regenerated grid. [CMake configuration](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/CMakeLists.txt) · [Grid regression tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-prettytable.cpp)

On December 3, 2026, development advanced to 4.1.3. Spacing became a preference of the writer. Two people can open the same manuscript with different blank-line heights. Generic mode stores real blank lines and Crumb mode draws its paragraph gap after the last wrapped row. Title-side insertion, shared-line precedence and the red writing hint still follow the adjacent title. Old `.fmt` files play no part in opening, identifying, saving, copying or recovering a manuscript. The two mode tabs replace the file-specific controls. [Preferences](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/preferences.cpp) · [Editor layout](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripteditor.cpp) · [Native saves](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/documentstore.cpp)

Generic manuscripts gained editable text tables. The Table menu creates the padded Unicode grid immediately. The writing view edits cells through a mapping to those same source characters. Text editing, navigation, resizing, repair and interchange all share the grid model. [Table operations](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytable.cpp) · [Editor commands](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editortable.cpp) · [Table menu](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/tablecommands.cpp) · [Formatted export](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formattables.cpp)

The About window now sets its minimum from its text and controls. Adding a Character or Recurring term selects it at the top of the visible list while preserving typing focus. Selecting a title puts its first wrapped line at the beginning of the writing area. The symbol picker now includes Unicode 18.0 emoji, colored dots, signs, punctuation and Latin characters. The next public Linux release uses one x86_64 Flatpak based on KDE 6.11. The OpenBSD port continues to identify its published source archive. [Navigation](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/navigation.cpp) · [Term lists](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/synonympanel.cpp) · [About](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/aboutdialog.cpp) · [Catalog generator](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/data/update-symbols.py) · [Flatpak](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/flatpak/org.thecrumbs.CrumbWriter.json)

The 4.1.3 spacing, settings, editing, smart list, title and interchange checks passed on Qt 6.8.2 with both the offscreen and X11 platforms. Tests cover two simultaneously open manuscripts, ordinary and title Enter, list numbering across several blanks, native caret geometry during composition and font sizes in HTML, DOCX and ODT. The About, symbol and navigation work also passed dedicated X11 interface checks. [Settings tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-manuscriptoptions.cpp) · [Smart lists](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-smartlists.cpp) · [Office formats](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-interchange.cpp) · [Desktop audit](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/gui-audit-windows.cpp)

Native FreeBSD 15.1 testing exposed two assumptions. A narrow table wrapped its right border because DejaVu Serif’s hinted glyphs occupied more pixels than their requested stretch predicted. The editor now measures the stretched font and corrects any remaining excess advance. The KDE shortcut test now checks the real blank inserted by Generic Enter before testing that the wordless dictionary and title-style commands consume their second key. Both corrections were reproduced on X11 with Qt 6.11.3 and a DejaVu-only font profile. [Table layout](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/tableview.cpp) · [Layout regression](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-tableediting.cpp) · [Krohnkite keyboard checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/check-krohnkite.py)

The [verified 4.1.3 FreeBSD package](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47137286741/artifacts/15745141083) was built from [a35c798e](https://github.com/AlfredoLlaquet/crumbwriter/commit/a35c798e3a5bf30b09897a8be8ab787bd5781fb4). The [native FreeBSD 15.1 run](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/47137286741) compiled the editor, ran the test suite, checked the KDE light and dark views, and exercised keyboard input under Krohnkite. A separate clean FreeBSD 15.1 instance verified installation, upgrades from 4.0 and 4.1.2, and removal, including preservation of the sample manuscript, companions and preferences. The amd64 package SHA-256 is `aeb4e95b4556e27dfc24c65462b2eb6ae852a5e6443f981cf3ce25bb2d344c7c`. The targeted build produced one installation package.

On December 2, 2026, development advanced to 4.1.2. The normal writing view explains refused clipboard pastes in the manuscript notice. Name the symbol, say whether it marks bold text, italic text, a title or a divider, and direct the writer to View → Show pretty text. The four guillemets are absent from the bundled symbol data, including searches through older favorites and recent selections. [Paste handling](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editorinput.cpp) · [Catalog](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/data/symbols.tsv)

Ctrl+Shift+C and Ctrl+Shift+R reveal the corresponding term list, select the entry and center it vertically, including at the ends of the list. Preserve the active typing focus, manuscript selection and clipboard. A recognized alias selects its existing entry. The Characters and Recurring headings and search fields use the same bold, one-action-per-line presentation as the navigation headings. [Term lists](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/synonympanel.cpp) · [Shared hints](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/panelsearch.cpp) · [Writing command checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-writingcommands.cpp)

Paragraph spacing has its own Settings tab. Its two values are percentages of writing font height, initially 25 in Crumb mode and 0 in Generic mode. Scale the gap after the last wrapped row. Keep title spacing, source editing and manuscript bytes independent of the paragraph gap. Each spacing tab compares only its own General and Current manuscript values. Apply both tabs in one guarded companion write. Read older title-only files with the factory percentages so that changing General cannot alter their appearance on reopening. [Spacing values](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/writingspacing.h) · [Settings](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscriptoptions.cpp) · [Layout](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripteditor.cpp) · [Regression checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-titlespacing.cpp)

For the direct-add focus check, activate the test window and wait for the manuscript to receive keyboard focus before invoking either shortcut. An X11 server without a window manager can show a window with no active widget. In that state the added row was visible and selected, but there was no typing focus to preserve. The corrected shortcut test passed three times on X11 before repeating the FreeBSD run.

The FreeBSD 15.1 build of 4.1.2 passed the editor tests, the KDE typing check and all 1,022 contrast measurements. A clean FreeBSD 15.1 VM upgraded both 4.0_3 and 4.1.1 to 4.1.2, launched the installed editor and removed it. The test manuscript, its companion files and the editor preferences matched their original bytes after each upgrade and removal. The SHA-256 of `crumbwriter-4.1.2-FreeBSD-15-amd64.pkg` is `e5e807e461948840441dd83833d941a4ab1a55c1910b47ce5c441f0ba70b6738`. [Tested source](https://github.com/AlfredoLlaquet/crumbwriter/commit/cf7b3ca0f2a52fb1f47718496b11831e51512417) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46946087383) · [Test package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46946087383/artifacts/15642437643)

On December 2, 2026, development advanced to 4.1.1. The Visit history, Genres, and Titles heading and search hints show one action per line with bold shortcuts. The formatted Generic editor uses the same positional rule for red writing and for title-spacing heights. It paints “Leave this line blank for title spacing.” in light red on the active empty spacing line. Native composition displaces the hint while a word is being composed. Coloring and hint painting leave manuscript bytes, word counts, selection, undo, raw editing, and exports independent of these writing aids.

Hovering over any column in an Occurrences row opens the complete physical paragraph in a reading-width hint. Use the existing occurrence index to display all matching spans for that character, recurring term, or genre, including intersecting spans. Escape literal markup, preserve Unicode, and keep the compact cell excerpt and exact Go to destination independent of the hover text. Screen-sized bounds and a vertical scrollbar keep oversized paragraphs readable. The FreeBSD-only workflow also exercises an upgrade from the preceding available development package when its version lies below the current build and differs from the published upgrade source. [Navigation hints](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/navigation.cpp) · [Spacing colors](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editorcolors.h) · [Writing view](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editorviewport.cpp) · [Occurrences](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/synonymresults.cpp) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/check.yml)

The FreeBSD 15.1 appearance check also exposed an oversized Insert Symbol dialog when a fallback font reported an extreme glyph measurement. Keep the width of each catalog sample within four font heights and check that the picker fits the screen in each theme. The search for a prior development package skips rebuilds of the same version. [Picker](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/symbolpicker.cpp) · [Appearance check](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/gui-audit-windows.cpp)

The FreeBSD 15.1 native build of 4.1.1 passed the editor tests, the KDE typing test, and all 1,008 contrast checks across the light, dark, and desktop themes. Insert Symbol measured 660 × 500 in each theme. A clean VM upgraded both the published 4.0_3 package and the 4.1 development package to 4.1.1, launched 4.1.1, and removed it. The test manuscript, companion files, and preferences matched their original bytes after each upgrade and removal. The SHA-256 of `crumbwriter-4.1.1-FreeBSD-15-amd64.pkg` is `52f94fe3353a6f52d16861e6fd2bb88ab240a5091f4eaec51a2867a96e998818`. [Tested source](https://github.com/AlfredoLlaquet/crumbwriter/commit/df54277ca969bdd225269b0f88597b824801d937) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46928162921) · [Test package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46928162921/artifacts/15634385945)

On December 2, 2026, development advanced to 4.1. A title followed by exactly one blank above a new title shares that blank. Only an empty line suppresses insertion. An adjacent regular line’s configured height still applies when it contains words. The editor uses 25-character dividers, upgrades whole 40-character dividers, and excludes dividers from Visit History. Normal input rejects reserved markup through the keyboard, input methods, clipboard, replacement and Insert Symbol. The source view accepts literal characters. The per-manuscript guillemet switch was retired. Help, toolbar, menus and the format reference use “divider” throughout.

The toolbar places Open, Save, Crumb or Paragraph, Find, and Font together. Its checkable Divider button shares the insertion restriction for lines sized by neighboring titles. Settings omits the markup sample. Bookmarks can move a selected entry to the manuscript caret without changing its name or category. The list labels describe their keyboard commands. About displays the complete BSD first badge above the text and gives the license summary sufficient height.

For a FreeBSD 15 development test, include `[freebsd15]` in the head commit message on the working branch. The [build workflow](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/check.yml) builds one native amd64 package, runs the editor suite and native desktop checks on 15.1, and exercises upgrading the latest published package in a clean VM. Download **freebsd15-installer** from the completed run. Regular pushes, pull requests and release calls retain their full platform matrix. The [package installation test](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/unix/test-install.sh) recognizes either a real prior release or the synthetic fixture used by the full matrix.

The December 2 FreeBSD 15.1 build passed the native editor tests, the light and dark appearance checks, and the KDE desktop checks. In a separate clean VM, the installation test upgraded the published 4.0_3 package to 4.1, launched 4.1, and removed it. It compared the test manuscript, its companion files, and the saved preferences byte for byte after the upgrade and again after removal. The SHA-256 of the extracted `crumbwriter-4.1-FreeBSD-15-amd64.pkg` is `2e0fe0b0dead86e45a857e0a178b76bcc4fb8754378e87ea6c6e6ddffe8521b5`. [Tested source](https://github.com/AlfredoLlaquet/crumbwriter/commit/9e27771d646734b9eace9a675bae10e3d95ed82e) · [Native checks](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46906384341) · [Test package (ZIP)](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46906384341/artifacts/15620950114)

On December 2, 2026, GitHub published [Crumb Writer 4.0](https://github.com/AlfredoLlaquet/crumbwriter/releases/tag/v4.0) as an immutable release from [the tested commit](https://github.com/AlfredoLlaquet/crumbwriter/commit/1bfee9e23979371a59f385cdf40fc2306b4716a5). The [release workflow](https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/46852463060) verified the native installers and the release record. After publication, the README download table, commands, source instructions, and checksum links were updated to match the release assets. The OpenBSD port retains the checksum of the source archive attached to the tag.

On December 2, 2026, the 4.0 release candidate corrected forward Delete (Supr) in the literal Pretty Text view. A Delete key event carrying U+007F must run the same editor command as one with an empty text payload. The editor regression covers ordinary text, a literal formatting marker, paragraph breaks, a selection, undo, redo, and end of file.

The release workflow can build a commit on the working branch, verify the installers, and publish before main advances. FreeBSD 15 uses package revision 4.0_3 so installations of 4.0_2 can upgrade. The OpenBSD port now targets 4.0 and installs the format reference, current maintenance guide, and Unicode notice. The repository documentation directive adds the standard README footer. Alfredo’s working rules now call for one agent unless he directs otherwise.

Native release testing exposed a Windows header problem and integration scenarios that still assumed the version 3 editor. Declare the C parser’s linkage inside `src/crumb.h` after including GLib. The Windows GLib headers also declare C++ templates. Keep the Wayland and KDE keyboard checks aligned with the actual saved UTF-8 bytes, including terminal newlines and space runs being edited. The Wayland test sets its own one-second save interval and exercises the physical Delete key. The desktop appearance audit uses all six Pretty Text heading styles, the current bookmark shortcut, and pending edits in a disposable legacy manuscript for the four reload confirmations. In standalone navigation tests, activate the owner after a native popup closes and check which widget actually receives focus. Compare raw line metrics against Qt’s native plain editor on the same platform. Fonts may use a fallback face for the U+2501 heading marker. Read embedded Help documents in text mode so headings and links behave identically in CRLF and LF checkouts. The format viewer preserves every line of the logical document.

On December 2, 2026, the FreeBSD 15 development package advanced to revision 4.0_2. The formatted editor began sizing empty titles immediately and treating the lines beside them consistently whether empty or populated. Settings gained a final Title spacing tab and the Names tab became Terms. The toolbar gained the I checkbox, selected rules gained a four-pixel highlight on each side, and both term lists gained direct right-click actions and direct-add shortcuts. The README and its offline Help now put installation and everyday use first and collect the technical material in a final Nerd Section. The rules at the time permitted multiple agents and required visible feedback for automatic work. The [version 4 decision table](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#version-4-development-guide) identifies the implementation and regression coverage.

On November 30, 2026, version 4 introduced Pretty Text, file-specific title spacing, direct source editing, automatic list recalculation, legacy translation and revised writing tools. See the [version 4 decision record](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#version-4-development-guide) and [release notes](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/release/changes/4.0.md).

The dates are commit dates. The linked revisions locate each milestone in Git history.

| Date | Revision | Change |
| --- | --- | --- |
| 2026-11-20 | [Initial editor](https://github.com/AlfredoLlaquet/crumbwriter/commit/3b6e0df0e7b8a6f76d33240dcca8d8bf7be46daa) | Established the FreeBSD GTK writing window and the C parser for numbered, single-line crumbs. |
| 2026-11-20 | [1.1–1.4](https://github.com/AlfredoLlaquet/crumbwriter/commit/ecdf4105529262384a7f95989cae08ecc726f603) | Added cursor-based search, crumb and file navigation, resize and focus fixes, the current-crumb band and automatic manuscript spacing. |
| 2026-11-21 | [2.0](https://github.com/AlfredoLlaquet/crumbwriter/commit/b4294768a7f80d280537f0219f3710e5151e73f5) | Moved the writing window to Qt 6 and added single-instance activation, keyboard navigation, bookmarks and background saves. |
| 2026-11-21 | [2.1–2.2](https://github.com/AlfredoLlaquet/crumbwriter/commit/07707525cdb15d5a0b4258f46c2e8abbdf445199) | Added spelling, alias lists, daily counts and writing shortcuts, followed by live vi-style selection and grouped undo. |
| 2026-11-22 | [2.3](https://github.com/AlfredoLlaquet/crumbwriter/commit/79daafa1bbb380b143abe87a809728c056a40f8e) | Added Generic-mode paragraph manuscripts, a title outline and keyboard navigation between writing panels. |
| 2026-11-22 | [2.4](https://github.com/AlfredoLlaquet/crumbwriter/commit/c4382d9196bf2cd49cb53e306fb18b4256b3e811) | Added Windows and macOS builds, native installers, dependency source collection and signed release records. |
| 2026-11-22 | [2.5–2.5.1](https://github.com/AlfredoLlaquet/crumbwriter/commit/ec92c550babbb52d34b7c4872b3fecc4c1b91d48) | Added the symbol picker, interactive alias tools and saved layouts, then refined native themes, file dialogs and icon visibility. |
| 2026-11-24 | [2.6](https://github.com/AlfredoLlaquet/crumbwriter/commit/b2f66bf7fad86600d74f2cd12f5dd4bd0adf1026) | Added marked prose headings, writing references and native Unix packages. Preserved writing position, bookmarks and daily count through normalized saves. |
| 2026-11-25 | [3.0](https://github.com/AlfredoLlaquet/crumbwriter/commit/b7f132846d4945316f5bb4f9c4f714ee53ccf1c2) | Added document tabs, four heading levels, list continuation, guillemet italics, startup-backup comparison and versioned packages including FreeBSD 14. |
| 2026-11-27 | [3.1](https://github.com/AlfredoLlaquet/crumbwriter/commit/27e44e0c7b24dc1fc2d5408bb7cfa0ad8e5ce5cf) | Added the menu bar, import/export, session restoration, offline Help and licenses, and the native OpenBSD 8.0 package. |
| 2026-11-27 | [3.2](https://github.com/AlfredoLlaquet/crumbwriter/commit/fa00a5fab9ef48efbc191d9d213ff4f901755eec) | Folded confirmed heading markers out of the writing area, supported choosing which alias to insert, and restored editor focus after native popups. |
| 2026-11-28 | [3.3](https://github.com/AlfredoLlaquet/crumbwriter/commit/35601440090a6f804d2ea12e1f353284179ac13a) | Made the first-line Main Title explicit and accepted both key events and input-method commits for the Style and Merriam-Webster shortcuts. |
| 2026-11-30 | Documentation migration on the working branch | Created the branch from 3.3, integrated the technical manual from `CrumbWriter.txt` here, expanded the file map, and replaced the former root instructions with the required pointer. Updated the reader guide, installation rules, package checks and OpenBSD distfile metadata for the new manual. |
| 2026-11-30 | [Crumb Writer 4.0 and Pretty Text](https://github.com/AlfredoLlaquet/crumbwriter/commit/729a73fcdc50a3bcd5fb2106f81344460cb51e40) | Built the FreeBSD 15 amd64 test package from this commit. Native tests covered a clean install on 15.0, an upgrade from 4.0 on 15.1, and the installed editing shortcuts on both systems. The subsequent Makefile fix links the standalone bookmark test against the same conversion code the application uses. |

The migration check compared the rendered guide with all 36 original headings and all 26 command, data and reference blocks outside the former abbreviated file map. The expanded map accounted for each of the 239 tracked files. Both required texts were checked verbatim.

### Version 4 development guide

Crumb Writer 4 is the inaugural Pretty Text edition. The [README](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/README.md) describes the current controls. The [technical specification](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/docs/Pretty-Text-Format.txt) defines the UTF-8 source format. The version 3.3 guide and its operational examples below document the earlier edition and explain the files that the migration must read.

Development is version `4.1.3`. The published 4.0 FreeBSD 15 package uses `4.0_3` so it upgrades all development builds through `4.0_2`. FreeBSD 14 uses `4.0`.

The previous FreeBSD revision `4.0_1` had SHA-256 `ec79b27e3dab41553a61fbd438d4b1f82626be7c9e3a6cc9447e220f8df0e973`. FreeBSD 15.0 ran it with Qt 6.9.3 and 15.1 ran the same bytes with Qt 6.11.2. That upgrade preserved an existing manuscript and its companion files byte for byte. When changing bookmark conversion, run the standalone `make tests/qt/test-bookmarks` target as well as the CMake tests. Its link list must include the format companion, the Pretty Text parser and the C manuscript parser.

| Decision | Consequence for implementation and verification |
| --- | --- |
| The manuscript must be readable in a word-wrapped plain text editor. | Keep each heading on its own single line with its exact prefix. Support any number of Main Titles at any position, all five numbered levels, nested emphasis, and whole-line dividers. Use the same parser in the writing view, navigation, search and rich export. |
| Writers may edit the literal source. | Show pretty text uses one monospaced font, native wrapping and literal selection, clipboard and search. A raw edit preserves tabs, spaces, punctuation and blank lines. A view change must preserve undo history. |
| Spacing belongs to the writer. | Store the settings once per account in application preferences. Three Generic blank-line font heights default to 60% of the regular writing font. Crumb mode has one visual paragraph gap at 25% of regular text height. In Generic mode the default Enter inserts two actual breaks, including when splitting a title. The option can be disabled. |
| A title is a real paragraph as soon as its style is chosen. | Save the complete prefix and separator even with zero words. The delimiter distinguishes an empty Title 1 from a literal lone em dash. A Regular Text → title change inserts a real paragraph on each enabled side in the same edit. Reuse an empty preceding paragraph only when it immediately follows another title. Changing title levels or reverting to Regular Text preserves existing lines. Review [source recognition](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytext.h), [editor layout and caret](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripteditor.cpp), [keyboard input](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editorinput.cpp), and the [format reference](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/docs/Pretty-Text-Format.txt). |
| Title-side spacing follows adjacency and each side’s enable flag. | On a shared regular line use the lower title’s enabled before height, then the upper title’s enabled after height. Apply the corresponding size and red writing color when the line contains words. Paint the red hint only on an active empty title-side line outside composition and literal editing. Keep tables at their own metrics. With automatic blank lines off, Enter at the end of a title can move into its existing after line. Give the same percentages to the DOCX paragraph mark, ODT paragraph style and HTML paragraph in both views. [Title spacing](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-titlespacing.cpp) · [Title workflows](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-titleworkflow.cpp) · [Interchange](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-interchange.cpp) |
| Writers can reach formatting and term operations at their normal points of use. | Keep Writing, Terms, Generic mode and Crumb mode in this order. Writing arranges its checkboxes in two columns. Smart lists and Number titles in smart lists share the Generic page. Apply and OK save the mode settings across open documents. Ctrl+Shift+C/R selects the inserted term or existing alias and scrolls it into view at the top while keeping typing focus. Title jumps align the first wrapped line at the top. [Settings](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/preferences.cpp) · [Term panels](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/synonympanel.cpp) · [Navigation](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/navigation.cpp) |
| Automatic operations need feedback while they run, even when they finish quickly. | Show the filename in the existing status footer for open, import and export. Report the tab number and total during session restoration and the scope on explicit list recalculation. Restore the prior status afterward. Review [main window](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/mainwindow.cpp), [tabs](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscripttabs.cpp), [session restoration](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/workspacestate.cpp), and [commands](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/windowcommands.cpp). |
| GitHub readers and Help readers should find the same material offline. | Preserve README heading anchors, including nested technical topics. Run the independent [documentation structure and release-download checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/test-release-assets.py) and [Qt Help navigation checks](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-release31.cpp). |
| The writer can explicitly open a manuscript from an earlier edition. | Normal Open reads Pretty Text. File → Open As handles explicit legacy translation, converting headings and emphasis in memory and mapping bookmark positions. An ordinary save publishes a recoverable conversion. Save As preserves the original and carries its authored companion data. |
| Numbering and punctuation are editing aids. | Suggestions stay outside the source until accepted. Preserve explicit restarts and inherited numbering while skipping any number of intervening blank lines. Group the original edit and any renumbering in one undo step. Inside a table use the logical paragraphs in the active column, including the other lines of the current cell. |
| Typing remains responsive while saving. | Begin the timer on the first unsaved edit and capture consistent revisions for the background worker. Defaults are 300 seconds and deletion copying off. Verify key-to-paint latency on a manuscript of at least 25,000 paragraphs. |
| A public FreeBSD package must upgrade the development packages already installed. | Set release revisions in [assets.py](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/release/assets.py). The [native builder](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/unix/build.py) records the same revision in the filename and the package manifest. The [install test](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/unix/test-install.sh) installs an earlier package, upgrades it, checks the installed version and personal files, and removes the editor. For FreeBSD 15, the public 4.1.3 package upgrades 4.1.3_2 to 4.1.3_3. |
| An OpenBSD port identifies a specific published distfile. | Keep DISTNAME, SITES, distinfo, and PLIST together for that source archive. Generate the checksum from the release checkout and preserve it when changing the README after publication. The port installs BETTER_AGENTS.md, Pretty-Text-Format.txt, and unicode-LICENSE.txt. |

#### Pretty Text tables

The **Table** menu is available in Generic mode. Insert Table asks for row and column counts, border style and total width in character positions, initially 120. Fine, thick and double use matching strokes throughout. Mixed uses a thick outside frame with fine internal rules. Reserve one space on each side of the writable text. For C columns, the total width equals the sum of their text widths plus 3C + 1. A one-character column therefore has three positions inside the rails. Divide the initial available width evenly, distributing leftover positions deterministically. Each row grows to its tallest wrapped cell. Measure grapheme clusters in display positions so combining marks and wide emoji keep the rails aligned. [Grid model and parser](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytable.cpp) · [Format reference](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/docs/Pretty-Text-Format.txt)

Add or Delete Row and Add or Delete Column operate on the active cell. Change Table Width adjusts the columns to fit. Change Column Width takes a text width and distributes the remaining room among the other columns. A one-column table adjusts its total width to fit that column. If a column or wide character cannot fit, report the reason and preserve the source. Delete Table removes the grid. Change Table to Normal Text keeps each row’s contents in reading order. Both operations support Undo. Recover a damaged grid when the parser can account for the original cells and their contents. An ambiguous set of lines remains ordinary source text. [Table menu](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/tablecommands.cpp) · [Parser tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-prettytable.cpp) · [Menu tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-tablecommands.cpp)

In the writing view, Tab and Shift+Tab traverse cells in reading order. Arrows move through the text and continue into the adjoining cell at its boundary. Enter creates paragraphs inside a cell. Title styles and dividers are unavailable there. Smart lists read the active column independently of its neighbors. Each cell shapes its visible text, emphasis and intentional paragraph breaks using the selected writing font and device. Derive screen wraps, row height, keyboard and mouse positions, input-method rectangles, and selection paint from this screen layout. Use the character-grid mapping solely to translate logical cell offsets for storage and commands. Paint the active row from border to border, including empty cells. Keep a visit’s logical row, last cell and offset when rewrapping. Preview real cell words in reading order. An empty visited row has an explicit label. The width commands edit the manuscript’s character grid. Pretty Text view gives direct access to every border, space and line break. [Editing and movement](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/editortable.cpp) · [Border painting](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/tableview.cpp) · [Editor tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-tableediting.cpp)

Export native tables in Word, OpenDocument and HTML, draw the cells on PDF pages and place the grid in a fenced block for Markdown. Plain and fixed-width text exports preserve the literal grid, including padding. Recognize tables before fixed-column detection or prose reflow. [Document conversion](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/documentformats.cpp) · [Formatted tables](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formattables.cpp) · [Office tables](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/officetables.cpp) · [Export tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-tableexports.cpp)

#### Reproducing the version 4 checks

Run `make check` with a Qt display and the supported English dictionaries installed. The dedicated `tests/qt/test-prettytext` executable uses actual editor keystrokes, temporary manuscript and companion files, and offline format conversions. It exercises all six title styles, both emphasis nesting orders, stacked rules, automatic list restarts and inherited numbering, literal source saves, bookmark relocation, interrupted conversion and DOCX, ODT and HTML round trips. Run from the repository root so the test can compare the embedded format reference to the distributed file.

For title changes, exercise a fresh tab, existing prose, top and bottom of the file, all six heading styles, and long wrapped text. Cross all four before/after insertion choices with empty and populated titles. Verify the 48 style cases and 40 neighboring-title cases. Check both choices for automatic blank lines. Read the actual saved UTF-8 bytes after editing, undo, redo, switching views, and reopening. Test one shared line with just the upper side enabled, just the lower side enabled, both enabled, and neither. Repeat with text in that line. Independently check term actions from both lists, with focus elsewhere, hidden panels, and synonyms. Check both formatting checkboxes together and apart, selected rules, and the offline Help links through the normal controls.

The [source parser](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytext.cpp) reads one paragraph at a time and maps visible characters to offsets in the original Qt string. Formatted search, clipboard, and emphasis commands need those mappings. A divider occupies a physical paragraph. The writing view can paint one stroke for it while the raw view selects any of its 25 characters. Keep ordinary cursor movement, raw IME commits, and the two-step formatting shortcuts covered by editor tests.

The [list engine](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/genericlist.cpp) records membership before a structural edit, when the difference between a restart and an impending gap is still known. Follow a list across blank lines until ordinary text or another list changes the scope. Settings are applied by the [preferences dialog](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/preferences.cpp) to every open [manuscript session](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/manuscriptsession.cpp). Check inactive tabs, closing and reopening Settings and starting a second instance with the same preference store. [Settings regression](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-manuscriptoptions.cpp)

The [manuscript model](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/crumbmodel.cpp) captures a revision-stable list of one shared Qt string per physical paragraph. The [native worker](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/documentstore.cpp) joins and validates the snapshot, encodes UTF-8 and writes it while the writer continues typing. For Save As and explicit legacy conversion, the [companion transaction](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formatcompanion.cpp) records old and new manuscript fingerprints and the authored sidecar changes in `.companions-pending`. An interrupted write resumes under the same `.companions-write.lock`. Check for conflicts before updating bookmarks, names or dictionary data, and retain the original files after a failed conversion or copy.

The [offline Help browser](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/helpwindow.cpp) builds its topics from the bundled README. Its home and table of contents open the exact format reference directly inside the program. Find and Copy in the format viewer operate on the literal source characters. Test it with `test-release31` and compare the bytes in the Qt resource and in the installed document. For the FreeBSD package, check the project, MyThes, BSD first, and Unicode notices under `/usr/local/share/doc/crumbwriter` and verify the word data supplied by its package dependencies.

For typing latency, run `tests/qt/test-resize --typing` with the Makefile build, or `./test-resize --typing` from the CMake build directory. The test measures from scheduled key delivery to completion of Qt painting, including late delivery. It reports input handling, time waiting for paint, painting, snapshot capture, and individual pauses above 100 ms.

On November 30, 2026, the reference run used Qt 6.8.2 with its offscreen platform on Debian 13 x86-64, kernel 6.18.57, in a 900 × 620 writing window. Each of 25,000 paragraphs contained 653 UTF-8 bytes. Each table cell gives the 95th-percentile delay in milliseconds from 300 letters and spaces typed at that position. The second run introduced a 350 ms delay in the storage worker whenever it wrote the manuscript.

| Live save interval | Regular I/O, middle | Regular I/O, end | Delayed I/O, middle | Delayed I/O, end |
| --- | ---: | ---: | ---: | ---: |
| Off | 4.75 | 8.71 | 8.56 | 5.64 |
| 1 second | 4.42 | 5.44 | 5.22 | 6.82 |
| 300 seconds | 6.70 | 4.89 | 8.84 | 5.66 |

All 3,600 keys arrived with their expected caret positions. The largest end-of-paragraph disadvantage was 3.96 ms. Twelve writes received the injected delay, with 286 keys delivered while those writes were active. The 300-second setting did not expire during the samples. Four individual pauses exceeded 100 ms, all while no save was active. In the regular run these were 114.18 ms at the end with saving off and 107.81 ms in the middle at 300 seconds. In the delayed-I/O run they were 129.54 ms and 107.08 ms, both in the middle at 300 seconds.

#### Source files introduced in version 4

| File | Purpose |
| --- | --- |
| [docs/Pretty-Text-Format.txt](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/docs/Pretty-Text-Format.txt) | The normative format and editor recommendations, distributed verbatim in offline Help and installed documentation. |
| [src/qt/prettytext.h](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytext.h) and [prettytext.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/prettytext.cpp) | Heading and divider recognition, emphasis parsing, visible characters and mappings back to the source. |
| [src/qt/writingspacing.h](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/writingspacing.h) | Defines the application-wide Generic title and ordinary blank percentages, automatic blank-line setting, and Crumb paragraph gap. |
| [src/qt/formatcompanion.h](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formatcompanion.h) and [formatcompanion.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/formatcompanion.cpp) | Converts earlier formats on explicit request, maps bookmarks and recovers interrupted manuscript and companion transactions. |
| [src/qt/textimport.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/textimport.cpp) | Encoding and fixed-width detection, logical paragraphs, and underlined headings for text import. |
| [tests/qt/test-prettytext.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-prettytext.cpp) | Editor, persistence, migration, import, export and format-reference regression cases for version 4. |
| [tests/qt/test-prettyediting.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-prettyediting.cpp) | Exercises formatted and literal editing, including forward Delete with both keyboard event payloads, paragraph joins, selection, undo, emphasis, dividers, and hidden characters. |
| [tests/qt/test-smartlists.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-smartlists.cpp) | Exercises the editor’s body lists and numbered headings through edits that split, join, restart, or move items. |
| [tests/qt/test-titlespacing.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-titlespacing.cpp) | Checks physical title blanks, red hints, percentage-based font metrics and Crumb paragraph gaps, plus safe explicit conversion and Save As. |
| [tests/qt/test-titleworkflow.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-titleworkflow.cpp) | Drives formatting from the window and editor, including title creation, visible line and caret sizes, adjacent titles, and persistence across edits. |
| [tests/qt/test-interchange.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-interchange.cpp) | Checks encoding detection, fixed-column reflow, structure recognition, and fidelity of imported and exported text. |
| [tests/qt/test-writingcommands.cpp](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-writingcommands.cpp) | Exercises window actions, raw formatting controls, searching and replacing visible text, character and dictionary additions, and per-manuscript genre order. |
| [packaging/release/changes/4.0.md](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/release/changes/4.0.md) | Version-specific notes, FreeBSD upgrade instructions, and the public package revision. |

### Version 3.3 implementation guide

#### Menus, writing tools and editing

windowcommands.cpp builds File, Edit, View, Format, Navigate, Tools, Window
and Help, retaining the writing toolbar. formattingtoolbar.cpp synchronizes
Font, size and Style with the active document. Separate layout groups keep six
logical pixels between each label and control and extra space before Style. In Generic mode the first
line offers Main Title or Regular Text. Subsequent lines offer Regular Text
or Title 1 through Title 4. Use Ctrl+Shift+K followed by M, 0 or 1–4. Both
M and 1 apply Main Title on line one. ManuscriptOptions writes or removes
the heading marker as one undoable edit. The manuscript text carries the style.
manuscriptcommands.cpp handles both Style and Merriam-Webster choices for
the active session. It accepts a Qt keypress or an input-method commit before
the manuscript processes text. Preedit and modifier releases leave the choice
pending. Escape, switching tabs or leaving the editor cancels it. Background
saves and status updates preserve the prompt.
In normal view heading-marker rows and on-screen heading underlines are
hidden. manuscripteditor.cpp folds each confirmed marker as a zero-height
QTextBlock with no cursor stop. manuscripttext.cpp maps visible text offsets
to manuscript offsets for search, clipboard and edits across paragraph breaks.
The underlying text keeps every marker for saving, undo and markup view.
Ctrl+Shift+F9 reveals the markers. editorviewport.cpp measures the shaped
title and scales the repeated marker glyphs to its displayed width.

Generic mode initially hides Characters. View > Characters remembers a choice
in each mode. Recurring is independent. Right-clicking a list entry selects
the clicked row and opens its applicable commands. Ctrl+. uses SpellCheck's
word-at-caret lookup and offers Hunspell suggestions for that occurrence.
F8 retains the normal spelling review. The dictionary actually loaded is en_US.
editorinput.cpp preserves a run of inter-word spaces during an edit and
normalizes it when the caret leaves. Ctrl+Left/Right stop on both sides of an
em dash connecting words. genericlist.cpp records a generated prefix so an
explicitly typed or pasted marker can replace the proposal once.

#### Documents and sessions

File > New File, Window > New Tab and Ctrl+T focus a blank untitled tab in
the current window. The + button and a double-click on unused tab space
run the same command. Opening a tab restores keyboard focus after a menu
closes. workspacestate.cpp records tab order, active tab, named file
or private recovery path, selection and scroll in the local settings.
application.cpp restores windows on cold start; documents supplied on the
command line still activate their own tabs. A missing file produces a notice.
Closing through File > Quit preserves windows together. Keeping an untitled
draft waits for its latest text and companions. Explicitly discarding it
removes its recovery record.

File > Import makes a new editable untitled manuscript. fileconversion.cpp
owns the dialogs and encoding preview. documentformats.cpp handles strict
GLib character conversion, fixed-width text, PDF and Qt document formats.
officeformats.cpp reads Office XML directly from ZIP entries, writes Word
paragraph styles and emits ODT with conventional ZIP headers so desktop
readers can recognize its media type and open its contents.
rtfimport.cpp reads RTF and pdfimport-macos.mm uses system PDFKit. BSD and
Linux run pdftotext. Windows launches its separate Poppler C++ helper in the
application directory so that Poppler can find its maps by relative paths,
including when the installation directory contains non-ASCII characters. Scans need OCR. PDF export lays out the manuscript on printable pages without
adding running page numbers to the writer's text. formatprose.cpp
translates the editor's heading levels, body type and italics into formatted
copies. File > Export supports DOCX, ODT, PDF, HTML and plain text in a chosen
encoding. The 80-column option wraps text and doubles a single space after a
period. Export uses a temporary file and commits only on success.

#### Help, licenses and packaging

Help > Crumb Writer Help reads the embedded README by topic. Help > Licenses
includes the project license, component credits, Unicode and artwork notices
and the original notices installed alongside bundled tools and data. NOTICE.md
identifies the distinct terms for Hunspell, SCOWL, MyThes, WordNet, Qt, GLib,
libarchive and Poppler. The external PDF reader takes a file handle opened by Qt,
so Unicode manuscript paths reach the converter on all supported Windows systems. Windows staging checks ownership of each bundled
binary and collects its notices and matching source. macOS collects the
deployed Qt frameworks and Homebrew dylibs, including the exact libarchive
keg used for Office document conversion. The universal app merges each dylib
under its ABI install name so that each CPU can use its own patch release. The native build uses its read-only GitHub token for formula-history requests.
For locally cached Homebrew bottles,
match the installed recipe to its published revision before archiving tap
patches. Windows also includes the original Inno Setup license. The release publishes matching
sources, recipes and checksums. Consult the original Crumb Writer release for its license and notices.

The OpenBSD 8.0 amd64 release uses the native ports tree. The port lives in
packaging/openbsd/port. Its source distfile includes the tracked project
sources and pinned US English word data with original notices. Before a
release, stage the final files in Git and run this command at the repository
root to update the ports checksum:

```text
python3 packaging/openbsd/dist.py --update-distinfo /tmp/crumbwriter-dist
```

For a development checkout, use its locally generated archive together with its port and distinfo.
The published 3.3 source archive and checksum belong to the tagged revision.

The OpenBSD job verifies the 8.0 ports archive with signify, builds the
native package with make package after installing its signed build and runtime
dependencies from the matching 8.0 release package repository. The installed
editor is exercised in a fresh 8.0 VM with the usual signed stable updates. See README for installation and compilation commands.

### Source map and maintenance notes

For manuscript syntax and examples see “Writing novels and other prose in
Generic mode” below and README.md. The searchable F1 guide lists commands
by task. File formats, dependencies, publication and desktop checks follow
the writing reference. [AGENTS.md](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/AGENTS.md) points to this document for every repository change.

README.md opens with the writing experience. Generic mode comes first, with
examples of headings, italics, lists, word lookup, and tracking names across
a document. The companion-file table uses Harbor.txt to show what to copy
when moving to another computer. “Write your own crumbs” introduces the form
to new writers. Alfredo’s collection and its Crumb Reader at TheCrumbs.org
show how a plain text file can become a published work.

In the reader guide, use “document” for an open work, “plain text file” for
what is saved, “writing area” for the editor, and “cursor” for the typing
position. Use literary terms where they fit the example and keep names such
as Manuscript Dictionary and Manuscript Statistics
when directing readers to those windows. The README’s “Plain text file
format” section covers the shared encoding, file lines, and mode detection.
When editing the guide, check its heading links, examples, and companion
filenames. tests/test-release-assets.py checks the versioned download links.

* MainWindow and manuscripttabs.cpp manage windows, tab order, path reuse,
  close confirmation and reopening. ManuscriptSession owns one editor, its
  store and its search, navigation, spelling, bookmark and companion tools.
  The window shows the active session’s controls. Duplicate detection covers
  the named document and its live private recovery draft. ManuscriptPath
  compares the filesystem identity of existing targets, including aliases,
  and normalized destinations for prospective saves. Unrelated missing files
  each take their own error path. Resetting the layout
  restores the default sort for every open tab’s Titles or Genres panel.
  Move Tab to New Window
  moves the live session. It preserves undo and outstanding background work.
  Shared panel typography follows the application font independently of the
  manuscript font. Closing a file picker returns the keyboard to its editor.
  Ctrl+T opens a blank tab, Ctrl+O opens a file, Ctrl+Tab and Ctrl+Shift+Tab
  cycle in display order, Ctrl+F4 closes and Ctrl+Shift+T reopens. Ctrl+N
  appends text, Ctrl+W erases a word and Alt+W closes a window.

* manuscriptoptions.cpp shares TextCompanion’s lock, baseline check and
  atomic write. A manuscript named Harbor.txt can use Harbor.txt.config,
  a UTF-8 key=value file. The retired literal-guillemets key is consulted only when translating pre-4.0 emphasis.
  The legacy disable-general-title setting has no effect. Blank lines, comments
  and unknown keys are preserved on ordinary edits. Opening defaults creates
  no file. Save As and draft handling keep options beside the relevant text.
  In a Pretty Text manuscript, guillemets always follow the format specification.

* genericparagraph.h and CrumbModel own marker recognition, heading levels,
  provisional rows, counts and the outline. TitleOutline presents hierarchy
  or alphabetical results. The legacy guillemetmarkup.h pairs marks within one physical
  paragraph. guillemetediting.cpp implements Ctrl+K and exact wrap/unwrap.
  ManuscriptEditor reveals the literal signs at the caret, preserves the raw
  UTF-8 text in selections and saves, and keeps presentation out of undo.

* genericlist.cpp recognizes editable prefixes when starting a new paragraph.
  It preserves delimiters and case, advances decimal components separately,
  and distinguishes Roman sequences from alphabetic ones using neighboring
  items. Explicit Continue List (Ctrl+Shift+Enter) resolves an ambiguous
  first item. An empty generated prefix can be removed with Backspace or
  ended with Enter. Pasting and loading existing text preserve its numbering.
  wordselection.cpp supplies shared boundaries for mouse and keyboard word
  selection. In “notwithstanding—not” the em dash has its own selection.

* CrumbTitleLabel reserves two wrapped rows in the current-crumb panel.
  Enter on the focused label opens its full text. Navigation records new
  writing as it is created and updates the displayed title as typing proceeds.
  Generic mode puts its daily number immediately under the label. Crumb mode
  leaves room after the daily count. SynonymWriting blends the preview at
  30% normal foreground over the actual paragraph background. Genre names
  participate in spelling exemptions as complete phrases in Crumb mode.

* backupcomparison.cpp opens a read-only comparison of the active editor
  with its DocumentStore startup backup. Unique matching paragraphs anchor
  large passages. Short spans use an exact longest-common-subsequence match.
  A very large repetitive rewrite can appear as one changed passage. The
  before/after views read complete paragraphs. F3, Shift+F3, and F5 navigate
  and refresh. The comparison never writes to either manuscript or backup.
  Its two labeled columns participate in the shared layout manager. Settings
  travel with private recovery drafts, including checkpoints of failed named
  saves. Successful promotion or deliberate discard cleans up the private copy.
  The package smoke check decodes the actual bundled badge and reads its CC0
  dedication. Native packages also ship a separate human-readable notice.

* The BSD first artwork comes from github.com/AlfredoLlaquet/bsd-first.
  README.md uses the official SVG. The About dialog embeds an offline PNG
  derived from the official image against a light background. Its button
  supports Alt+B. The badge’s CC0 dedication is in data/bsd-first-LICENSE.
  packaging/release/assets.py names the eight versioned installers, including OpenBSD. Changing
  a version requires updating the literal versioned links in README.md.
  tests/test-release-assets.py verifies those links, release-note filenames
  and checksums, including corresponding sources that span several files.
  A version-specific changelog in packaging/release/changes supplies the
  reader-facing release summary. The Krohnkite check opens a second window
  explicitly before measuring tiles; opening additional files exercises
  tabs in the same native window. The Windows and macOS install tests
  check OS window identity and frame through subsequent file-open events.
  The conflict-dialog audit discards its disposable changes explicitly before
  restoring the original file, exercising the same pending-save prompt as a writer.

For a change to a control or window, exercise its real keyboard and mouse
entry points, inspect a light and a dark capture on the affected native
platforms, correct defects and repeat the focused views. Shared controls
also require cross-platform checks. Version 3.0 introduced the tab strip, active
panel switching, the full crumb title, Manuscript Settings, the backup
comparison, About artwork and new markup views to this review. Exercise
resize and scrolling on a 25,092-crumb file, reload older hyphen manuscripts
and run the settings/backup tests before publishing.

### Build, update and launch

Crumb Writer is a C++17 and Qt 6 desktop editor for FreeBSD 15.x and 14.x,
OpenBSD 8.0, Linux, Windows and macOS. Qt uses the available graphical platform. A single source tree handles
the manuscript, keyboard, search, spelling and windows on these systems.
Qt Widgets provides the writing interface. Qt Network handles local activation.
The C parser and disk modules use GLib/GIO. GLib also provides the PCRE
search interface. FreeBSD's base C and C++ compilers and make build the
program. The qt6-base package supplies Qt Widgets, Qt Network and the rcc
tool that embeds the application icon. The Makefile locates them through
pkg-config, supplied by pkgconf.

#### Installing the FreeBSD and Linux release packages

Install the FreeBSD 15.1 amd64 release package as root with `pkg install ./crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg`. This upgrades the revision 2 development package. [Reader installation guide](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/README.md) · [FreeBSD package lifecycle](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/unix/test-install.sh)

Linux releases use one x86_64 Flatpak. Install the downloaded bundle with `flatpak install --user ./CrumbWriter-4.1.3-Linux-x86_64.flatpak` and launch it with `flatpak run org.thecrumbs.CrumbWriter`. This model replaces separate Ubuntu and Debian downloads. Preserve version-specific filenames and checksums for releases already published. [Release filenames](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/release/assets.py) · [Flatpak recipe](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/flatpak/org.thecrumbs.CrumbWriter.json)

#### First installation on Windows and macOS

The README has a direct download link for each platform. The current
release, source, checksums and version-specific license are available at
https://github.com/AlfredoLlaquet/crumbwriter/releases/latest

Windows 10 version 1903 or later and Windows 11 use
CrumbWriter-3.3-Windows-x64-Setup.exe on x64 computers. Run Setup as the
desktop account. View License opens the notice during installation.
Start Crumb Writer from the Start menu or its optional desktop shortcut.
Setup can also add Crumb Writer to Explorer's Open With for plain-text
files while preserving the current default. Keep the manuscript and
companion files together in a personal folder.
To update, close Crumb Writer and run the new installer. To remove the
program, use Settings > Apps > Installed apps (Apps & features on Windows
10). Personal settings, manuscripts, backups and companion files survive
an update or uninstall.

macOS 15 or later uses CrumbWriter-3.3-macOS-Universal.dmg on both Apple
silicon and Intel. Open the disk image, drag Crumb Writer to Applications,
eject the image and open Crumb Writer from Applications. From the keyboard
in Finder, select Crumb Writer, press Command+C, press Command+Shift+A to
open Applications, then press Command+V. To update, quit the editor and
replace its application in Applications. To uninstall, move the app to Trash.
Personal manuscripts and their companion files live outside the app.

#### Verify a download

Use the filenames from the corresponding published release. Every public installer has a signed GitHub build record (an artifact
attestation). In its download directory, a signed-in GitHub CLI can identify
the workflow and source revision that produced this exact file.

```text
gh attestation verify CrumbWriter-4.1.3-Linux-x86_64.flatpak --repo AlfredoLlaquet/crumbwriter
gh attestation verify crumbwriter-3.3-FreeBSD-15-amd64.pkg --repo AlfredoLlaquet/crumbwriter
gh attestation verify CrumbWriter-3.3-Windows-x64-Setup.exe --repo AlfredoLlaquet/crumbwriter
gh attestation verify CrumbWriter-3.3-macOS-Universal.dmg --repo AlfredoLlaquet/crumbwriter
```

Use the command for the file downloaded. For a SHA-256 check, compare
the output of the corresponding command with SHA256SUMS on the same release.

```text
Get-FileHash .\CrumbWriter-3.3-Windows-x64-Setup.exe -Algorithm SHA256
shasum -a 256 CrumbWriter-3.3-macOS-Universal.dmg
sha256sum CrumbWriter-4.1.3-Linux-x86_64.flatpak
sha256 -q crumbwriter-3.3-FreeBSD-15-amd64.pkg
```

The Windows installer has no Windows publisher certificate. SmartScreen
can display an unfamiliar-app or unknown-publisher warning. After verifying
the file, More info > Run anyway proceeds when allowed by local policy.
The Mac application is ad hoc signed and distributed without Apple
notarization. If Gatekeeper blocks the first launch of the verified app,
try opening it once, then go to System Settings > Privacy & Security and
choose Open Anyway for Crumb Writer. This is a per-app exception.

```text
Microsoft     https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation
Apple         https://support.apple.com/en-us/102445
Verification  https://cli.github.com/manual/gh_attestation_verify
```

#### Crumb Writer license records

The source, manuals and notices for Crumb Writer 4.1.3 are recorded with [that release](https://github.com/AlfredoLlaquet/crumbwriter/releases/tag/v4.1.3). The current editor’s terms are in [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).

#### First installation on FreeBSD

On a FreeBSD 14.x or 15.x desktop, install the packages as root.

```text
pkg install git pkgconf glib qt6-base hunspell en-hunspell en-mythes poppler-utils
```

Get the source as the desktop account.

```text
git clone https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
```

From that checkout, run the following command as root.

```text
make install
```

This builds and installs the executable, desktop launcher, icons, license
and this manual under /usr/local. Open the Plasma application launcher, type Crumb
Writer and press Enter. Compiling first with make as the desktop account
allows the administrative step to install the already-built executable.

A personal installation uses the following command as the desktop account.
The desktop session needs $HOME/.local/bin on PATH for the launcher.

```text
make install PREFIX="$HOME/.local"
```

#### Build and run on Ubuntu

The Linux CI job builds and tests on Ubuntu 24.04. The desktop account
can install these packages and the program with the following commands.

```text
sudo apt update
sudo apt install git build-essential pkgconf qt6-base-dev qt6-wayland libglib2.0-dev libhunspell-dev libarchive-dev poppler-utils hunspell-en-us mythes-en-us libxcb-cursor0
git clone https://github.com/AlfredoLlaquet/crumbwriter.git
cd crumbwriter
sudo make install
```

Open Crumb Writer from the desktop application menu. The same per-account
installation prefix works here. DESTDIR can stage an installation for
packaging. The Qt resource and the installed sizes (16 through 256 pixels)
use the official Crumbs website's favicon. The desktop file and the Wayland
application ID share the identifier org.thecrumbs.CrumbWriter.

#### Update

On an existing FreeBSD source installation, add en-mythes for the offline
thesaurus. On Ubuntu add mythes-en-us. The source tree supplies the
MyThes lookup engine. New builders can use the package lists above. Save the manuscript and close
all Crumb Writer windows. In the existing checkout on main, update as the
desktop account.

```text
git pull --ff-only
```

Repeat the original make install command with the same account and prefix.
Launch from the desktop menu. Help > About Crumb Writer opens About and shows the installed
version. The command crumbwriter --version also prints "Crumb Writer 3.3".

#### Opening a manuscript

Ctrl+O opens a manuscript. Opening places the caret at the end of its text,
just before a final newline when present, with the preceding writing visible.
The default on the next launch is to restore the open windows and tabs. A
first launch and Ctrl+Shift+N open an untitled document. Opening a file that
is already open raises its existing window at its current writing position.
An optional filename argument activates that manuscript after session restoration. Several filenames open tabs in the active window.

### Mode and manuscript structure

The right end of the status bar shows Crumb mode or Generic mode. The mode is
derived from the current first physical line. A literal // outside a URL
marks Crumb mode. Embedded slashes in a web address, such as the pair in
https://www.thecrumbs.org/, belong to the address. Any other first line,
including an empty line, selects Generic mode. Inserting, removing or undoing
the first-line delimiter changes the mode immediately. Saving in either mode
writes UTF-8 without a byte order mark (BOM). src/storage.c accepts a leading
BOM on input and omits it from saved text. A startup backup preserves the
original bytes. Fonts, wrapping and navigation aids are display choices. A
saved manuscript contains its text and physical line endings.

#### Writing crumbs

In Crumb mode every physical line holds one piece. On line 1, the title of
the entire work is immediately followed by // and the first crumb. No spaces
are needed around //. Choose a distinct header label for each collection.
The example fits on one physical line.

```text
Cranolos - Manolo’s Crumbs//Cranolo 1: The Inspector: A goose audits the moon for bumps.
```

The header "Cranolo 1" combines the label, a space and a positive decimal
sequence number. The first colon ends the header. "The Inspector" is the
title of the piece. The second colon ends the title. All remaining text is
the body, including its punctuation, additional colons, verse separators,
URLs or inline-footnotes inside ‹{ }›. Either title or body may be empty.
An unfinished line stays editable. Crumb 1 occupies file line 1, and the
line number increases with each piece. A title such as "Night Audit #2"
carries a separate number for one recurring genre.

A fresh installation selects 14-point Georgia on Windows, Charter on macOS,
or Noto Serif on BSD and Linux, falling back to the available serif family. Headers are
italic, titles bold and bodies normal. The full editor width is available.
An ordinary resize, tiling, or moving the sidebar divider rewraps prose.
There is a gap of about a quarter of a text line between physical crumbs.
Wrapped rows within the same crumb keep normal line spacing. Scrolling and
jumps take effect immediately.

The official website offers a real example of publishing this format. Its
Reader loads Crumbs.txt and validates its Crumb headers against file line
numbers. For line 1, the parser extracts the title "The Game" and its body.
The page links directly to that individual piece and supports browsing,
search and favorites. The README gives a second worked example using the
Cranolo label above.

```text
Published manuscript   https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Crumbs.txt#L1
Reader parser          https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Reader/core.js
Read The Game          https://www.thecrumbs.org/Reader/?crumb=1
```

#### Writing novels and other prose in Generic mode

Each prose paragraph occupies one physical line. A title starts with a Pretty Text prefix on that line. The writing view wraps long paragraphs to the window and shows titles in their selected size. Main Title and Titles 1 through 5 can appear anywhere. In the writing view, Enter normally inserts a blank line and moves to the following paragraph. An ordinary blank and the blank on either side of a title each have their own percentage in Settings → Generic mode. Converting a paragraph into a title inserts its enabled title-side blanks in one undoable edit. [Format reference](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/docs/Pretty-Text-Format.txt) · [Settings](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/preferences.cpp)

Ctrl+Shift+4 searches Titles. Document order shows the hierarchy. Shift+F7 changes to alphabetical order. Choosing a title places its beginning at the top of the writing area. End of document stays last and moves to the end of the last real paragraph. Ctrl+Shift+3 searches the text of visited paragraphs and Ctrl+Shift+I opens the statistics for nonblank paragraphs. [Titles panel](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/src/qt/navigation.cpp) · [Navigation tests](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/tests/qt/test-navigation.cpp)

### Word counts, statistics and daily totals

For an individual crumb, count the header, title and body. On line 1, omit
the work title and its // delimiter. Count runs separated by whitespace.
An em dash separates adjacent words. A slash with one ordinary space on each
side counts as a separator. An attached hyphen or apostrophe stays part of
its word. A standalone punctuation token still counts, so "Crumb 2: :" has
three words. In the example above, "Cranolo 1: The Inspector: A goose audits
the moon for bumps." has 11 words. Its full physical line has 15 because the
work title contributes four (including the freestanding hyphen).

The official whole-file count includes the work title. Use this command
in the host locale on FreeBSD, Linux or macOS.

```text
sed -e '1s@//@ @' -e 's/—/ /g' -e 's@ / @ @g' Crumbs.txt | wc -w
```

The first substitution replaces the first // on physical line 1 with a
space. The remaining substitutions operate on all lines, converting each
em dash and each nonoverlapping literal " / " to spaces. wc -w counts the
result. For an individual first crumb, strip its actual work-title prefix
before applying only the last two substitutions. Generic mode applies the
whitespace, em dash and spaced slash rules directly to the prose and
counts URL slashes as part of their token.

After sed makes those replacements, FreeBSD and Apple wc -w classify
individual unsigned bytes with the native locale. Their wc decodes whole
multibyte characters when -m is supplied. GNU wc on Ubuntu reads whole
characters in a UTF-8 locale.

Windows reproduces FreeBSD 15's wc -w in C.UTF-8 without invoking a
shell. In this byte range the separator values are ASCII whitespace and
0xA0. For example, a narrow nonbreaking space (U+202F, bytes E2 80 AF)
between two letters leaves one word. A word joiner (U+2060, E2 81 A0)
between the same letters splits them into two words because of its last
byte. The Windows display language has no effect on these rules.

Ctrl+Shift+I opens modeless Manuscript Statistics. In Crumb mode, Crumbs
counts recognized records. Total words includes the first-line work title
and words on unfinished lines. In Generic mode, Paragraphs counts nonblank
physical prose lines, including recognized headings. Markers and blank lines supply no
words or paragraphs to the average. In either mode, the average divides the
whole-manuscript total by the indicated count and displays two decimal places.
An empty manuscript shows zero. Figures share a right-aligned column with
padding, locale-specific number separators and US English formatting for
the C locale. Four-digit totals always show grouping. Ctrl+C or Copy copies
all three figures with their labels.

In Crumb mode, New today counts the new recognized crumbs still present on
the local calendar date. Add three and delete one of them to leave two.
Undo restores the third. Deleting a crumb from an earlier day leaves the
count intact. In Generic mode, the compact top right panel shows only
"New words written today" and a grouped, signed net word count. It measures
the change from the day's starting word total. Deleting more words than
were added can give a negative result. Undo and redo affect it.

These counters persist per manuscript across sessions. Midnight begins a
new local day even if the editor stays open. The per-manuscript data live
under crumbwriter/daily in the account's Qt data directory. On FreeBSD
and Linux this is $XDG_DATA_HOME/crumbwriter/daily, which normally resolves
to ~/.local/share/crumbwriter/daily. On reopening a manuscript the editor
closes the saved count file before replacing it, so Windows can restore a
checkpoint or start a new day without a file-sharing error.
The daily state preserves the crumb identities and word-count baseline
needed to recover the appropriate totals, including after discarded edits.
A successful manuscript or recovery-draft save checkpoints the saved revision.

### Appearance and editing

The active crumb or paragraph uses a faint tint of the desktop accent on
all its wrapped lines in both light and dark themes. When the main
window loses focus, the whole manuscript takes a softer gray and the band
disappears. Dark paper keeps light text. Focus in a side panel, Find, or
Replace belongs to the main window. Selections, search matches, warnings,
spelling marks, and synonym hints use colors appropriate to the chosen
palette. Settings offers Follow desktop, Light, Dark, and a manuscript font
from 6 to 96 points.

F10 opens File in the menu bar. The toolbar carries Open, New, Save, Find,
Font, writing size and Style. Three-line buttons beside Characters and
Recurring open those lists' options. From a list search field, Shift+Tab
focuses its menu button. Space, Enter or Down opens the focused button.
Escape closes its menu.

Explicit Light or Dark applies to the complete application, including
popups, the About link, file and color pickers, and confirmations. On
Windows and macOS these choices use Qt's Fusion controls so the style
paints the background and foreground together. Follow desktop restores
the desktop style and system dialogs. FreeBSD and Linux keep their
desktop widget style. Opening another manuscript clears the previous
file's notice before displaying any warning about the newly opened file.
The close and confirmation buttons in an explicit theme use their text
labels. Confirmation dialogs display the full question and its choices.
Follow desktop honors the desktop's standard button and dialog icons.
The built-in Open and Save As dialogs use the active theme's ink for
Back, Forward, Parent Directory, New Folder, List View, and Details.
When both KDE Breeze icon sets are installed, an explicit appearance
uses its matching set for folder and file-type icons. A selected filename
keeps its highlight while its icon is drawn on the list's normal background.
Search fields in both sidebars, Bookmarks, and Insert Symbol show a clear
button when they contain text. Clearing a field keeps the keyboard there.
The manuscript font applies to the writing area. Context
menus, spelling suggestions and the name list keep the interface font,
including when the manuscript is set to 96 points.

In Crumb mode, Ctrl+N uses the last recognizable label and one greater
than the largest valid header number. With no earlier label it uses Crumb.
An empty title produces "Crumb 42: : " with the caret after the final space.
In a blank window, typing the work title and // switches to Crumb mode.
Ctrl+N then creates the first header on that same line. Change Crumb to a
particular label once and the next header reuses it. Existing terminal line
breaks follow the newly appended crumb. One Undo removes the new record and
restores the exact original selection, caret, and view. Redo returns to
the newly appended body or paragraph. The Genres action uses the same edit.

Typing "Haiku #" in a title completes the next number from the nearest
earlier Haiku. The typed genre spelling is preserved. With no previous
occurrence, the hash remains available for writing. A hash in a body is
literal. The Genres list shows the most recent number of each genre. The
button beside Genres, or Shift+F7, switches between alphabetical order and
increasing last number, with ties sorted by name. The choice is remembered.
Activating "Portrait #42" appends a new crumb titled "Portrait #43"
and focuses the body. Ctrl+Shift+4, a fragment of the genre name, and
Enter do the same from the keyboard. A title such as "Negation #10, Confession #3" indexes
both components. "Fingers (Haiku #157)" also contributes to Haiku.

Bold red digits flag a header whose number differs from its one-based
physical line, or a numbered genre that breaks its sequence. The first
occurrence of each genre expects 1. Subsequent occurrences use the previous
written ordinal plus one. In Haiku #1, #3, #4 the 3 is flagged and the 4
follows normally. Blank or unfinished physical lines count toward header
line numbers. F4 and Shift+F4 visit the next or previous warning, select
the digits and show the expected and actual values. Saving preserves the
written numbers.

Tabs and runs of ordinary spaces become a single ASCII space. Pasting
normalizes the whole insertion and its edges in one undoable edit. Newlines,
blank lines and nonbreaking spaces are preserved. A space typed at the end of
a crumb stays available for the next word, including across a live save.
Backspacing over the last word also leaves its preceding space available.
Leaving the crumb or beginning a search trims a pending trailing space. Saved
manuscripts, drafts and copied crumbs omit trailing ASCII spaces and tabs.

Smart punctuation operates on typed keys and committed input-method text.
A following character supplies context for straight quotation marks and
apostrophes. Typing the t in Don't produces Don’t. Typing a space after
Pepe," produces Pepe,” and the space. Typing the s in new--s produces new—s.
Three periods become … when the sequence is resolved. Moving the caret,
leaving the editor, an explicit save, or closing the document resolves
pending punctuation. A paste or search replacement keeps its literal
punctuation. Settings can disable smart punctuation. Curly punctuation
belongs to the saved UTF-8 text.

Ctrl+Z undoes a continuous run of typing, including spaces, pauses, smart
punctuation and completed input-method text. Consecutive Backspaces form
one step, and consecutive forward Deletes form another. Switching operation,
moving the caret, entering a line break, pasting, or explicitly saving ends
the typing run. An automatic save may publish part of a run while typing
continues. Undo still covers the complete run. Ctrl+Shift+Z replays the
same edits, including typographic characters and genre-number completion.

Settings → Writing → Copy deleted text to the clipboard defaults to off.
Read an existing editor/copy-deleted preference as stored. Cut always
writes to the clipboard. Plain Backspace or Delete with no selected text
never writes to it, even on autorepeat. Those edits still coalesce for
undo. With the option enabled, erasing an explicit selection, word, or
entire crumb copies the removed passage. Pasting over a selection reads
the incoming text before copying the displaced text. Replace All and
bulk spelling corrections copy the actual displaced passages in manuscript
order separated by LF. Automatic punctuation, normalization and replaying
undo or redo preserve the clipboard.

Visits are ordered most recent first. The list shows only titles in Crumb
mode (Untitled for an empty title), or the opening text of paragraphs in
Generic mode. Each visit carries its own caret position, so identical titles
can lead to different passages. Click an entry or press Ctrl+Shift+3, type
a fragment, and press Enter. Escape returns focus to the manuscript. F2
and Shift+F2 move back and forward among deliberate jumps. Alt+Left and
Alt+Right do the same. Refining a search keeps its original return position.
Ctrl+Shift+J and Ctrl+click first open any URL under the caret or pointer,
then look for a numbered crumb reference and finally for a previous mention
of a name or crumb genre. Both "crumb 200" and
"see Cranolo 200" work in a manuscript whose label is Cranolo. Numbered
references take precedence over names. A mouse jump searches from the clicked word,
and Back returns to the writer's caret before the click.

### Navigation and window keys

```text
Up / Down                Previous / next wrapped visual line
Home / End               Start / end of that visual line
Tab / Shift+Tab          Next / previous crumb field (title/body) or generic heading
Ctrl+Up / Ctrl+Down       Previous / next recognizable crumb or physical paragraph
Ctrl+Home / Ctrl+End      Start / end of the current crumb or paragraph
Ctrl+Page Up (RePág)      Start of the entire file, including any work title
Ctrl+Page Down (AvPág)    End of last crumb or paragraph, before final terminator
Ctrl+Shift+Up / Down      Extend selection to the previous / next crumb or paragraph
Ctrl+Shift+Home / End     Select to the start / end of the current crumb or paragraph
Ctrl+Shift+PgUp / PgDown  Select to file start / end of last crumb or paragraph
Ctrl+Space               Preview movement from the caret, then Enter to accept
Ctrl+Enter / Alt+Enter    Center the caret line / put its physical line at the top
Ctrl+N                   Append a crumb and focus its body, or start a new paragraph
Ctrl+1                   In Crumb mode, select the header and copy it in lowercase
Ctrl+Q                   Select and copy the current crumb or paragraph
Ctrl+Y                   Delete the current crumb or paragraph with manuscript focus
Ctrl+W                   Delete the selected text, word or space in the manuscript
Ctrl+Z / Ctrl+Shift+Z     Undo / redo
Ctrl+A / Ctrl+X           Select all / cut selection
Ctrl+C / Ctrl+V           Copy selection / paste
Escape                   Clear the selection and close Find when visible
F2 / Shift+F2             Back / forward after a deliberate jump
Alt+Left / Alt+Right      Back / forward through the same jump history
F4 / Shift+F4             Next / previous numbering warning
Ctrl+Shift+J / Ctrl+click Open link, follow numbered reference, or find previous mention
F5 (manuscript)           Accept a name suggestion or show completions
F6 / Shift+F6             Previous / next mention of the name or genre
Ctrl+2                   Select complete word at caret
F7                       Offline English thesaurus for selection or word
Ctrl+Shift+L, D/S/T       Web dictionary / dictionary synonyms / thesaurus
Ctrl+Shift+click          Next mention of the clicked name
Ctrl+U                    Insert Symbol
Ctrl+L                   Find header number in Crumb mode or line in Generic mode
Ctrl+Shift+3 / +4         Search Visit history / Genres or Titles
Shift+F7                 Change Genres or Titles sort order
F9 / Shift+F9            Show or hide navigation / synonym lists
Ctrl+Shift+F10           Arrange panels and columns for the current window
Ctrl+Shift+1 / +2         Search Characters / Recurring
F8 / Shift+F8            Review next / previous spelling issue
Ctrl+Shift+D             Open the manuscript dictionary
Ctrl+Shift+I             Open live manuscript statistics
Ctrl+B / Alt+B            Add a named bookmark / open Bookmarks
Ctrl+O / Ctrl+Shift+N     Open a manuscript / create an untitled window
Ctrl+S / Ctrl+Shift+S     Save / Save As
Alt+W                    Close the manuscript window from the manuscript
Ctrl+, / F10 / F1         Settings / File menu / keyboard reference
Help > About             About Crumb Writer
Alt+L (in About)          Show the full license offline
```

On macOS, Ctrl is the physical Control key and Alt is Option. The standard
Command shortcuts also work for New Window, Open, Save, Save As, Find, Select
All, Cut, Copy, Paste, Undo and Redo. Command+, opens Settings. Command+W
closes the current window. Command+Q quits through the usual save confirmation.
Control+Shift+Space starts movement selection when Control+Space switches
input sources. Control+Shift+B opens Bookmarks and Control+Shift+W toggles
Wrap in Find. Option combinations that produce writing characters can still
type them in the manuscript or search field.
On keyboards with media controls in the top row, hold Fn to use F1–F10.

During Shift navigation the starting point stays fixed. For example, keep
Ctrl+Shift held and press Down twice, then Up once. The moving end goes
forward two crumbs and back one. Ordinary Shift+arrows can continue, shrink
or reverse the selection from the same anchor. On the first crumb, Ctrl+Home
targets its header, while Ctrl+Page Up includes the work title. In Generic
mode, Tab visits the headings in file order and Ctrl+Up/Down move by physical
paragraph, including blank separators.

About is a separate modeless window. It shows the program version, programmer,
recipient, runtime Qt version, license and GitHub repository. Enter opens
the focused repository link in the desktop browser. Alt+L or the View License
button opens the embedded license in a separate window. The keyboard can
scroll and copy the text. Escape returns to About and Escape again closes it.

In Crumb mode, Ctrl+1 selects the original label and digits through the end of the header.
For "Crumb 42" the clipboard receives "crumb 42". Custom labels are also
lowercased. The colon and work title are outside the selection. Ctrl+Q selects
through the end of the crumb's body, excluding its terminating newline and
any first-line work title. Both operations copy plain text and leave the
copied span selected. Ctrl+Y deletes the crumb at the caret in one edit,
preserving the work title. It is a
manuscript shortcut. Typing in Find, Replace or the sidebar cannot invoke
that deletion through Ctrl+Y. In Generic mode Ctrl+Q copies the current
paragraph and Ctrl+Y deletes it. The newline is outside the copied text.
Ctrl+N starts a new paragraph at the end. Ctrl+1 has no header to copy.

Down or a click below the document can place the caret on a virtual row.
In Crumb mode the sidebar identifies its potential physical line. Navigation in this space
changes no manuscript bytes. Typing or pasting there materializes the needed
line breaks and text in one undoable edit. An existing final newline already
supplies an insertion point for the next paragraph. Escape returns to the
physical end. Ctrl+Enter centers the current wrapped line, including the
last one. Alt+Enter places
the current physical line's first wrapped row at the top while preserving its caret.

### Insert Symbol

Ctrl+U opens a modeless visual picker with Search focused. Search by an
ordinary description, Unicode name, theme, the glyph itself, or a hex code
such as U+2661. A search for "outline heart" finds ♡. Themes group
punctuation, typography, music, arrows, mathematics, and other symbols.
The 4.1.3 catalog includes 13,306 insertions across 32 themes, drawn from Unicode 18.0 and Emoji 18.0. Search for red dot or blue dot, a Latin character, or a full emoji sequence. The preview shows its glyph, name and code points. Space characters have a visible width guide.
The catalog is built into the executable.
The original themes and search terms accompany Unicode character names.
The [generator](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/data/update-symbols.py) reads the official Unicode data and emoji sequence files. Keep the four reserved guillemets absent from the picker, including recent and favorite entries. Ship the [Unicode license](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/data/unicode-LICENSE.txt) with the catalog.

Alt+S or Ctrl+F focuses Search, including from the open theme menu.
Alt+T or Ctrl+T opens the theme selector. Down enters the
grid. Use the arrows to browse, Enter or double-click to insert and close,
or Ctrl+Enter to insert and continue browsing. Ctrl+D toggles Favorite.
Escape closes. Favorites and the 32 most recently used symbols persist
across manuscripts on this computer. Each insertion goes through the
ordinary text-edit transaction and replaces any active selection.

### Window and panel layouts

Windows remember their dimensions and arrangement in local settings.
Ctrl+Shift+F10 opens Arrange Panels and Columns in a configurable window.
Choose a panel or table column, use Space to toggle its visibility, and
use the move and size controls to change its order and dimensions.
Characters and Recurring can be arranged independently, as can the current
information, visit history, and genres or titles. Previously saved layouts
fit the available space when a window opens on another display. KDE and
Krohnkite govern the outer placement and live size of tiled windows.
A tiled rectangle must never become a saved floating-window size for
the next manuscript. The second window can then take its own tile.

View → Restore Default Layouts restores the original arrangements for
the main and auxiliary windows. Layout preferences are per computer.
The manuscript's companion files and its contents are independent.

### Live movement selections

In the manuscript, press Ctrl+Space. The current caret becomes the fixed
origin. The bottom bar shows the typed command. Each keystroke, paste or
Backspace recomputes the selection from that same origin. Append the count
to the movement: j selects into the next physical line, j2 into the second,
and removing the 2 restores the first preview. Press Enter to accept and
leave the text selected. Escape restores the opening caret, selection and
scroll position. Incomplete input or a missing match displays the original
selection and keeps the command available for correction. Only an accepted
movement can register a visit.

```text
h / l           Left / right one character, including across physical lines
j / k           Next / previous physical line at the same character column
gj / gk         Next / previous wrapped screen row at the same horizontal position
w / b / e       Next word's start / a word's start backward / through its end
W / B / E       The same, using whole runs of non-whitespace as words
0 / ^ / $       Physical line start / first nonblank / physical line end
gg / G          First / last physical line, at its first nonblank
G42 or gg42     Physical manuscript line 42, at its first nonblank
fX / FX         Forward / backward through character X, including it
tX / TX         Forward / backward up to X, leaving it outside the selection
; / ,           Repeat the last accepted f/F/t/T in its original / opposite direction
qtext / Qtext   Forward / backward through the whole literal text, ignoring case
```

Character searches respect case and can cross paragraph or crumb boundaries.
Type t-2 to select up to the second hyphen to the right. In "red-fox
fled-quickly" with the caret before red, the result is "red-fox fled". An f,
F, t or T takes its first character as the target even when it is a digit.
For example, f23 finds the third 2. Counts following ordinary movements are positive.

In q/Q a phrase can contain digits or spaces. Use an asterisk to introduce
a repeat count. Type qt to preview the next t, add h for the next th, then
add `*2` for the second th. `Qth*2` finds the second preceding th. In either
direction the selection includes all of the matched phrase. Type `\*` for a
literal asterisk and `\\` for a literal backslash. `qfee\*2` searches for the
literal text `fee*2`. Ctrl+V can supply a phrase with actual line breaks.
Character and phrase searches stop at the corresponding manuscript boundary.
Enter finishes every movement, including a one-character command.

A four-row paragraph occupies one physical line. From its second screen
row, gj selects down to its third. From the same starting point, j selects
into the next paragraph. Movements use the nearest available column on a
shorter destination. Combining marks and emoji stay with their character
during horizontal movement.

### Search and replacement

Ctrl+F opens forward Find from the manuscript caret. Ctrl+G opens backward
Find from the same position. Ctrl+P starts a forward plain-text search and
Ctrl+R starts a forward regex search directly from the manuscript. In a
search field these keys switch the mode of the current search. Plain-text
input immediately selects the nearest
match in the opening direction and centers its starting visual line. Each
refinement starts at the original search caret. Clearing the query or
refining it to a missing match after a preview returns to the origin. Escape
closes the panel, clears the selection and returns focus to the manuscript.

Ctrl+H opens Find and Replace. Further Ctrl+H switches keyboard focus between
Find and Replace with, keeping both values. Ctrl+L opens direct number
navigation. Enter a positive number and press Enter. In Crumb mode the
number index finds matching headers and handles alternate labels, duplicate
numbers, direction and wrap. In Generic mode a number selects the physical
line, including a blank separator. Replacement is available in plain-text and regex modes.

```text
Ctrl+P / Ctrl+R / Ctrl+L   Plain text / regular expression / header or line number
Ctrl+M / Ctrl+W / Alt+W    Toggle match case / whole words / wrap
Alt+Down                  Show recent searches and focus the list
Enter / Shift+Enter       From query, repeat forward or back relative
                          to the opening direction
F3 / Shift+F3             Repeat in the opening / opposite direction
```

F3 and Shift+F3 also work with the panel closed. After Ctrl+G, F3 goes
backward. After opening forward Find or Replace, F3 goes forward. While the
Find controls have focus, Ctrl+W toggles whole words and Alt+W toggles wrap.
With the manuscript focused, Ctrl+W deletes and Alt+W closes the window.
Ctrl+N appends a crumb or starts a paragraph even from the Find field.
Escape closes the search bar from the search controls or the manuscript.
Completed queries retain their mode and options in recent searches. Arrows
and Enter recall a search. Repeating an identical query and options moves
that entry to the top. The Qt version reads existing 1.4 search history.

Text and regex start case-insensitive, with wrapping at file ends. Regular
expressions use GLib's PCRE syntax with multiline anchors and ungreedy
repetition. A dot matches a single character except a newline by default.
The following expressions can be typed directly in the Find field.

```text
Haiku #[0-9]+:         A numbered Haiku title through its colon
“.*”                   A single curly-quoted passage on one line
(?-U)“.*”              Through the last closing quote on that line
‹\{.*\}›               An inline-footnote with its literal braces
^Crumb ([0-9]+):       Capture a number in a header at the start of a line
```

In Crumb mode the work-title prefix precedes the header on line 1. In regex
replacement text, `\1` inserts the first capture. Plain-text replacement
treats its replacement literally. All… displays the number of replacements,
the number of affected lines, and up to four before-and-after examples.
Apply all executes the preview as a single undoable edit. Changes to the
manuscript, query or replacement invalidate the preview.

```text
PCRE2 syntax       https://www.pcre.org/current/doc/html/pcre2syntax.html
PCRE2 patterns     https://www.pcre.org/current/doc/html/pcre2pattern.html
Replacement text   https://docs.gtk.org/glib/method.MatchInfo.expand_references.html
```

### Characters and Recurring

The left panel has two alphabetical lists. Ctrl+Shift+1 focuses Search
Characters and Ctrl+Shift+2 focuses Search Recurring. Typing part of any
alias highlights the first case-insensitive match. All rows stay visible.
Up/Down cycle through the matches, wrapping at the ends. From the field or
list, Enter finds every occurrence of all aliases in the selected group.
Ctrl+Enter, a single left-click on the entry, and Insert at caret in either
sidebar menu share the same insertion command. A group with one name inserts
it immediately. A group with several names offers every saved form in order.
Choose with a click or with the arrows and Enter. Escape dismisses the
choice and restores focus to the manuscript with the original selection.
Finding or inserting clears the sidebar search field.
Insert opens Add with the selected manuscript text suggested as one alias.
On macOS, physical Control+I does the same in either the Characters or
Recurring search field or list. On a compact Mac keyboard, Backspace (often
labeled Delete) removes the selection in a focused synonym, bookmark, or
manuscript dictionary list. In a search or edit field it edits the text.
The field selects the suggestion so typing can replace it. Commas and quotes
are escaped using the companion-file syntax. Physical line breaks become
spaces and surrounding whitespace is trimmed. An empty selection opens a
blank field. Enter saves and Escape cancels. F2 edits the selected group
and Delete confirms removal. Open a search result to select its text in
the manuscript. F2 in the manuscript returns to the place where that jump
began. Shift+F9 shows or hides the entire left panel.

The right panel follows the same search rules. Ctrl+Shift+3 searches visit
history. Ctrl+Shift+4 searches Genres or Titles. Enter activates the current result. A visit or title jumps to its passage;
a genre appends its next crumb. In Genres Ctrl+Enter finds all occurrences.

A manuscript named Crumbs.txt has two UTF-8 text companions named
Crumbs.txt.characters and Crumbs.txt.recurring. Each physical line is one
group. The first synonym determines the display order and appears first in the
insertion menu.
The optional leading metadata fields ,no-complete, exclude this group from
automatic and F5 completion. The group editor exposes this as Exclude from
autocomplete (Alt+E), initially unchecked. Legacy rows retain their behavior.
Underlining, occurrences, spell exemptions and explicit insertion continue.
Separate aliases with commas. Spaces around separators are ignored. Put an
alias containing a comma in double quotes. Double a literal straight quote
inside a quoted alias. For example, this line has three aliases.

```text
"Fox, Captain", Red Fox, Captain Fox
```

Matching is case-insensitive and literal. A search for Fox finds the name
as a word. F5 reloads changes made to the list file in another editor.
Save As copies the lists alongside the new manuscript.

In Settings → Terms each list offers Automatic, On demand, or Off for
completion. The default minimum is three typed characters for an automatic
suggestion. A unique match shows a faint ending. F5 accepts that ending
as one undoable edit. If the ending would cover existing text or run off
the page, the status bar shows it instead. F5 works from one typed character
for on-demand lookup. F5 also opens a keyboard chooser when several names
match. Arrows and Enter choose, Escape dismisses. Ordinary typing uses
the alias the writer started, including multiword names.

Each list offers All mentions, Current group only, or Off for its thin
straight underline. A blank underline color follows the desktop or selected
theme. Recognition uses complete names with Unicode word boundaries and
treats straight and curly apostrophes as equivalent. A shorter alias
contained in a longer mention contributes no extra hit. In "Inspector
Goose saluted a goose", Inspector Goose and the second goose are two hits.

The matcher also indexes the current Crumb manuscript's genre names as
navigation terms. It drops them when the mode or source changes. Genres
use Recurring's underline preference and never supply a completion by
themselves. Longer overlapping matches suppress shorter matches; the
exact visible match in each occurrence excerpt is bold. Replace All uses
the matched source spans for its before previews.

F6 finds an earlier mention of any alias in the group under or immediately
before the caret. Shift+F6 looks forward. Ctrl+Shift+click follows a name
forward. macOS accepts Command+click and Command+Shift+click as well.
An alias belonging to several groups offers a keyboard chooser. A successful
jump centers its destination and records the departure in Back/Forward.
Reaching the first or last mention shows a brief message and leaves the
writer in place. Completion and underlining settings are independent of
navigation and of F3 manuscript search.

### Word tools, web addresses and status

Ctrl+2 selects a word including internal hyphens and apostrophes without
copying it. F7 opens the modeless Offline English Thesaurus against the
selected phrase or the word under the caret. The list groups alternatives
by sense. Arrows choose, Ctrl+C copies, Enter replaces the bookmarked
source span in one undoable edit, Ctrl+L focuses the lookup, and Escape
closes. WordTools closes its dialog on a manuscript change to protect the
captured range. The three Merriam-Webster commands share a two-key prefix:
Ctrl+Shift+L then D (dictionary), S (dictionary entry #synonyms), or T
(thesaurus). Escape cancels. Each sends only the selected term as an
encoded path component to the default browser. Local F7 stays offline.

http://, https:// and www. addresses are recognized across both modes.
Keep balanced parentheses/brackets; trim unrelated sentence punctuation.
The actual hit range has priority over local references and names. Open
with Ctrl+click, Command+click on macOS, Ctrl+Shift+J, or the editor's
Open Link context command. Spell checking skips the complete range in
underlines, review and bulk correction. Treat a singular possessive 's
or ’s as a suffix when checking a saved stem (Hedberg covers Hedberg’s).
Keep intact contractions and internal apostrophes such as I’m and O’Brien.

The center of the footer opens https://www.thecrumbs.org/ in the default
browser. Its text uses the ordinary foreground in both palettes. The left
writing status and right mode take priority at narrow widths or during
a movement or lookup command. Change footer layout only when the link
actually needs to appear or disappear. Help > Open TheCrumbs.org also activates it.
Tools > Set Today’s Count opens a modeless signed-integer editor. Reset to
Zero fills the field; Enter applies the chosen value. Generic words can
be negative. Crumb totals have zero as their lower bound. Keep adjustments
separate by local date, manuscript and mode and apply later edit deltas.
Persist explicit corrections to the current committed or recovery state
even when text is untouched; an older autosave must not roll one back.

### American English spelling

Spelling uses Hunspell with en_US and is enabled by default. In Generic
mode, the checker also reviews prose that resembles a numbered crumb header.
Ctrl+, opens Settings, where Check American English spelling switches it on
or off.
Underlined words can be reviewed from the keyboard with F8 and Shift+F8.
The correction dialog offers suggestions, an editable replacement, Replace,
Replace All, Ignore Once, Ignore All and Add to Dictionary. The manuscript
context menu also provides corrections. In the replacement field, Enter
applies the correction. Alt+A replaces all, Alt+I ignores once, Alt+L
ignores all, and Alt+D adds the word to the manuscript dictionary.
Ctrl+Shift+D opens that dictionary. Type to filter or press Enter to add
the typed word. Delete removes the selected entry and F5 reloads from disk.

Straight and curly apostrophes are equivalent for spelling, including in
contractions such as don't and don’t. Both synonym lists exempt complete
aliases. Listing Zorbo Marmalade exempts that full name. Adding Zorbo as
another alias or as a dictionary word accepts it on its own. The personal
dictionary for Crumbs.txt is Crumbs.txt.dictionary, a UTF-8 file with one
entry per line. Entries match regardless of case. Save As carries this file
alongside the copied manuscript.

### Named bookmarks

Ctrl+B bookmarks the current physical line. Each bookmark has a category and
a name. The default category on first use is General. The next add remembers
the previous category, so Ctrl+B followed by Enter adds its next numbered
bookmark. A category starts numbering at 1. A manually assigned positive
decimal name such as 7 can advance its counter. Deleting a numbered bookmark
preserves the category's counter. Names are unique inside a category.
The wider Add Bookmark dialog gives the category field room to show long
names and can shrink when the desktop tiles the window.

Alt+B opens a separate modeless Bookmarks window for that manuscript. Tree
view presents categories and names. A category with one bookmark opens that
line directly. List view displays category, name, physical line and the
current crumb title or paragraph opening. Filter matches category, name,
line and displayed text, ignoring case. Separate words can match different
columns. Enter opens the selected bookmark and returns to the editor.

Bookmarks follow text through editing. If a line is inserted above a
bookmark for line 200, it moves to line 201. Delete the target itself and
the next surviving physical line inherits the bookmark. If there is no
next line, the last surviving line inherits it. In an empty document the
destination is line 1. Undo reinstates the old target. Redo follows the
edit again. The final newline's insertion position is outside the set of
bookmarkable lines when a preceding physical line exists.

Inside Bookmarks, Ctrl+F focuses Filter. The arrow keys reach the results.
F2 on a result edits its name or category, Delete asks before removing the
selection, and F5 reloads the companion file. In the manuscript window, F2
continues to mean Back.

A manuscript named Crumbs.txt uses Crumbs.txt.bookmarks in the same
directory. The companion is indented UTF-8 JSON. Version 2 retains
lastCategory, the persistent counters and the bookmarks array. Each entry
contains category, name and the one-based line. Its context object stores
a target fingerprint and, when those lines exist, before and after
fingerprints. These are SHA-256 hashes of the exact lines in UTF-8.
The display label is read from the current manuscript. It changes with the
passage and is independent of the bookmark name.

Version-1 files open automatically. A bookmark initially uses its saved
line number, clamped to the available physical lines. Opening upgrades the
companion with the new format and context. When an outside editor changes
the manuscript while it is closed, the next open looks for the recorded target. Neighboring lines
help choose between identical candidates. The closest match to the saved
position wins a tie, then the earliest in file order. If the target is gone,
the neighbors identify its replacement or successor where possible.
If all traces have gone, the saved line is clamped to the current file.

Bookmark edits to a named file use a lock, compare the disk bytes and publish
atomically. A manuscript save captures the bookmark positions for that exact
revision. If typing moves a bookmark during the write, its newer position
is kept for the next save. An untitled manuscript keeps pending bookmarks in
memory. Save As carries bookmarks beside the new manuscript. A conflicting destination
companion triggers a notice and leaves the copy pending for recovery or
retry. Reload rereads changes made to the companion by another editor.

### Saving, closing and recovery

By default an existing manuscript receives a private backup in its own
directory before editing. The backup preserves the original bytes, including
a BOM, mixed line endings and original whitespace. Each opening gets a
unique filename, for example Crumbs.txt.YYYYMMDD-HHMMSS-xxxxxxxx.bak.

Manuscripts and drafts are written as UTF-8 without a BOM. Invalid UTF-8
and embedded NUL bytes are reported at open. File loading accepts LF, CRLF
or CR and exposes LF to the editor. A saved nonempty manuscript ends with one logical line terminator using the
existing line-ending convention. Remove trailing blank/whitespace-only rows
in both modes. An empty manuscript writes zero bytes. On opening an existing file, discard
surplus trailing empty rows before positioning the caret. The startup backup
still contains the original bytes. A bookmarked marker retains its physical
line when its hyphen count expands and its neighboring context agrees. The
daily header identity checkpoint ignores terminal empty rows. Older shapes
can be compared against the original opened layout so duplicate crumb header
numbers retain their distinct identities. Canonicalization of
the saved snapshot preserves an active editing position and open undo run. The storage layer preserves mixed endings
when matching existing lines. It also keeps adjacent CR and LF separators
distinct when an intervening whitespace-only line is cleaned. Ctrl+S can
strip an input signature and normalize spacing even on an untouched document.

Live saving defaults to one second from the first outstanding edit. Settings
can choose a delay from 1 to 30 seconds or manual saving. The GUI captures the
current text once per write. A worker per document performs UTF-8 encoding,
spacing cleanup, external-change verification and disk I/O. The editor can
accept new typing during this work. Each completed write acknowledges only
the revision that was actually saved. Later edits remain pending.

Before replacing a file, the writer checks its identity and exact disk bytes,
writes and synchronizes a temporary sibling, then publishes the replacement.
New destinations use exclusive creation. Existing local symlink targets are
resolved on open. A failing or externally changed manuscript displays a
notice and keeps the working copy. Ctrl+S retries, and Ctrl+Shift+S saves it
under a new name. A failing manuscript write attempts a private recovery
draft. With live saving enabled, untitled documents also receive drafts in
the account's GLib data directory under crumbwriter/drafts. On FreeBSD and
Linux this is $XDG_DATA_HOME/crumbwriter/drafts or ~/.local/share/crumbwriter/drafts.
Recovery drafts reopen as unsaved manuscripts at the next launch.

FreeBSD can finish updating an inode's change time after a successful
rename. If only that time changes during a save, the editor verifies the
file's exact bytes on the open descriptor, then checks the pathname again
before publishing. A replacement inode, edited bytes, or changed write
permissions still stop the save. This applies to the next save after Save As
over an existing file as well as subsequent live saves.

On Windows, native wide-character paths preserve names in every script.
The disk layer verifies the original file identity and bytes again under
a file lock, flushes the temporary file and replaces the target using
Windows file APIs. Backup creation never overwrites an earlier backup.

Closing with queued edits, an active write, a save failure or pending companion files
opens the Unsaved Changes dialog. A fully saved document closes directly.

```text
Save and Close          Save the latest edits, then close on success.
                        An untitled manuscript opens Save As.
Discard Unsaved Changes Drop pending edits and remove the recovery draft.
                        Previously committed edits remain on disk.
Keep Editing            Return to the manuscript. Escape chooses this.
```

The close confirmation pauses automatic saves. Discard can cancel a write
before the atomic publish point. A prior live save, or an in-flight write
already past that point, is already on disk. The startup backup retains the
pre-session bytes. A failed Save and Close keeps the window available.

### Implementation and maintenance

The default make target builds the Qt application. Each physical manuscript
line maps to one QTextBlock. Qt cursor offsets use UTF-16 code units, disk
operations use UTF-8 bytes and the C parser counts Unicode code points.
Convert at the model boundary. The plain-text snapshot preserves nonbreaking
spaces and converts document paragraph boundaries to LF. Only the disk layer
reintroduces physical line endings. Formatting and search highlights stay
outside the manuscript text.

The manuscripttext adapter preserves literal U+2029, U+FDD0 and U+FDD1,
which Qt uses internally for document structure. Reading spans through this
adapter keeps file bytes, clipboard text and search positions consistent.

The [repository file map](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/BETTER_AGENTS.md#repository-file-map) identifies every source, workflow, package definition and test. Paired headers and implementations appear together there.

The first spelling request loads the US dictionary on a background thread.
The Windows and macOS installers supply SCOWL's US English dictionary in
dictionaries/en_US.aff and en_US.dic, next to the executable on Windows and
under Contents/Resources on macOS. These bundled files take precedence over
other dictionaries. FreeBSD and Linux installations use the operating system’s
dictionary packages. The OpenBSD port stages its pinned word data under share/crumbwriter.
The build passes -pthread to the C++ compiler and linker so FreeBSD can
start that thread. All editor windows share the loaded dictionary.

Each manuscript has one QPlainTextEdit with a QSyntaxHighlighter. It follows
the widget width. A Qt plain-text layout computes visible paragraphs at the
current width. The background band is painted over visible wrapped rows. In Generic mode
confirmed heading-marker blocks have zero layout lines in normal view.
Visible paragraphs retain their own line heights and intentional blank lines.
Whole-file regex scans and replacement planning can run in the background.
Stale results are invalidated when the query or document changes.

Characters and Recurring feed a shared case-folded prefix tree. Matching
caches offsets within individual text blocks. Editing a paragraph invalidates
that paragraph. Moving or wrapping a block at a new width can reuse its
relative matches. The Occurrences window processes blocks in short batches
and uses the same matches as underlining and navigation.

Every typed or deleted character completes its own QTextCursor edit block
so model observers, painting and autosave can see the new text immediately.
The next uninterrupted operation of the same kind uses joinPreviousEditBlock
to group native undo commands. Smart punctuation and genre completion occur
inside the same transaction. Autosave reads a snapshot independently.

Shift navigation calculates the same destinations as ordinary Ctrl navigation
and retains QTextCursor's anchor. Vi commands start at the active caret and
recompute each candidate from the same opening position. Enter accepts the
result. Escape restores the prior selection and scroll position. Physical
line motion counts graphemes. Wrapped-row motion uses the current QTextLayout
and horizontal pixel position. Literal character and phrase finds scan only
the blocks they visit. A query containing an actual newline uses the full
manuscript snapshot. An incomplete command never edits the document.

On the Linux/X11 test machine, Xfwm tiled the complete editor from
1050 x 680 to 672 x 990 with the last of 3,371 crumbs on screen. In two
unedited trials, version 2.0 drew the resized manuscript in 18.48 ms and
14.69 ms. The process used 0.02 and 0.03 CPU seconds across the respective
observation windows of 2.15 seconds. In version 1.4 the same window resize
used 1.83-1.90 CPU seconds. Ten characters typed during a separate tile reached
the last crumb on disk through normal live saving. These are Linux software
paint measurements. The resize test also runs natively on FreeBSD and
prints its own results for 3,371 and 25,092 synthetic crumbs.

The model uses each edited range from QTextDocument. A same-line change
reparses that line, and a genre edit revisits affected successor warnings.
A change to physical line numbering reuses the parsed records for unaffected
text. Header lookups use duplicate-aware sorted positions, and genre
completion finds the nearest earlier occurrence. In Generic mode the next confirmed ASCII marker sets the heading level.
A level-one heading on file line one receives the Main Title name and size. An ordinary edit can
change the role of an adjacent paragraph. Changing the first-line mode
reclassifies the manuscript and updates the outline, statistics, status bar,
search labels, and editor formatting. Each manuscript session owns its mode.

Visit and jump history follow live cursor positions. BookmarkAnchors adds
undo destinations and a persistent line reference to each named bookmark.
Opening an unchanged manuscript reads just the bookmark neighborhoods. A
displaced target triggers a shared index of line fingerprints for relocation.

On FreeBSD and Linux, settings live in $XDG_CONFIG_HOME/crumbwriter/settings.ini
or ~/.config/crumbwriter/settings.ini. On Windows and macOS, the editor
stores its INI file in Qt's per-account settings location. The last document
is a local file URI. Local single-instance forwarding uses a user-scoped
connection and a lifetime lock. The system window manager controls geometry
and decorations. The attached F1 reference, Settings and bookmark windows
can stay modeless while the manuscript is open.

### Building and publishing the installers

The Windows and Mac jobs use CMake, Ninja, pkg-config, Qt 6 Widgets and
Network and XML, GLib/GIO, libarchive, Hunspell and a C11/C++17 toolchain. The CMake project
reads its version from src/qt/buildinfo.h, the same source used by About.
From an MSYS2 UCRT64 shell on Windows or a native Mac development shell
with the matching dependencies, use these commands in the repository.

```text
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

The resulting development executable uses the local dependency installation.
For a distributable copy, the platform workflows stage the runtime,
plugins, dictionary, licenses and corresponding sources. Windows uses
Inno Setup. On macOS the build produces native Apple silicon and Intel
copies, combines their executable code into one universal app, signs the
finished bundle locally and places it in a disk image.

Native runner labels, dependency installation and packaging commands
live in .github/workflows/windows.yml and .github/workflows/macos.yml.
The installed-program test runs the packaged executable with --smoke-test.
It opens a real editor window, decodes the icon, reads the embedded license,
checks US spelling, a curly-apostrophe contraction and a real thesaurus lookup, and round-trips a
Unicode-named manuscript with its backup and personal dictionary. The
Windows and Mac checks require the dictionaries shipped inside that package.
FreeBSD package checks exercise clean installation, upgrades, launch, removal and preservation of personal files. The full release workflow builds one Linux Flatpak against the KDE 6.11 SDK. Its test installs the bundle in a fresh account, launches the GUI and opens a second file through desktop activation. It exercises upgrade, removal, content retention and the bundled dictionaries. The Linux native check also builds and runs the editor independently of packaging. The FreeBSD 15-only development target builds only its named test package. [Checks workflow](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/check.yml) · [Flatpak build](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/flatpak/build.sh) · [Flatpak installation test](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/flatpak/test-install.sh)

A full development check generates temporary OpenBSD port metadata for the exact development source. The tracked port stays bound to the published distfile throughout development. To prepare a release, stage the source changes, run `python3 packaging/openbsd/dist.py /tmp/crumbwriter-port-source --update-distinfo`, and commit the updated port Makefile and distinfo together before publication. The release workflow passes `release=true` to the shared checks so they validate the committed release metadata. [Port tool](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/packaging/openbsd/dist.py) · [OpenBSD workflow](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/openbsd.yml) · [Publication](https://github.com/AlfredoLlaquet/crumbwriter/blob/2e1e85d82920cf66d398d7a0b4e84593e95b0a38/.github/workflows/release.yml)

The release source must belong to the working branch or the default branch. The version
comes from buildinfo.h. A versioned release branch or tag selects the commit,
as does a manual run on the working branch or the default branch. An existing tag
must point to that same commit. For a development release, publish and verify
the immutable downloads first, then update the README on the working branch and
fast-forward main to the documentation commit.

Platform checks for different candidates can run concurrently. Publication is serialized, and the publisher verifies the branch still points to the tested commit before drafting and again before making the release public. All required platform jobs must pass before publication. The publishing job
collects their tested installers and matching source archives, computes
SHA256SUMS, and obtains GitHub build attestations for the release packages and the
checksum list. It uploads everything to a draft, checks the uploaded file
digests, and publishes the release. It then verifies GitHub’s immutable
release record and all downloadable packages with gh release verify and
gh release verify-asset. A correction to a published build uses a new version.
The installed editor and ordinary downloads do not require GitHub CLI.

This repository has enabled immutable releases. The repository control is
under GitHub Settings > General > Releases > Enable release immutability.
For a new fork, enabling it before publication protects subsequent releases.
GitHub locks each published release's tag to its source commit and prevents
changes to the attached files. The workflow independently refuses to replace
an existing public release. GitHub's signed build record verifies which
repository and workflow produced a downloaded file, including a copy
acquired elsewhere.

```text
https://docs.github.com/en/code-security/how-tos/secure-your-supply-chain/establish-provenance-and-integrity/prevent-release-changes
```

### Verification

Use make check-core for the parser and storage tests without a display. In a
graphical session, make check runs the core and Qt suites. make check-gui
runs the model, document store, bookmarks, synonym lists, spelling,
navigation, editor, live movement selections, search, window, appearance,
layout, symbol picker, interactive synonyms and resize
tests. The resize test measures a completed paint after typing in a moving
window with recognized aliases on every paragraph and checks the actual text
and caret. The editor, search and Vi tests exercise movement, clipboard and
replacement across folded headings, including undo and terminal headings.
Window tests cover keyboard and mouse synonym choices, cancellation, both
sidebar menus, toolbar spacing and the File menu's blank tab. The native
Wayland test selects from a heading into the next visible paragraph and
checks the saved UTF-8 bytes after replacing the selection. The KDE Plasma
keyboard test confirms both the primary name and an alternative in tiled windows.
It also drives both command prefixes from a real desktop keyboard. Window
tests deliver ordinary keypresses and input-method preedits and commits, and
capture the requested lookup URL locally. Model and editor tests check the
first-line title moving between positions, ordinary blank rows and legacy files.
The installed-package smoke test verifies the embedded symbol
catalog by searching for U+2661.
The layout suite opens two manuscripts under simulated tiling and reopens
a saved floating window after its monitor disappears. It checks that the
width fits the available display and the saved height is recovered.
The same Makefile supports FreeBSD base make and GNU make.

#### Visual checks for controls and windows

Whenever a control or window is added or changed, open it by its usual
keyboard route in both Light and Dark. Inspect its parent window, menus,
and any dialog it opens. Check empty prompts and typed text, selections,
focus, enabled and disabled actions, icons, and the fit of labels at a
narrow window width. Switch back to Follow desktop and check the native
appearance. Include the affected view in the native appearance audit so
the change can be exercised again.

The audit drives the editor with a disposable manuscript. On FreeBSD and
Linux, build it with make tests/qt/test-gui-audit. In an X11 desktop,
these commands capture either just Settings or the full application:

```text
./tests/qt/test-gui-audit --platform-name xcb --output /tmp/cw-settings --view 'settings-*'
./tests/qt/test-gui-audit --platform-name xcb --output /tmp/cw-appearance
```

The CMake target is also called test-gui-audit. Use its executable with
--platform-name windows on Windows and --platform-name cocoa on macOS.
Each theme gets its own PNG images and report.json. The report records
the Qt version, platform, measured contrast, and failed checks. Review
the rendered images as well as the numbers. A readable menu can still
show the wrong symbol, and an offscreen test can miss native painting.

For a new or changed control or window, repeat the focused check on
Windows, macOS, FreeBSD, and Linux. For changes to shared icons,
styles, or palettes, run the full audit on all four. Inspect the main
window, both manuscript modes, the search and panel menus, and every
auxiliary window. The native CI jobs preserve the pictures and reports
as gui-audit artifacts, including available evidence from a failed run.
Correct each defect, repeat its focused check, and rerun the affected
platforms and themes. Before a cross-platform appearance release, review
the four-platform full run on the revision being shipped.

Check the six command icons in Open and Save As, including Forward after
visiting two directories and the selected List View and Details buttons.
File-type artwork comes from the desktop. Inspect ordinary and selected
file rows and verify the filename is readable in each.
Check thin file-type artwork at 100%, 150%, and 200% display scaling.

The full run also captures the main window, sidebar searches, Bookmarks,
and Insert Symbol after returning to Follow desktop. Use --theme desktop
--view main for the main window alone. Compare the sidebar's placeholders
and selection with a stock input field on
the same desktop. A desktop may supply very faint placeholder text.
Check that enabled search prompts reach a contrast ratio of at least
4.5:1 against the painted field, including in the native Mac style.
Keyboard checks include opening the overflow menu in a narrow toolbar
and dismissing a manuscript notice.

The Windows job first exercises the x64 build on Windows Server. A
separate Windows 11 Arm desktop installs the same x64 setup program and
uses its Windows x64 emulation to run the installed editor and the
appearance audit with the packaged Qt libraries. Its gui-audit-windows-11
artifact includes the Windows edition, build, and host architecture.
The Mac jobs use Cocoa on both Apple silicon and Intel. Inspect the title
bar and Mac system menu screenshots alongside the application controls.
In Insert Symbol, check both ends of long arrows and both width markers
on invisible spacing characters. The grid measures the catalog samples
when it opens for the selected font and gives every item the full cell.

Check live movements with t-2 across crumbs, j then j2 followed by
Backspace, q and Q phrase previews with a count and a literal asterisk,
failed commands, input-method characters and physical versus wrapped rows.
Verify that Enter retains the selection, Escape restores its original
anchor and viewport, and intermediate previews stay out of visit history.
Editor and window tests check fixed Shift anchors, run boundaries, undo
across a completed live save,
quoted synonym suggestions, crumb-title history, grouped statistics and the
keyboard path from F10 to the repository link and the offline license in About.

The document-store test drives a Qt event loop during live saves. It checks
Save and Close both before the worker acknowledges an automatic write and
after the saved revision reaches the window. A timed-out check reports its
name, condition, manuscript and recovery paths, current save state and last
storage error.
The Qt suites run independently. The FreeBSD job also exercises the
tiled desktop when a component check fails and retains the failing status.

With both side panels visible, the 2.1 Linux X11 test using Qt 6.8.2
changed the manuscript width between 613 and 383 pixels while typing.
Four runs on the release commit used 20 resizes and keystrokes per
manuscript. The 95th-percentile times to completed paint were 3.8, 4.3,
4.6 and 19.6 ms for 3,371 crumbs, and 5.8, 6.0, 7.5 and 35.9 ms for
25,092 crumbs. The native Wayland check also backspaced through a final
word, waited for autosave, typed a replacement and verified the saved
separator and replacement text.

The spacing test measures from the last wrapped row of one crumb to the
first row of the next. It checks the active accent band and the paper in the gap at
the screen's device scale, including on fractional-scale displays.

The 2.0 release built on FreeBSD 15.1 with Qt 6.11.3. In the native
Plasma 6/Krohnkite test, the window widened from 640 to 1280 pixels while
typing into the last of 3,371 crumbs. Every character reached the saved
file. The same release passed the Linux X11 and Wayland checks.

```text
https://github.com/AlfredoLlaquet/crumbwriter/actions/runs/44833558438
```

For a counting change, compare each valid Qt model record against sed and
wc in the target locale. tests/qt/test-model /path/to/Crumbs.txt prints
one-based line numbers and counts for a supplied manuscript after its model
checks. Use tests/qt/test-model --stats /path/to/Crumbs.txt for whole-file
figures. The manuscript used to verify 2.1 contained 3,371 crumbs and
170,138 words, an average of 50.47. The official sed and wc pipeline also
returned 170,138. Exclude the work-title prefix when checking the first
individual crumb. Exercise supplementary-plane characters, combining marks, alternate
labels, repeated header numbers, compound genres and abbreviated drafts.

For 2.2, the desktop Statistics window showed 3,425 crumbs, 172,723 words
and an average of 50.43 for the supplied manuscript. The independent sed
and wc command returned the same 172,723 words.

Verification for 2.3 compared all 3,425 individual crumb counts with the
native shell rule. All matched, and the whole-file total was 172,723.
The resize test also types into the last of 25,092 generic paragraphs.
The native Wayland check changes a manuscript to Generic mode, searches the
chapter outline from the keyboard, accepts j2 and writes over the selection.

For Generic mode, verify that an unmarked first line stays regular text even
when uppercase or followed by a blank. Mark it with = and compare its outline
rank and larger type with a later Title 1. Check periods and interior blanks.
Add and remove the first-line delimiter and edit either neighbor of a heading.
Try a first-line URL containing // and check that its file opens as Generic.
Check the daily net after deletion, Undo, a same-day reopen and a new local
date. Check that adding a marker makes a title, that interior blanks survive,
and that a nonempty file ends with just one terminator. Check the active/inactive
marker and the final Titles entry under both sorting choices.
Search every panel by keyboard without hiding rows. Exercise bookmark moves,
target deletion, undo/redo, v1 migration and reopening after outside edits.

Use disposable files for typing and storage tests. Check the bytes of
startup backups and UTF-8 output, all supported newline styles, an input
BOM, external edits, a failed write, a new edit arriving during a save and
each pending-close choice. Test bookmark companion writes independently,
including Save As and externally changed JSON.

Test the writing window under actual Plasma/Krohnkite tiling and native
Wayland input. Resize a window while typing in the last crumb of a large
manuscript. Verify the entered text and saved bytes, caret visibility and
centering, current-crumb band and immediate scrolling. A first text paint,
key-to-paint delay and CPU consumed after resizing measure different costs.
The desktop checks live in tests/check-krohnkite.py and tests/check-wayland.py.
The tiling check reads window geometry from X11 and samples the active and
inactive paper colors with tests/sample-x11-paper.c.

Update this manual in the same change as each modification to Crumb Writer.
Update README.md and the in-app shortcut reference when controls, platform
dependencies or build commands change.

### Focused maintenance checks for the 2.6 controls

When a control changes, reproduce its normal keyboard path with the
native GUI audit in light and dark on FreeBSD, Ubuntu, Windows and macOS.
Select the affected views for routine work. Include adjacent focus,
selection and menu states. For changes to shared colors, fonts, menus or
window layout, run the full set. Inspect the rendered views, repair the
underlying control and repeat. Keep the previous native GUI audit procedure
and the desktop-theme checks. The new views are offline-thesaurus and
today-count. Also cover generic-manuscript with markers, the group editor
with its exclusion checkbox, bold occurrence excerpts, and the footer at
full and narrow widths. A fresh package installation must find both English
dictionaries offline. Compare SHA256SUMS and the installer subjects in the
immutable release after the native package lifecycle tests pass.
