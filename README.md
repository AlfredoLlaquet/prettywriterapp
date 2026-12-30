# <a href="data/prettywriter-mascot.png" aria-label="Open the full-size image"><img align="right" src="data/prettywriter-mascot.png" width="150" height="150" alt="" /></a> Pretty Writer™

Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**.

Pretty Writer™ is a desktop word processor for novels, short stories, essays, and other prose. In [**Writing View**](#write-and-save-a-manuscript), you see the titles, italics, pictures, and tables as you work. Choose [**Format → Pretty Text**](#read-the-underlying-pretty-text) to see how Pretty Writer™ saves them. Save a manuscript called Harbor and you get `Harbor.pretty.txt`, a file you can read in any plain text editor.

You can follow a character through a book, find a half-remembered sentence across several drafts, and send your editor a formatted copy. Save on your computer or connect to [Google Drive or Proton Drive](#cloud-storage). Choose **Help → Pretty Writer™ Help** to read this guide offline.

<table><tr><td><a href="https://github.com/AlfredoLlaquet/bsd-first"><img src="data/bsd-first.svg" width="88" alt="BSD first"></a></td><td>This application was built and tested on BSD first to make it run well on as many operating systems as possible.</td></tr></table>

## Contents

- [Install](#install)
  - [Install on FreeBSD](#install-on-freebsd)
  - [Install on OpenBSD](#install-on-openbsd)
  - [Install on Linux](#install-on-linux)
  - [Install on macOS](#install-on-macos)
  - [Install on Windows](#install-on-windows)
- [Update](#update)
  - [Update on FreeBSD](#update-on-freebsd)
  - [Update on OpenBSD](#update-on-openbsd)
  - [Update on Linux](#update-on-linux)
  - [Update on macOS](#update-on-macos)
  - [Update on Windows](#update-on-windows)
- [Uninstall](#uninstall)
- [Write and save a manuscript](#write-and-save-a-manuscript)
- [From a page of notes to a whole book](#from-a-page-of-notes-to-a-whole-book)
- [Find the word you mean](#find-the-word-you-mean)
- [Keep track of the world inside your writing](#keep-track-of-the-world-inside-your-writing)
- [What travels with your document](#what-travels-with-your-document)
- [Cloud Storage](#cloud-storage)
  - [Where to put the connection files](#where-to-put-the-connection-files)
  - [Set up Google Drive](#set-up-google-drive)
  - [Set up Proton Drive](#set-up-proton-drive)
  - [Connect or change folders](#connect-or-change-folders)
  - [Open, save and export](#open-save-and-export)
  - [Work offline and switch computers](#work-offline-and-switch-computers)
  - [Share settings between computers](#share-settings-between-computers)
- [Write your own crumbs](#write-your-own-crumbs)
- [Import and export](#import-and-export)
- [Writing Crumbs in Crumb Mode](#writing-crumbs-in-crumb-mode)
- [Writing Novels and Other Prose in Generic Mode](#writing-novels-and-other-prose-in-generic-mode)
- [Read the underlying Pretty Text](#read-the-underlying-pretty-text)
  - [Editing Pretty Text directly](#editing-pretty-text-directly)
  - [Titles and emphasis](#titles-and-emphasis)
  - [Copy and paste formatted writing](#copy-and-paste-formatted-writing)
  - [Paragraph spacing, tabs, and lists](#paragraph-spacing-tabs-and-lists)
  - [Title spacing](#title-spacing)
  - [Spaces, tabs, and the end of the manuscript](#spaces-tabs-and-the-end-of-the-manuscript)
  - [Smart lists](#smart-lists)
  - [Dividers](#dividers)
  - [Tables](#tables)
  - [Hyperlinks](#hyperlinks)
  - [Images](#images)
  - [Fixed-width blocks](#fixed-width-blocks)
- [How Words Are Counted](#how-words-are-counted)
- [Working with several documents](#working-with-several-documents)
  - [Fit the writing area to your window](#fit-the-writing-area-to-your-window)
- [Writing and navigation](#writing-and-navigation)
  - [Right-click menu](#right-click-menu)
  - [Command Palette](#command-palette)
  - [Keyboard shortcuts](#keyboard-shortcuts)
  - [Insert a Unicode symbol](#insert-a-unicode-symbol)
  - [Arrange panels and columns](#arrange-panels-and-columns)
  - [Live movement selections](#live-movement-selections)
- [Find and replace](#find-and-replace)
- [Characters, Recurring, and spelling](#characters-recurring-and-spelling)
  - [Links, word selection, and dictionaries](#links-word-selection-and-dictionaries)
- [Statistics and daily count](#statistics-and-daily-count)
- [Bookmarks and saves](#bookmarks-and-saves)
- [About the Author](#about-the-author)
- [Nerd Section](#nerd-section)
  - [Source and testing](#source-and-testing)
  - [How the editor works](#how-the-editor-works)
  - [Runtime dependencies and platform support](#runtime-dependencies-and-platform-support)
  - [Plain text file format](#plain-text-file-format)
  - [Reproducing word counts](#reproducing-word-counts)
  - [Build and run from source](#build-and-run-from-source)
    - [Build on FreeBSD](#build-on-freebsd)
    - [Build on OpenBSD](#build-on-openbsd)
    - [Build on Linux](#build-on-linux)
    - [Build on macOS](#build-on-macos)
    - [Build on Windows](#build-on-windows)
  - [Verify a download](#verify-a-download)
  - [License and warranty](#license-and-warranty)
  - [Licenses and credits](#licenses-and-credits)

## Install

Select your system in the first column to read the installation instructions. The last column gives the download link and size of each installer for [Pretty Writer™ 0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0). If you already have Pretty Writer™, see [Update](#update).

| System | Expected compatibility | Download |
| --- | --- | --- |
| [FreeBSD 14.x](#install-on-freebsd) | 14.4 and later releases in the 14.x series, amd64 | [prettywriter-0.11.0-FreeBSD-14-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0-FreeBSD-14-amd64.pkg) (2.7 MB) |
| [FreeBSD 15.x](#install-on-freebsd) | 15.1 and later releases in the 15.x series, amd64 | [prettywriter-0.11.0-FreeBSD-15-amd64.pkg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0-FreeBSD-15-amd64.pkg) (2.7 MB) |
| [OpenBSD](#install-on-openbsd) | 8.0, amd64 | [prettywriter-0.11.0.tgz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0.tgz) (8.1 MB) |
| [Linux](#install-on-linux) | Distributions that can run Flatpak and the KDE 6.11 runtime, x86_64 | [PrettyWriter-0.11.0-Linux-x86_64.flatpak](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/PrettyWriter-0.11.0-Linux-x86_64.flatpak) (8.8 MB) |
| [macOS](#install-on-macos) | macOS 15 or later, Apple silicon or Intel | [PrettyWriter-0.11.0-macOS-Universal.dmg](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/PrettyWriter-0.11.0-macOS-Universal.dmg) (46.5 MB) |
| [Windows](#install-on-windows) | Windows 10 version 1903 or later and Windows 11, x64 | [PrettyWriter-0.11.0-Windows-x64-Setup.exe](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/PrettyWriter-0.11.0-Windows-x64-Setup.exe) (42.4 MB) |

The names **amd64**, **x86_64**, and **x64** all refer to 64-bit Intel and AMD processors. Windows 11 on Arm can also run the x64 program through emulation. The table gives the systems we expect the downloads to work on. You can read [what we tested](#source-and-testing) and [what changed in 0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0).

Before installing, [check the download](#verify-a-download) against the [published checksums](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/SHA256SUMS). Leave the package or installer intact. After installation, open Pretty Writer™ and choose **Help → About Pretty Writer™** to check the version. On a Mac, look in the **Pretty Writer™** application menu. You’re ready to [write and save a manuscript](#write-and-save-a-manuscript).

### Install on FreeBSD

Open a terminal and run `freebsd-version -u` to check the system version and `uname -m` to check the processor. For example, if the answers start with `15.1-RELEASE` and `amd64`, choose the [FreeBSD 15.x package](#install). The two packages use different system libraries.

Open a terminal in the folder where you saved the package. Run **only the command for your FreeBSD version** as root.

**FreeBSD 14.x**

~~~sh
pkg install ./prettywriter-0.11.0-FreeBSD-14-amd64.pkg
~~~

**FreeBSD 15.x**

~~~sh
pkg install ./prettywriter-0.11.0-FreeBSD-15-amd64.pkg
~~~

Review the changes `pkg` proposes before confirming. It installs the libraries, dictionaries, and other programs Pretty Writer™ needs. If a dependency is unavailable, check that your package repository supports your FreeBSD release.

Return to your regular account. Open **Pretty Writer™** from the applications menu or run `prettywriter` in a desktop terminal. To open a particular manuscript, run `prettywriter Harbor.pretty.txt` in the folder that contains it.

### Install on OpenBSD

Download the [OpenBSD 8.0 package](#install) for amd64. We built the binary package from a local port using the OpenBSD ports infrastructure. You can install the `.tgz` directly without installing a ports tree or compiling the program.

**Put the verified package in an otherwise empty folder.** OpenBSD does not sign packages published by this project. The command below tells `pkg_add` to trust packages in the current folder for this operation. It uses your usual OpenBSD mirror for dependencies.

Open a terminal in that folder and run the following command as root.

~~~sh
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add "$PWD/prettywriter-0.11.0.tgz"
~~~

Return to your regular account and run `prettywriter` from a terminal on your graphical desktop.

### Install on Linux

Install **Flatpak** with your distribution’s software manager. [Flatpak’s setup guide](https://flatpak.org/setup/) lists the instructions for each distribution. Save the [Linux bundle](#install) and open a terminal in the folder where you saved it. Run both commands as your regular account.

~~~sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user --bundle ./PrettyWriter-0.11.0-Linux-x86_64.flatpak
~~~

The first command makes Flathub available to your account. The second installs Pretty Writer™ from the downloaded bundle. Flatpak can fetch the shared KDE libraries from Flathub the first time. You can use any desktop. The bundle requests access to your files so the editor can keep backups and companion files beside each manuscript. It uses the network for features such as displaying pictures from web addresses.

Open **Pretty Writer™** from your applications menu or run `flatpak run org.thecrumbs.PrettyWriter`.

### Install on macOS

Open the [universal disk image](#install) in Finder. Drag **Pretty Writer™** onto the **Applications** shortcut in the window that opens. With the keyboard, select **Pretty Writer™**, press **Command+C**, then **Command+Shift+A** to open Applications, and **Command+V** to paste. Eject the disk image and open **Pretty Writer™** from **Applications**.

Apple has not notarized the app. If macOS says it cannot verify the developer, [check the download](#verify-a-download) before deciding whether to open it. After the first attempt, macOS may offer **Open Anyway** under **System Settings → Privacy & Security**. [Apple explains the different warnings.](https://support.apple.com/en-us/102445)

### Install on Windows

Download the [Windows installer](#install). In File Explorer, double-click `PrettyWriter-0.11.0-Windows-x64-Setup.exe`. If Windows reports an unknown publisher, [check the installer](#verify-a-download) before continuing. Setup installs Pretty Writer™ for your Windows account.

Choose whether to add a desktop shortcut and list Pretty Writer™ under **Open with** for text files. Windows keeps your current default text editor. Finish Setup and open **Pretty Writer™** from **Start**.

## Update

Save every open manuscript and quit Pretty Writer™. Keep a separate backup of your [manuscripts and their companion files](#what-travels-with-your-document). Open the [latest Pretty Writer™ release](https://github.com/AlfredoLlaquet/prettywriterapp/releases/latest), check the system requirements, and download the newer file for your computer. [Verify the download](#verify-a-download) against the checksum list from **that same release**.

Keep your current installation in place. After the update, reopen Pretty Writer™ and check the version in **About Pretty Writer™**. On FreeBSD, `pkg info prettywriter` also shows the package revision.

### Update on FreeBSD

Choose the package for the FreeBSD major version you’re running now. Open a terminal in the download folder. As root, type `pkg install ./` followed immediately by the full name of the new `.pkg` file, including any revision after the version number. Press **Enter** and review the proposed upgrade before confirming. The [installation commands](#install-on-freebsd) show the filename pattern for each system.

### Update on OpenBSD

Use the package built for your OpenBSD release and processor. Place the verified `.tgz` in a new, empty folder and open a terminal there. As root, run the following command. The asterisk matches the version number in the downloaded filename. The `-r` option lets `pkg_add` replace the installed package.

~~~sh
env TRUSTED_PKG_PATH="$PWD" PKG_PATH=installpath pkg_add -r "$PWD"/prettywriter-*.tgz
~~~

### Update on Linux

Download the newer `.flatpak` bundle. As the account that installed Pretty Writer™, open a terminal in the download folder. Type `flatpak install --user --bundle ./` followed immediately by the full name of the new bundle and press **Enter**. Flatpak installs the new copy over the old one. A routine update of the shared libraries from Flathub does not fetch the new Pretty Writer™ bundle from GitHub.

### Update on macOS

Open the new `.dmg` in Finder. Drag **Pretty Writer™** to the folder where you installed the previous copy, normally **Applications**. Choose **Replace** when Finder asks. Eject the disk image and open the copy you just installed.

### Update on Windows

Sign in with the Windows account you used for the first installation. In File Explorer, double-click the new file whose name ends in `-Windows-x64-Setup.exe`. Keep the previous installation folder. After Setup finishes, open **Pretty Writer™** from **Start**.

## Uninstall

Before uninstalling, wait for [pending uploads](#work-offline-and-switch-computers) to finish and quit Pretty Writer™. Your manuscripts and their companion files stay in the folders where you saved them.

- **FreeBSD** — Run `pkg delete prettywriter` as root.
- **OpenBSD** — Run `pkg_delete prettywriter` as root.
- **Linux** — Run `flatpak uninstall --user org.thecrumbs.PrettyWriter` in a terminal as the account that installed the bundle.
- **macOS** — Move **Pretty Writer™** from **Applications** to the Trash.
- **Windows** — In **Settings → Apps**, open **Installed apps** on Windows 11 or **Apps & features** on Windows 10. Select **Pretty Writer™** and choose **Uninstall**.

## Write and save a manuscript

Choose **File → New File** to open a blank tab. Type a paragraph. Press <kbd data-command="paragraph-break">Enter</kbd> for the next one. Long lines wrap as you type.

To give a chapter a title, type the title on a line of its own. Leave the caret (the point where your next character will appear) on that line and choose **Title 1** from the **Style** list. Click the title in the **Titles** panel to return to the chapter.

Press <kbd data-command="save">Ctrl+S</kbd> to name and save your manuscript. If you’ve [connected a drive](#cloud-storage), choose where to save. On this computer, choose a folder. On the drive, Pretty Writer™ uses your manuscript folder. Enter a name such as `Harbor.v2`. The first **Save** and **Save As** keep the periods in the name and add `.pretty.txt` just once. To resume work, choose **File → Open…** and select `Harbor.v2.pretty.txt`. If you open an older manuscript through **All files**, **Save** keeps its existing name.

If a local manuscript is already open in another window, **File → Open…** brings that window and its tab to the front. You can start typing there as soon as the dialog closes. Both windows keep their other tabs.

By default, Pretty Writer™ [saves as you type](#bookmarks-and-saves), about five minutes after your first unsaved change. To work on a second draft while keeping the first, choose **File → Save As…** and give the draft a new name **before** you start revising.

The status bar shows the mode. New manuscripts start in **Generic mode**. A `//` on the first line, outside a web address, switches the manuscript to [Crumb mode](#writing-crumbs-in-crumb-mode). Removing the separator switches it back.

The guide on GitHub shows the default shortcuts. In **Help → Pretty Writer™ Help**, the keys shown for each command follow your assignments. Press <kbd data-command="keyboard-shortcuts">F1</kbd> to [view or change your shortcuts](#keyboard-shortcuts).

## From a page of notes to a whole book

A page of notes needs no special setup. As the notes grow into a book, give the book a **Main Title**, each chapter a **Title 1**, and sections within a chapter a **Title 2**. In the **Titles** panel, you can collapse a chapter to hide its section titles without hiding a word of the manuscript.

Use the **B** and *I* checkboxes between **Font** and **Style** to emphasize individual words, even in a title. Select *borrowed* and press <kbd data-command="italics">Ctrl+K</kbd> for italics, or select a name and press <kbd data-command="bold">Ctrl+B</kbd> for bold. With nothing selected, either checkbox sets the style for what you type next. [Titles and emphasis](#titles-and-emphasis)

## Find the word you mean

To check a spelling, put the caret on a flagged word and press <kbd data-command="correct-word-at-caret">Ctrl+.</kbd>. To find a better word, press <kbd data-command="offline-thesaurus">F7</kbd>. The offline thesaurus groups alternatives by meaning. Choose one and press <kbd data-command="thesaurusReplace">Enter</kbd> to put it in the sentence.

For a second opinion, select a phrase or put the caret on a word. Press <kbd data-command="dictionary">Ctrl+Shift+L, D</kbd> for a definition, <kbd data-command="dictionary-synonyms">Ctrl+Shift+L, S</kbd> for synonyms in the dictionary entry, or <kbd data-command="thesaurus">Ctrl+Shift+L, T</kbd> for the thesaurus. A comma between steps means to release the first keys before pressing the next one. These commands send the selected words to Merriam-Webster and open the result in your browser. [More about lookups and word selection](#links-word-selection-and-dictionaries)

## Keep track of the world inside your writing

Chapter one introduces *Mara Vale*. By chapter eight she’s *the night clerk*. In chapter sixteen you need to know whether she ever returned the key.

In [Characters](#characters-recurring-and-spelling), enter `Mara Vale, the night clerk` as one entry. Put the caret on either name and press <kbd data-command="previous-mention">F6</kbd> to go back to the last mention of Mara under either name. Press <kbd data-command="go-back">Alt+Left</kbd> to return to the sentence you were writing.

Use **Recurring** for the key. If you enter `the spare key, the brass key` together, a search from that entry finds both descriptions. Places, organizations, and ideas work the same way. In a technical manual, one entry might read `emergency stop, E-stop`. Both lists can underline names and suggest their endings as you type.

Use **Visit History** to return to a paragraph you visited a few minutes ago. To leave yourself a question for next month, add a [bookmark](#bookmarks-and-saves) in the category *Revision* and name it *Who gave Mara the key?* The bookmark follows the passage as you revise the preceding chapters.

## What travels with your document

Your writing is in one manuscript. Pretty Writer™ keeps your lists, bookmarks, and dictionary in up to four optional files beside it. Here’s what you might find in the folder where you saved `Harbor.v2`.

| Filename | What it keeps |
| --- | --- |
| `Harbor.v2.pretty.txt` | Your manuscript, including titles, emphasis, tables, image references, and links |
| `Harbor.v2.pretty.characters.txt` | People and the names they go by, one group per line |
| `Harbor.v2.pretty.recurring.txt` | Recurring subjects and their alternate names, one group per line |
| `Harbor.v2.pretty.bookmarks.json` | Categories, names, and clues that locate bookmarked passages |
| `Harbor.v2.pretty.dictionary.txt` | Words to accept in this manuscript, one per line |

For someone who just wants to read the text, send `Harbor.v2.pretty.txt`. For a move or a backup, include all the companion files you have. **Save As** copies the companion data under the new manuscript name.

**Before replacing a local manuscript**, check the folder and the full name in the confirmation. If the new name already has companion files or an unfinished save, Pretty Writer™ lists the files and suggests an unused name. Accept the suggestion, enter a different name, or cancel. This keeps another manuscript’s lists, bookmarks, and dictionary out of your copy. **Save As** also suggests a new name if you select a symbolic link to a file. The link and the manuscript it points to can have different sets of companion files.

**Pictures and linked files need separate attention.** The manuscript stores their addresses. If a picture is at `images/Harbor at dawn.jpg`, copy the `images` folder alongside the manuscript. If you [imported pictures from Word or OpenDocument](#import-and-export), back up the `.images` folder next to the original document. On another computer, the full paths to those pictures may have changed. Open the manuscript and use **Edit Image…** on any missing picture to locate it again.

Pretty Writer™ keeps your preferences in your account’s `settings.ini` on this computer. You can also [share settings between computers](#share-settings-between-computers).

## Cloud Storage

You can use Pretty Writer™ entirely on your computer. To work on a manuscript from several computers, connect each one to the same folder on **Google Drive** or **Proton Drive**. You can connect to one provider at a time. On OpenBSD, Google Drive is available and Proton Drive is dimmed.

### Where to put the connection files

Windows Setup creates the `tools` folder during installation and upgrades. On every system, open Pretty Writer™ once after installing or updating it. The editor creates the folder for your account if it’s missing and leaves your existing tools in place. You need only the file for your chosen provider. The `~` stands for your home folder.

| System | Folder |
| --- | --- |
| FreeBSD, OpenBSD, or Linux without Flatpak | `~/.local/share/prettywriter/tools` |
| Linux with Flatpak | `~/.var/app/org.thecrumbs.PrettyWriter/data/prettywriter/tools` |
| macOS | `~/Library/Application Support/prettywriter/tools` |
| Windows | `%LOCALAPPDATA%\prettywriter\tools` |

If you set `XDG_DATA_HOME` on BSD or Linux without Flatpak, use `$XDG_DATA_HOME/prettywriter/tools`. Keep the folder private. Only your account should be able to change the programs Pretty Writer™ runs to sign you in.

### Set up Google Drive

Pretty Writer™ comes without shared Google credentials. To connect directly, create a desktop application in your own Google Cloud project. **Google grants access to all the files in your Drive**, including permission to edit and delete them. The manuscript folder you choose in Pretty Writer™ limits where the editor works. Google’s permission covers the whole drive.

1. Open the [Google Cloud console](https://console.cloud.google.com/) and create or select a project. In **APIs & Services → Library**, find **Google Drive API** and choose **Enable**.
2. Open **Google Auth Platform → Branding**. If prompted, choose **Get started**, enter a name you’ll recognize at sign-in and supply your email address. For a personal Google account, choose **External**. Under **Audience**, add your Google account to **Test users** while the project is in **Testing**.
3. Under **Data Access**, choose **Add or remove scopes**. Select `https://www.googleapis.com/auth/drive` and save the change.
4. Under **Clients**, choose **Create client**. Select **Desktop app**, give the client a name and choose **Create**. Download the JSON file when Google offers it. Rename the download `google-client.json` and put it in your [tools folder](#where-to-put-the-connection-files). Keep the file there.
5. [Connect in Pretty Writer™](#connect-or-change-folders). Review the project name and permissions in your browser. For an external project in **Testing**, [Google’s permission to renew the sign-in expires after seven days](https://developers.google.com/identity/protocols/oauth2#expiration). Disconnect and connect again to sign in.

See [Google’s desktop setup guide](https://developers.google.com/workspace/drive/api/quickstart/python) for the console steps. You can stop after downloading the credentials. Pretty Writer™ handles the connection.

Without `google-client.json`, Pretty Writer™ can try an installed copy of `rclone`. That option uses a separate sign-in and relies on [rclone’s shared Google client, which is being retired](https://rclone.org/drive/#making-your-own-client-id). If sign-in fails, use the direct setup above.

### Set up Proton Drive

Download [Proton Drive CLI 0.9.0](https://proton.me/download/drive/cli/index.html) for your system and processor. The CLI is the program Pretty Writer™ runs to transfer files. Put `proton-drive` in your [tools folder](#where-to-put-the-connection-files), or `proton-drive.exe` on Windows. On FreeBSD, Linux and macOS, open a terminal in that folder and run `chmod u+x proton-drive`.

Pretty Writer™ also looks for installed programs in the folders on its `PATH` and, on Unix systems, in `/usr/local/bin` and `/opt/homebrew/bin`. For Flatpak, use the tools folder in the table. The program must be able to run inside the Flatpak sandbox.

[Connect in Pretty Writer™](#connect-or-change-folders). Pretty Writer™ uses the account already signed in through Proton Drive CLI or asks you to sign in through your browser. Allow the program to access your unlocked credential store so it can reconnect. [Proton’s setup guide](https://developer.proton.me/drive-cli/guides/get-started) covers macOS Keychain, Windows Credential Manager and Linux keyrings such as GNOME Keyring and KWallet. On Linux, the desktop’s Secret Service must be available to the program. Proton publishes FreeBSD downloads for amd64 and arm64.

**FreeBSD.** The default sign-in method needs `libsecret` and an unlocked desktop service that stores passwords. If your desktop already provides the Secret Service interface, install `libsecret` as root. Otherwise, one combination we checked on FreeBSD 15.1 amd64 is `pkg install libsecret gnome-keyring`. Sign in to your desktop and unlock the keyring before connecting.

If you already use `pass`, the alternative is to start Pretty Writer™ with `env PROTON_DRIVE_CREDENTIALS_STORE=pass prettywriter`. The FreeBSD packages are `password-store` and `gnupg`. Initialize your password store first. Use the same environment setting whenever you run `proton-drive` separately.

We verified that Proton Drive CLI 0.9.0 could look for an account with either method on FreeBSD 15.1 amd64. Both password stores retrieved a test entry after a full shutdown and restart. We haven’t tested whether a real Proton account stays signed in.

### Connect or change folders

1. Open **Settings → Cloud Storage** and choose a **Storage provider**.
2. In **Manuscript folder**, keep `Pretty Writer` or type a path such as `Writing/Novels`. Start inside **My Drive** on Google Drive or **My files** on Proton Drive. Pretty Writer™ checks the folder when you choose **Connect…**.
3. Choose **Connect…** and complete any sign-in request. If the folder is missing, Pretty Writer™ asks before creating it. Check **Connection details** for the status, account, available storage when reported and last successful connection.

Pretty Writer™ reconnects at startup. To change the provider or folder, wait for uploads to finish, choose **Disconnect**, make the change and connect again. **Disconnect** stops Pretty Writer™ from reconnecting automatically. Your files stay on the drive and your provider may still have an active session.

Google sign-in tokens are stored in the `google-session` folder beside `tools`. Keep that folder private. To revoke access, remove the connection in [your Google Account](https://myaccount.google.com/connections). To sign out of Proton Drive CLI, run `proton-drive auth logout` using the same program and account. Signing out affects other uses of that CLI session.

### Open, save and export

Once connected, choose **This computer** or the name of your drive when you open a manuscript, save an untitled manuscript for the first time, choose **Save As…** or export a copy. **Import…** always uses this computer.

- **Open…** lists the `.pretty.txt` manuscripts in your cloud folder. If the manuscript is already open, Pretty Writer™ takes you to its tab, even in another window. Otherwise, the editor downloads the manuscript, its companion files and its pictures. **Reopen Closed Tab** and **Restore open windows and tabs at startup** use the same rules.
- **Save** updates a named manuscript where it already lives. You won’t be asked to choose a location or repeat the name. Automatic saves use the same location.
- **Save As…** lets you move your work between the computer and the drive. Enter a name for the new copy. Your next save updates that copy. The original stays where it was.
- **Export…** asks for a filename and format. Your next save still updates the manuscript.

When a name you enter is already in use on the drive, **Choose Another Name…** lets you keep both copies. **Cancel** leaves the existing files alone. **Replace** overwrites the destination. **Replacing a manuscript also replaces its [companion files](#what-travels-with-your-document)** and removes old companions the new manuscript doesn’t have. For example, replacing a bookmarked manuscript with one that has no bookmarks removes the old bookmarks. Choose a different name if the destination is open, waiting to upload or appears more than once in the folder.

### Work offline and switch computers

**Use one computer at a time.** Your manuscript lives on the drive. Pretty Writer™ assumes you’re the only person editing it. Saving can overwrite changes made elsewhere. Before switching computers, close the manuscript and let Pretty Writer™ finish uploading. If you quit the editor, wait for the closing window to disappear.

**While a manuscript opens**, a progress window names the manuscript and the drive. You can resume working when the window closes. **Cancel** stops the opening and leaves your other tabs alone. When Pretty Writer™ restores a workspace, the same window shows how many cloud manuscripts remain. Cancel skips the remaining cloud manuscripts. Local tabs still open.

**If you reopen a tab while its last save is uploading**, the window shows the upload first, then the download. Cancel stops the wait and lets the upload finish. If the drive hasn’t confirmed the save, Pretty Writer™ tells you where to find your edits before you decide whether to open the drive copy.

**While you write**, saves, backups and exports can continue in the background. The message at the bottom of the window tells you what Pretty Writer™ is uploading. Look for **Saved** and the name of the drive to confirm a save. If you change only the text, the editor sends only the manuscript. It can reuse the identifiers for your folder and files the next time you start Pretty Writer™.

**Cloud details…** shows the drive, folder, filename, temporary location on this computer and any transfer problem. **Open Temporary Folder** takes you to the files the editor is using. Leave them in place while you work. Pretty Writer™ removes them after you close the manuscript and the transfers finish.

**If the connection drops**, you can keep writing in an open tab. Pretty Writer™ retries the upload while the tab is open. If the editor can’t reach the drive when you choose **Open…**, it can offer to return to a tab you already have open. That tab may be out of date. Use **Save As… → This computer** to save a separate copy yourself.

**To check what’s on the drive**, choose **Cloud details… → Compare with Drive…**. The drive text appears on the left and your current text on the right. The comparison covers text only. **File → Save As…** with a different name keeps both versions.

**When you quit**, a window shows what Pretty Writer™ is finishing, where, how many operations remain and how long you’ve been waiting. There’s nothing to click. The editor closes automatically after the work finishes. A slow upload has no time limit.

**If the drive cannot accept your edits**, Pretty Writer™ saves an ordinary copy of the manuscript, its companion files and its pictures together in a new folder under **Documents** or, if necessary, your home folder. Open the `.pretty.txt` manuscript there like any other local manuscript. The editor reports the exact location. If the failure occurs as you quit, the editor asks your file manager to show the folder and repeats the message the next time you start Pretty Writer™. If neither folder works, the message tells you where the temporary files remain.

**Pictures.** When you save a manuscript to the drive, Pretty Writer™ copies the local pictures it uses into the manuscript folder under names beginning with `pw-image-`. Keep those files with the manuscript. Several manuscripts can use the same picture. A missing or unreadable local picture can prevent a save. Web addresses and links to other documents remain links. An export that references separate pictures still needs those pictures.

**After an upgrade or an interrupted session**, Pretty Writer™ checks earlier working folders against the original drive. It removes duplicates after comparing the contents. If there’s a difference, it saves the group separately under **Recovered by Pretty Writer** in your manuscript folder on the drive. It downloads the recovered files again to check them before removing the old folder. Your current drive manuscript stays in place. If the editor can’t verify the account or the recovered files, it saves ordinary files in Documents or your home folder and tells you where. It leaves unfamiliar folders and files alone.

### Share settings between computers

Turn on **Save my settings to the cloud** in **Settings → Cloud Storage** on each computer. The option starts off. Close Settings and the Keyboard Shortcuts window so Pretty Writer™ can apply changes. The first computer creates `Pretty Writer Settings.json` in the manuscript folder. If the file already exists when you first turn sharing on, Pretty Writer™ uses the settings from the drive.

Shared settings include keyboard shortcuts, favorite symbols, font choices, theme, spacing, spelling and typing preferences, both [automatic save intervals](#bookmarks-and-saves) and the backup preference. Install the same fonts on each computer to get the same appearance.

Each computer keeps its own connection details, folder and file identifiers, window and panel layout, writing area width, startup choices, open tabs, drafts, local paths, recent activity and daily counts. Pretty Writer™ stores the identifiers in the local `settings.ini`. The identifiers let the editor find the files on the drive. They contain no manuscript text or pictures.

## Write your own crumbs

A crumb can be a story, a poem, a joke, or an observation that takes a single sentence to say everything it has to say. Alfredo Llaquet-Alsina created the form and encourages everyone to write crumbs of their own.

Start a new manuscript and type the name of your collection followed by `//`. Press <kbd data-command="new-crumb">Ctrl+N</kbd>. Pretty Writer™ adds `Crumb 1: :` on the same line and puts the caret where the body begins. You can put a title between the colons and replace `Crumb` with a label of your own.

Each piece takes one line in the file, however many lines it fills on screen. The **Genres** panel keeps track of series within the collection. Your eighteenth haiku can be crumb 250. [How to number crumbs and continue a series](#writing-crumbs-in-crumb-mode)

[Read Alfredo’s first crumb](https://www.thecrumbs.org/Reader/?crumb=1) in the Crumb Reader at TheCrumbs.org. You can search the collection, mark favorites, and share a link to any piece.

In Pretty Writer™, click **Read Alfredo Llaquet-Alsina’s Crumbs at TheCrumbs.org** at the bottom of the window, or press **Tab** until you reach the link and then **Enter**. When the window is narrow or the status bar needs the space for a message or movement command, use **Help → Open TheCrumbs.org**.

## Import and export

**File → Import…** opens an editable copy in a new, untitled tab. Choose the document you want to convert. Review the copy and use **File → Save** to give it a new name. The original stays where it was, unchanged.

You can import Word documents (`.docx`), OpenDocument text (`.odt`), web pages (`.html` or `.htm`), Markdown, Rich Text Format (`.rtf`), PDF, plain text, and fixed-width text.

- **Formatted documents.** Pretty Writer™ can preserve paragraphs, heading levels, bold and italic text, lists, and editable table cells when the document identifies them.
- **PDF.** Pretty Writer™ extracts text. Check the reading order, especially on pages with several columns. If the pages are scans with no selectable text, use optical character recognition (OCR) to turn the pictures of the words into text before importing.
- **Crumb Writer 4.1.3.** Keep the original manuscript and its companion files together. Choose **Crumb Writer** as the file type in **File → Import…** so Pretty Writer™ recognizes the old formatting and brings along names, bookmarks, and dictionary entries. Check the import summary for missing files or conversion warnings. Save the copy under the suggested new name, such as `Harbor.draft.pretty.txt` for `Harbor.draft.txt`. The originals stay intact.

**Pictures in Word and OpenDocument files.** When you import `Harbor.docx` or `Harbor.odt`, Pretty Writer™ saves the embedded pictures in `Harbor.images` beside the original document. The new manuscript records the full path to each picture. **Keep the picture folder in place**, even if you save the manuscript elsewhere. Include the folder in your backups. Pictures that were only linked still need their original files or web addresses.

If Pretty Writer™ can’t save a picture, it keeps the text and shows a placeholder. Copy the intact Word or OpenDocument original to a folder where you can create files and import it again. The same procedure can recover a picture that went missing or changed when you imported the document with version 0.7.0. Keep any edits you’ve made since that import in a separate manuscript.

**Opening an existing text file.** In **File → Open…**, choose **All files** to see names that don’t end in `.pretty.txt`. For these files, Pretty Writer™ may ask **Open or import?** if most lines of prose break near the same width, the text uses a different character encoding, or the contents indicate another document format.

- **Import…** converts the document in a new tab. For plain text, you can preview the result first.
- **Open as text** keeps the original line breaks and opens the original file for editing. **After you edit the text, even an automatic save rewrites the original file in UTF-8.** Choose **Import…** if you need to keep the old encoding.
- **Cancel** returns you to the current manuscript.

**Checking the text preview.** The **Encoding** setting tells Pretty Writer™ how to interpret the characters in a text file. If `Café` looks like `CafÃ©`, try another encoding and check the accents and punctuation in **Preview**.

For a text file written in the classic Macintosh Roman encoding, choose **MacRoman**. Pretty Writer™ uses the same character table for the preview, **Open as text**, **Import…**, and both text exports. You can also type the name of another encoding your system supports in the **Encoding** box.

Select **Join lines of wrapped prose** if the old program broke each paragraph into lines of a fixed width. Pretty Writer™ joins consecutive lines of prose. It keeps the line breaks around blank lines, marked headings, dividers, list items, crumbs, Pretty Text tables, and fixed-width blocks. Clear the box to keep deliberate line breaks in verse. Check the preview even if the box was already selected.

An underline of at least three matching strokes, about as wide as the words above it, can turn those words into a title. For example, `Harbor` above `======` becomes a Main Title. A row of hyphens gives you Title 1.

**File → Export…** writes a separate copy for another program or a reader. Choose the format and a filename distinct from your open manuscripts. Use **Save** to keep working on the manuscript and its companion files.

Choose **Word document** and enter `Plan.v2` to create `Plan.v2.docx`. If you enter `Plan.pdf` with Word selected, Pretty Writer™ suggests `Plan.docx`. You can accept the suggestion, edit the name, or cancel. To create a PDF, choose **PDF document** in the format list. HTML accepts `.html` and `.htm`, Markdown accepts `.md` and `.markdown`, and both text formats use `.txt`.

Word, OpenDocument, HTML, and PDF exports preserve your writing font and size, title font and levels, emphasis, dividers, named links, and pictures. You get the same formatting from either view. Keep the pictures available during export. HTML refers to the picture files. Word, OpenDocument, and PDF can include the pictures themselves.

PDF copies use dark text on white paper even when you write in Dark mode. If text copied from an older PDF repeats a line at a page break, export the manuscript again with version 0.11.0. The pictures keep their colors. If you set a picture’s width to 50% in your manuscript, the OpenDocument copy shows the picture at half the width between the page margins or half the available width inside its table cell. The height adjusts to keep the picture’s proportions.

In PDF and OpenDocument copies, a table immediately after a wrapped picture starts below the picture. A picture alone in a paragraph keeps its alignment and occupies its own line in the copy. Your manuscript keeps the wrapping option you chose.

**Which settings travel with the copy?** Word, OpenDocument, HTML, and PDF keep the heights you chose for blank lines before titles, after titles, and between ordinary paragraphs. Fixed-width blocks use the **Pretty Text font** and **Pretty Text size** in Word, OpenDocument, and PDF. HTML specifies the font and leaves the size to the browser.

The writing area width, the gap around wrapped pictures, the extra paragraph margin, and the tab stops affect only the editor. The program you use to read an exported text file decides where the tabs line up. Turning smart lists or smart punctuation on or off affects future edits and leaves existing text alone.

To see the same fonts in an editable copy, install those fonts on the computer where you’ll open it. If a font won’t allow Pretty Writer™ to include it in a PDF, change the writing font under **Settings → Writing** or the title font under **Settings → Generic mode**.

**Markdown links and pictures.** A link to a title or paragraph in your manuscript uses an HTML anchor in the Markdown copy. For example, a link to the second heading named *Notes* goes to that heading even if the first one has the same wording. A reader that removes HTML anchors may display the link without taking you to the passage. If you plan to import the copy back into Pretty Writer™, leave the anchors and their `data-pretty-address` values intact. Pretty Writer™ uses them to restore links within the manuscript.

If Pretty Writer™ can’t find a passage, the copy keeps the words you linked. Check the export notice. If a summary window opens, choose **Show Details** to see the warnings. Correct the addresses in the manuscript and export again.

A Markdown copy stores the address of each picture. Suppose `Pier.png` sits beside your manuscript and you export `Harbor.md` to a subfolder called `Copies`. The picture address in `Harbor.md` is `../Pier.png`, which points one folder up. **To share the copy, send both the picture and the Markdown document, keeping them in the same relative locations.** The same rule applies to pictures from an imported document’s `.images` folder. A space in a filename such as `deck view.png` is fine. If a picture is on another drive, the copy may need its full file address. Change that address when moving the picture. Pictures on the web keep their web addresses.

| Table export | What you get |
| --- | --- |
| Word (DOCX), OpenDocument (ODT), HTML | A table with editable cells, the selected borders, and proportional column widths. If you edit the cells in another program, you can import the revised document. |
| PDF | A printable grid fitted to the page, with selectable cell text. |
| Markdown | A code block that displays the Pretty Text grid in a fixed-width font. |
| Plain text, fixed-width text | The grid as text, including the spaces that align the columns and the characters that draw the borders. Use UTF-8 for all four border styles. |

In a plain text export, a named link becomes its label followed by the address in parentheses. A picture becomes its address in square brackets. Choose **UTF-8** unless the receiving program needs a different encoding. If the chosen encoding can’t represent a character, the export stops before replacing the destination file.

**Fixed-width text** breaks prose into lines of up to 80 columns by default. Change **Columns** to set a different width. In ordinary prose, a single space after a period expands to two. Tables keep their own widths and punctuation. Fixed-width blocks keep the lines you wrote.

## Writing Crumbs in Crumb Mode

Type the collection title on the first line and add `//` immediately after it. Press <kbd data-command="new-crumb">Ctrl+N</kbd> to start the first piece on that same line. Replace the default label `Crumb` with your own if you like. Pretty Writer™ reuses the label on the next piece.

Each crumb takes one line in the file. The first colon ends the **header** (a label, a space, and a number). The second ends the **title**. The **body** follows and can contain more colons. Keep both colons even if you leave the title, the body, or both empty. Start at 1 so that crumb 200 occupies line 200.

In this example, the collection is *Cranolos - Manolo’s Crumbs* and the label is `Cranolo`.

~~~text
Cranolos - Manolo’s Crumbs//Cranolo 1: The Inspector: A goose audits the moon for bumps.
Cranolo 2: Night Audit #1: The tide submits its receipts.
Cranolo 3: Night Audit #2: One receipt smells of salt.
~~~

**Cranolo 3** is the third piece in the collection and **Night Audit #2** is the second in its series. Pretty Writer™ calls a numbered series a *genre*.

- To add a crumb with a blank title, press <kbd data-command="new-crumb">Ctrl+N</kbd>. The caret lands at the start of the body. Move back to the space between the colons to add a title.
- To continue a series as you type, enter `Night Audit #` in the title. Pretty Writer™ supplies the next number after the nearest earlier *Night Audit*.
- To add a new *Night Audit* at the end of the collection, press <kbd data-command="search-genres">Ctrl+Shift+4</kbd>, type part of the genre name, and press <kbd data-command="append-genre">Enter</kbd> when the name is highlighted. Pretty Writer™ fills in the header and title so you can start writing the body.

If a header number differs from its line number or a genre number falls out of sequence, the digits appear in bold red. Press <kbd data-command="next-numbering-warning">F4</kbd> to go to the next numbering warning.

On screen, the header is italic, the title is bold, and the body uses your writing font. <kbd data-command="nextTitle">Alt+Down</kbd> and <kbd data-command="previousTitle">Alt+Up</kbd> move forward and back between titles and bodies. <kbd data-command="next-paragraph">Ctrl+Down</kbd> moves to the next nonblank crumb.

The **Words** row in the navigation panel [counts the header, title, and body](#how-words-are-counted). It leaves out the collection title. The count turns bold red at 121 words, or at 35 for a crumb in the *Onslaught* series. You can keep writing at any length.

Press <kbd data-command="copy-crumb">Ctrl+Q</kbd> to copy the current crumb. The copy leaves out the line break and, for the first crumb, the collection title. In Generic mode the same shortcut copies the current paragraph. In Crumb mode, <kbd data-command="copy-lowercase-header">Ctrl+1</kbd> copies just the lowercase header. For example, the header `Bóci 1` becomes `bóci 1`. Both commands leave your caret and selection in place. A message beside the caret tells you what you copied and disappears after about two seconds. If there is no crumb or header to copy, your clipboard stays as it was.

When you use **Copy crumb** in Writing View, the clipboard holds two versions of an illustrated crumb. Paste into Writing View and the picture reference travels with the words. Paste into a plain text editor and a single `●` marks the picture’s place. To copy the full reference as text, switch to Pretty Text first.

**Visit History** adds each new piece as soon as you start it. The entry changes as you type the title. Two pieces with the same title still have separate entries.

For a published example, compare [the first line of Alfredo Llaquet-Alsina’s Crumbs.txt](https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Crumbs.txt#L1) with [*The Game* in the Crumb Reader](https://www.thecrumbs.org/Reader/?crumb=1). [Crumb Reader source code](https://github.com/AlfredoLlaquet/Alfredo_Llaquet-Alsina_Crumbs/blob/main/Reader/core.js)

## Writing Novels and Other Prose in Generic Mode

In Generic mode, each ordinary paragraph occupies one line in the file. Let the words wrap as you type. If you resize the window, the lines on screen change and your paragraphs stay intact.

Press <kbd data-command="paragraph-break">Enter</kbd> once at the end of a paragraph. By default, Pretty Writer™ leaves a blank line before the next paragraph. For a novel where a blank line means a change of scene, clear **Settings → Generic mode → Auto blank line after paragraph**. You can then press Enter twice where the scene changes.

To find a chapter in a long manuscript, press <kbd data-command="search-genres">Ctrl+Shift+4</kbd> and type part of its title. Press <kbd data-command="open-title">Enter</kbd> to go to the highlighted title. Use <kbd data-command="change-genre-order">Shift+F7</kbd> to switch between the [outline](#from-a-page-of-notes-to-a-whole-book) in manuscript order and an alphabetical list.

## Read the underlying Pretty Text

Choose **Format → Pretty Text** to see the characters that make up your manuscript, including its formatting marks. This is the *source* you’ll see in a plain text editor after you save. Pretty Writer™ also shows changes you haven’t saved yet.

In Writing View, the first two lines below are titles. In the next two, **red** is bold, *quiet* is italic, and **the harbor** is a link.

~~~text
━ Harbor ━
─ The crossing ─
She opened the ◂red▸ case in the ◃quiet▹ cabin.
Read about ◖the harbor◗ (harbor.html).
~~~

In Writing View, moving the caret from the start of **red** to the end of the word takes three presses of the right arrow. The triangles that make the word bold take up no space. To see or select the triangles themselves, switch to Pretty Text. In a fixed-width block, every triangle, backslash, and space in the body appears exactly as you typed it.

To write a formatting symbol as ordinary text, type or paste it in Writing View. For example, you can write `◂word▸` with the triangles visible. Pretty Writer™ puts a backslash before each reserved symbol in the source to tell the editor to display that symbol. So `A━B` becomes `A\━B` in Pretty Text. Your own backslashes stay in place. Quotation marks such as `« »` and em dashes are ordinary punctuation.

Copy from Writing View into a plain text editor to get the visible words and symbols. Copy from Pretty Text to include the formatting marks and backslashes.

### Editing Pretty Text directly

Press <kbd data-command="switchManuscriptView">Ctrl+Shift+F9</kbd> to switch between Writing View and Pretty Text. In **Format**, a check mark identifies the current view. Your shortcut appears beside the other view. Choosing either view name switches views, even if you choose the checked one.

Pretty Text opens read-only. You can select, copy, and search the source. To change it, choose **Format → Edit Pretty Text**. Your edits change the same manuscript you see in Writing View. They’re subject to the same [automatic saves](#bookmarks-and-saves).

In this view, Enter inserts one line break at the caret, even in a title, a list, or a blank line. Tabs and spaces on either side stay as you wrote them. Pretty Writer™ suspends list continuation and smart punctuation. Choose **Format → Done Editing** to make Pretty Text read-only again.

Switch back to Writing View to continue writing where you left off. Even an unfinished link stays in the manuscript. If the caret was inside a hidden mark, Writing View places it at the nearest visible position. Switch straight back to Pretty Text to return to the exact position among the marks. Switching views leaves your Undo history intact.

Under **Settings → Writing**, **Pretty Text font** and **Pretty Text size (points)** control how the source looks on screen. The default size is 12 points. The default font is DejaVu Sans Mono on BSD and Linux, Cascadia Mono on Windows, and Menlo on macOS. If the font is missing, Pretty Writer™ uses the system’s fixed-width font.

The [Pretty Text v2 reference](docs/Pretty-Text-Format.txt) gives examples you can copy and identifies each mark by name and Unicode number. Open it offline with **Help → Pretty Text Format Specification**. Each example appears in a fixed-width block. Select **Show Pretty Text source** to see or copy the complete specification, including the lines that mark the start and end of each example.

### Titles and emphasis

In Generic mode, place the caret in the paragraph you want to format. Choose a style on the toolbar or under **Format → Style**. The toolbar’s **Style** list shows the current paragraph style. Open the list to see the shortcut for each of the five numbered titles, **Main Title** (<kbd data-command="main-title">Ctrl+Shift+K, M</kbd>), and **Regular Text** (<kbd data-command="regular-text">Ctrl+Shift+K, 0</kbd>).

**Main Title** uses the largest type. You can use it more than once. In the **Titles** outline it shares the top level with **Title 1**.

By default, all six title styles use your writing font. To choose another typeface for them, open **Settings → Generic mode** and check **Use a different font for titles**. The first time you check the box, **Title font** shows your writing font. Choose a font and press **Apply** to see the change in every open Generic-mode manuscript. **OK** applies your choice and closes Settings. **Cancel** discards changes since the last Apply.

Changing **Font size (points)** on the Writing tab resizes all six title levels together. Titles stay bold and keep the emphasis you added to individual words. Clear **Use a different font for titles** and press **Apply** to restore the writing font. Checking the box again recalls your last choice. If that font is missing, Pretty Writer™ uses the writing font until your chosen font is available again. Crumb titles, fixed-width blocks, and Pretty Text keep their own fonts.

In Pretty Text, the six title styles look like this.

~~~text
━ Main Title ━
─ Title 1 ─
─ ─ Title 2
─ ─ ─ Title 3
─ ─ ─ ─ Title 4
─ ─ ─ ─ ─ Title 5
~~~

Main Title uses a heavy stroke at each end. A numbered title starts with as many light strokes as its level, separated by ordinary spaces. Title 1 also has a closing light line. <kbd data-command="delete-previous">Backspace</kbd> edits the visible wording of a title, even down to an empty title, while keeping its level. Choose **Regular Text** to remove its title style.

| Format | What you see in Pretty Text | What you do in Writing View |
| --- | --- | --- |
| Italics | `◃quiet▹` (small hollow triangles) | Select the word and use <kbd data-command="italics">Ctrl+K</kbd> or the *I* checkbox |
| Bold | `◂red▸` (small solid triangles) | Select the word and use <kbd data-command="bold">Ctrl+B</kbd> or the **B** checkbox |
| Both | `◂◃quiet▹▸` | Apply both styles |

If you haven’t selected any words, either checkbox sets the style for the next text you type. Titles are already bold. Words you make bold within a title appear heavier, or underlined if the font has no visibly heavier weight. Italics stay italic.

In Pretty Text, the triangles sit next to the words they enclose. Spaces before and after the words stay outside the triangles. A backslash at the very end of an emphasized passage sits just outside the closing triangle.

### Copy and paste formatted writing

When you copy from Writing View, the clipboard holds both the visible words and a formatted copy. Paste into another Pretty Writer™ manuscript to keep bold, italics, titles, dividers, or a whole table with its dimensions and borders. Paste into a plain text editor to get the visible writing.

When you paste from another program, Pretty Writer™ can keep bold, italics, and heading levels if the program supplied them. Triangles and circles pasted as plain text stay visible. To paste formatting marks that should create a title or a table, switch to **Format → Pretty Text**, choose **Format → Edit Pretty Text**, then paste.

### Paragraph spacing, tabs, and lists

A blank line between consecutive titles can serve both titles. Smart lists continue across blank lines. In **Settings**, the options for inserting blank lines add lines to your manuscript. The height settings also apply to blank lines in [formatted exports](#import-and-export). The extra paragraph margin appears only in the editor. These preferences apply to all your manuscripts.

| Settings tab | Control | Default and effect |
| --- | --- | --- |
| Generic mode | Insert a blank line before a title / Insert a blank line after a title | Both on. Each blank line starts at 60% of regular text height. |
| Generic mode | Blank line height | 60% of regular text height for other empty lines |
| Generic mode | Auto blank line after paragraph | On. <kbd data-command="paragraph-break">Enter</kbd> leaves one empty line after a paragraph containing text. |
| Generic mode | Auto blank line after list item | On. <kbd data-command="paragraph-break">Enter</kbd> leaves a blank line after a list item containing text, even inside a table cell. This works independently of the paragraph setting. |
| Generic mode | Extra margin after paragraph (% of regular line height) | 0%. A visual gap after each paragraph, including titles, dividers, blank lines, and cell paragraphs. |
| Crumb mode | Margin after paragraph (% of regular line height) | 25%. The gap appears after each crumb. |
| Writing | Tab width (columns) | 4. Each tab advances to the next stop. |

In Writing View, pressing Enter after a title containing text uses **Insert a blank line after a title**. On an existing blank line, Enter adds exactly one line break in either mode. If there’s one blank line between *Apples* and *Pears*, pressing Enter there leaves two.

A line containing only spaces or tabs also counts as blank, even if you applied bold or italics. Inside a table cell, the new line stays in that cell.

When you move to an existing blank line, it stays at the height you chose. Typing expands the line to regular height. Deleting its last character restores the blank-line height. A new paragraph and the line where you start writing in an empty table cell both start at regular height.

### Title spacing

When you apply a title style, Pretty Writer™ checks the lines immediately above and below the title. On each side where you’ve requested a blank line in **Settings → Generic mode**, the editor adds one only if it’s missing. A line containing only spaces or tabs counts as blank and keeps those characters. Extra blank lines stay in place.

If two titles share a blank line, the height set for the space **before** the lower title takes precedence. If that option is off, the editor uses the setting **after** the upper title when enabled. Changing a title’s level or choosing **Regular Text** leaves the surrounding lines alone.

The red hint **Leave this line blank for title spacing** shows which line provides the space. The hint appears only on screen. Anything you type on that line becomes part of your manuscript.

### Spaces, tabs, and the end of the manuscript

Outside table cells, Pretty Writer™ keeps your tabs, repeated spaces, spaces at either end of a line, and blank lines at the end of a manuscript. They survive automatic and manual saves, switching views, and reopening the manuscript.

In both views, a dim row of tildes with `~End~of~Manuscript~` in the center follows the last line, including any blank lines at the end. The marker stays out of selections, searches, word counts, saved manuscripts, and exports. Moving the caret onto or below the marker adds no lines. Typing there creates enough lines to reach your position.

<kbd data-command="insert-tab">Tab</kbd> outside a table inserts a tab character. At the default width, a tab after `abc` advances one column. With a font whose letters have different widths, the editor measures the distance between tab stops in spaces. **Shift+Tab** has no default manuscript command outside tables. Inside a table, <kbd data-command="table-next-cell">Tab</kbd> moves to the next cell and <kbd data-command="table-previous-cell">Shift+Tab</kbd> moves back.

**Both of these Edit commands affect the entire manuscript**, including text in table cells, even if you select only a few words. They leave fixed-width blocks, hidden link addresses, nonbreaking spaces, and the spaces that align table columns alone.

| Edit command | Shortcut | What changes |
| --- | --- | --- |
| Remove Extra and Trailing Spaces | <kbd data-command="removeExtraSpaces">Ctrl+Shift+M, then S</kbd> | Replaces consecutive ordinary spaces with one space, even at the start of a line. Removes spaces at the end. A line of spaces becomes empty. All line breaks stay in place. |
| Expand Tabs to Spaces | <kbd data-command="expandTabs">Ctrl+Shift+M, then T</kbd> | Replaces each tab with enough spaces to reach the next tab stop in the saved line, regardless of how the line wraps on screen. |

Afterward, a dialog reports how many groups of spaces the editor shortened and how many trailing spaces it removed, or how many tabs it replaced and spaces it inserted. Press Enter or Escape, or choose **OK**, to return to the manuscript. One Undo restores the original text. If nothing changed, the dialog says so and Undo still applies to your previous edit.

### Smart lists

In Generic mode, start a list by typing a bullet or number followed by a space and the item. Press <kbd data-command="paragraph-break">Enter</kbd> after the item. Pretty Writer™ suggests the next bullet or number in dim text. The suggestion stays out of the saved manuscript until you accept it.

- Start typing to accept the suggestion. If you type or paste an item that already has a bullet or number, the editor uses yours once.
- Press Enter again without typing to start a new, unnumbered line. Press Backspace to dismiss the suggestion and stay on the same line.
- Choose **Edit → Continue list** (<kbd data-command="continue-list">Ctrl+Shift+Enter</kbd>) to request the next item yourself, even with **Smart lists** turned off.

Pretty Writer™ repeats the bullet you used, whether you typed `•`, `-`, `*`, or `(*)`. For example, after `• One`, press Enter and type `Two` or paste `• Two`. Either way, the next item reads `• Two`. The same rules apply in a table cell.

Numbered lists keep their punctuation, capitalization, and leading zeros. For example, `(09)` continues as `(10)`, `Z.` as `AA.`, and `iii.` as `iv.`. A list can continue across any number of blank lines. Ordinary prose, a title, a divider, or a different kind of bullet or number ends a list in the body of the manuscript.

Under **Settings → Generic mode**, **Smart lists** controls automatic continuation and renumbering. Clear **Number titles in smart lists** if you want automatic numbering only in the body. Opening a document leaves the existing numbers as written.

| Edit | Resulting labels |
| --- | --- |
| Insert between 2 and 3 in 1, 2, 3, 4 | 1, 2, 3, 4, 5 |
| Delete item 3 from 1, 2, 3, 4, 5 | 1, 2, 3, 4 |
| After 1, 2, 3, supply 1 and add another | 1, 2, 3, 1, 2 |
| Insert above the first item in 1, 2, 3 | 1, 1, 2, 3 |

Titles can carry a chapter number into their subsections. For example, under a Title 2 called `2. Clocks`, the first Title 3 can be `2.1. Springs`. The next Title 2 gets `3.`. If `2. Clocks` becomes `3. Clocks`, the editor also changes `2.1. Springs` to `3.1. Springs`.

After `3.1. Springs`, apply Title 3 to a blank line to see `3.2.` suggested. Press Escape to dismiss the number, or type the title to accept it. Apply Title 3 to an existing paragraph and the editor puts `3.2.` before its words. An unnumbered title starts a section of its own.

If you delete the first item, the next item takes its starting number. If you split an item, the second part becomes a new item at the same level. To start over, type a different number in place of the suggested one. Undo reverses your edit and the renumbering together. The saved numbers, bullets, and smart punctuation are ordinary text.

To close a gap such as `1, 2, 4`, put the caret in the list and choose **Edit → Renumber Current List**. The command keeps the starting number and style. On a numbered title, it also adjusts the numbers of any subsections. It works after reopening the manuscript and even with automatic numbering off. A repeated or lower number starts a separate list. **Edit → Recalculate whole document** checks the numbering throughout the manuscript.

### Dividers

Choose **Insert → Divider → Insert Divider…**, press <kbd data-command="insert-divider">Ctrl+Shift+H</kbd>, or use the **Divider** toolbar button. Select **Fine line**, **Thick line**, or **Double line** from the samples. The dialog remembers the last style you inserted. A divider spans the writing area. In the manuscript file it occupies one line of exactly 100 copies of `─`, `━`, or `═`, respectively.

Double-click a divider, or place the caret on it and choose **Insert → Divider → Change Divider Style…** (<kbd data-command="change-divider-style">Ctrl+Shift+K, D</kbd>), to change it in place. **Insert → Divider → Delete Divider** removes the selected divider. Typing on a divider starts text below it. Dividers stay out of Visit History.

### Tables

In Generic mode, place the caret outside any existing table or fixed-width block and choose **Table → Insert Table…**. The **Table** menu works in Writing View and while you edit Pretty Text. If Pretty Text is read-only, choose **Format → Edit Pretty Text** first.

Choose the number of rows and columns, the border style, and **Table width in Pretty Text (characters)**. The default width is 100 characters, including both outer borders. Pretty Writer™ divides the available space as evenly as possible among the columns. Each column needs room for at least one character and a space on each side. Adjacent columns share a border, so even an empty two-column table needs nine positions.

| Border style | Appearance |
| --- | --- |
| Fine | Light outside and inside strokes |
| Thick | Heavy outside and inside strokes |
| Mixed | Heavy frame and light internal lines |
| Double | Double outside and inside strokes |

Writing View wraps the words in each cell to fit the window, using your writing font. Widening the window can turn eight lines on screen into two. In the saved file, each cell wraps to the width of its column. Each row grows to fit its tallest cell. The highlight covers the entire row, and **Visit History** keeps one entry per row you visit.

Here’s a two-column table as it appears in Pretty Text.

~~~text
┌─────────┬──────────┐
│ Passage │ Revision │
├─────────┼──────────┤
│ Harbor  │ Draft    │
└─────────┴──────────┘
~~~

<kbd data-command="table-next-cell">Tab</kbd> and <kbd data-command="table-previous-cell">Shift+Tab</kbd> move to the next or previous cell, including empty ones. The arrow keys move through the text first. At a cell edge, <kbd data-command="character-left">Left</kbd> and <kbd data-command="character-right">Right</kbd> continue in reading order. <kbd data-command="line-up">Up</kbd> and <kbd data-command="line-down">Down</kbd> can continue in the same column.

<kbd data-command="next-paragraph">Ctrl+Down</kbd> visits nonblank paragraphs in the current cell, then the cells to its right, then the next row from the left. <kbd data-command="previous-paragraph">Ctrl+Up</kbd> retraces that route. Both commands skip empty cells and can take you out of the table into the surrounding prose. Hold Shift to extend a selection along the same route.

<kbd data-command="paragraph-break">Enter</kbd> starts a paragraph in the same cell. The [blank-line settings](#paragraph-spacing-tabs-and-lists) for paragraphs and list items also apply here. Even with automatic blank lines off, separate paragraphs stay separate when you reopen the manuscript. Pretty Text marks each new paragraph with a nonbreaking space in the space already reserved at the left of the cell.

Use leading spaces to indent a paragraph. After the indentation, consecutive ordinary spaces become one. A tab you paste in the indentation advances to the next tab stop. Between words it becomes one space. Pressing Tab moves to another cell. Bold, italics, and smart lists work inside cells. A list can continue down its own column. Title styles apply outside tables.

To work on a particular row or column, place the caret in one of its cells. The **Table** menu, just after **Insert**, shows your current shortcuts. For a two-step shortcut, release the first combination before pressing the second key.

| Table command | Shortcut | Effect |
| --- | --- | --- |
| Insert Table… | <kbd data-command="tableInsert">Ctrl+Shift+Y, I</kbd> | Creates a table at the caret outside an existing table |
| Add Row / Delete Row | <kbd data-command="tableAddRow">Ctrl+Shift+Y, R</kbd> / <kbd data-command="tableDeleteRow">Ctrl+Shift+Y, D</kbd> | Inserts below the current row or deletes that row and its contents |
| Add Column / Delete Column | <kbd data-command="tableAddColumn">Ctrl+Shift+Y, C</kbd> / <kbd data-command="tableDeleteColumn">Ctrl+Shift+Y, X</kbd> | Inserts to the right or deletes that column and its contents |
| Change Table Style… | <kbd data-command="tableStyle">Ctrl+Shift+Y, S</kbd> | Changes the borders while keeping the text, rows, and column widths |
| Change Table Width… | <kbd data-command="tableWidth">Ctrl+Shift+Y, W</kbd> | Sets the width of the whole table in Pretty Text, including its borders |
| Change Column Width… | <kbd data-command="tableColumnWidth">Ctrl+Shift+Y, L</kbd> | Sets the current column’s text width. In a multicolumn table, the other columns share the remaining width. |
| Convert Table to Normal Text | <kbd data-command="tableConvert">Ctrl+Shift+Y, T</kbd> | Removes the grid and writes the contents of each row as a paragraph, in reading order |
| Delete Table | <kbd data-command="tableDelete">Ctrl+Shift+Y, Delete</kbd> | Removes the whole grid and all its contents |

If another column won’t fit, use **Change Table Width…** to make room. A table must keep at least one row and one column. To remove the borders and keep the words, choose **Convert Table to Normal Text**. **Delete Table** removes the words too.

When you open a manuscript in Writing View, Pretty Writer™ can repair a grid you edited by hand if it can tell where the cells begin and end. Otherwise the lines remain ordinary text. Switching views leaves the source characters intact.

### Hyperlinks

In Writing View, select the words to link within one paragraph or table cell and choose **Insert → Hyperlink…**. The selection appears in **Linked words**. If you haven’t selected anything, type the words you want readers to see. Enter a web address, a filename, or a destination inside a manuscript in **Address**. For a local file, you can also use **Choose File…**. Choose **OK**. The linked words appear underlined and keep their emphasis.

To change an existing link, place the caret in the link or select any part of its text. Choose **Insert → Edit Hyperlink…** to change the full text, the address, or both. If you typed a web address directly, changing the address alone updates the visible address. Give the link different words to display those words instead. **Remove Link** keeps the words of a named link.

<kbd data-command="editHyperlink">Ctrl+J</kbd> (also Command+J on a Mac) edits the link at the caret or a link if you selected all its words. With any other selection, the shortcut creates a new link from the selected words. Words outside your selection keep their original destinations. In ordinary text with no selection, the shortcut opens a new link at the caret.

The status bar shows the link destination. If the address is too long to fit, hover over the shortened address or move keyboard focus to it to read the whole address. A normal click in the manuscript places the caret. **Ctrl+click** or <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd> follows the link.

For a file address such as `pepe.html`, Pretty Writer™ looks in the folder containing the manuscript with the link. The address `otherdocs/ADoc.pretty.txt` points to a manuscript inside that folder’s `otherdocs` subfolder. Save an untitled manuscript before following a link that depends on its folder.

An address beginning with `#` points to a passage in the current manuscript. To point to a passage in a different manuscript, put its filename before the `#`. These examples show a complete web link in Pretty Text and three addresses you can enter in the **Address** field.

| Destination | Example |
| --- | --- |
| A named web link | `◖The Crumbs◗ (https://www.thecrumbs.org)` |
| Main title in another file | `otherdocs/ADoc.pretty.txt#main"The voyage"` |
| Second occurrence of a Title 2 in this file | `#tit2"Notes"[2]` |
| Regular paragraph starting with these words | `otherdocs/ADoc.pretty.txt#p"The clock in the station"` |

To link to a passage in another manuscript, save both manuscripts first. In the destination manuscript, put the caret in the title or paragraph you want the link to open.

- **Edit → Copy Title Address** (<kbd data-command="copyTitleAddress">Ctrl+Alt+J</kbd>) copies the filename, title level, and full visible title.
- **Edit → Copy Paragraph Address** (<kbd data-command="copyParagraphAddress">Ctrl+Alt+P</kbd>) uses the first ten words of the paragraph, or all the words if there are fewer than ten. It skips a generated list number.

On a Mac, Command+Option+J and Command+Option+P also work. In the manuscript where you want the link, select the words, choose **Insert → Hyperlink…**, and paste into **Address**. Pretty Writer™ adjusts the address to reflect where the two manuscripts are saved.

When you follow the link, Pretty Writer™ reuses the destination tab if it’s open and brings the passage to the top. Matching ignores capitalization and formatting. A title must match the full wording at its level (`main` or `tit1` through `tit5`). A paragraph must start with the specified whole words. The first match wins unless the address includes a number in brackets, such as `[2]` for the second match. The copy commands add that number when needed. If you rename a title or rewrite the opening words of a paragraph, check any links to it.

### Images

In Writing View, place the caret where the picture belongs and choose **Insert → Image…**. Select a local file or type a web address in **File or web address**. Leave a space or another character between a backslash and a picture. A backslash immediately before the opening circle tells Pretty Text to treat the circle as ordinary text.

**Original size** shrinks an oversized picture to fit the available width. Choose **Pixels** to set width and height, or **Percentage of available width** to make the picture resize with the text. In a table the percentage refers to the width available inside the cell. Select **Keep proportions** to adjust the height automatically when you change the width in pixels, or the width when you change the height.

Choose **Left**, **Center**, or **Right**, then **On its own line** or **Wrap text around image**. Check the preview. **On its own line** leaves the space beside the picture clear, even when the picture and the words belong to the same paragraph. With text wrapped around a centered picture, read the left and right parts of each line before moving down. If there’s too little room beside the picture, the words continue below it.

**Settings → Writing → Space around wrapped images (% of regular font height)** sets the gap on all four sides in Writing View. The default is 25%. For example, if your writing font is 20 pixels high, the gap is 5 pixels. Choose any whole percentage from 0 to 200. You can see the change in open manuscripts and in the image preview. Choose **Apply** to keep the change or **Cancel** to restore the previous gap. Pictures set to **On its own line** use the usual paragraph spacing. The setting applies to both writing modes. It has no effect on exports.

In Writing View, inserting or clicking a picture selects it. An outline surrounds the picture, and the status bar shows its name, for example **Image · Harbor at dawn.jpg**. If the picture is missing, you can still select its placeholder. In a table, the status bar shows the row and column again when you return to the text.

Double-click the picture or choose **Insert → Edit Image…** to change its settings. The same command appears on the picture’s right-click menu. When you close the image dialog, you can use the arrow keys in the manuscript again without first clicking the page.

- <kbd data-command="character-left">Left</kbd> and <kbd data-command="character-right">Right</kbd> move the caret just before or after the picture. <kbd data-command="line-up">Up</kbd> and <kbd data-command="line-down">Down</kbd> move to the previous or next writing line. If the next line in that direction contains only a picture, Pretty Writer™ selects the picture. Arrow keys never create lines.
- In Generic mode, select a picture that occupies its entire paragraph and press <kbd data-command="paragraph-break">Enter</kbd> to start a paragraph below it. You can also type or paste directly. Pretty Writer™ starts the paragraph and puts your text there. In a table, the paragraph stays in the same cell.
- If a picture shares a paragraph with words, typing while the picture is selected puts the text immediately after it. In a crumb, the picture and the words stay together. Use <kbd data-command="new-crumb">Ctrl+N</kbd> to start another crumb.
- With a picture selected, <kbd data-command="delete-next">Delete</kbd> or <kbd data-command="delete-previous">Backspace</kbd> removes its reference from the manuscript. The picture file stays on disk. **Undo** restores the picture. If you typed directly below a selected picture, one Undo removes the new text and the paragraph created for it.

Here are two image references as they appear in Pretty Text.

~~~text
● images/Harbor at dawn.jpg ○
● (50%,>,~) images/Harbor at dawn.jpg ○
~~~

The first picture appears on the left, on its own line, at its original size or reduced to fit. In the second example, `50%` gives the picture half the available width, `>` puts it on the right, and `~` lets the text wrap around it.

The manuscript stores the address. [Keep local pictures with your manuscript](#what-travels-with-your-document) when you move it. PDF, Word, and OpenDocument exports include the pictures that Pretty Writer™ can load.

### Fixed-width blocks

Use a fixed-width block when spaces and indentation matter, as in a timetable or a computer program. In Writing View, select the lines and choose **Insert → Fixed-Width Block → Create Fixed-Width Block…**. With nothing selected, the command uses the line at the caret.

The language list starts at **Text**. Choose a language such as **JavaScript** to show different parts of the code in different colors. The status bar shows **Fixed-width block · Text** or the language you chose.

A thin vertical line marks the left edge in Writing View. It continues past blank lines and lines that wrap to fit the window. Pretty Text shows each line in full and lets you scroll sideways. Tabs, indentation, repeated spaces, and blank lines stay as written. Pretty Writer™ suspends smart punctuation and automatic list continuation inside the block.

Press <kbd data-command="paragraph-break">Enter</kbd> to add a line inside a fixed-width block. Press <kbd data-command="line-down">Down</kbd> on its last line to write below it. In Generic mode, use **File → New paragraph** (<kbd data-command="new-crumb">Ctrl+N</kbd>) to start a paragraph at the end of the manuscript.

Creating a block preserves the selected lines as they appear in Pretty Text. A title reveals its strokes and a hyperlink reveals its address. Typing, pasting, and copying inside the block preserve each backslash and formatting mark.

You can even put an example of a fixed-width block inside another block. Writing View displays the inner opening and closing lines, including any language name. A single opening or closing line pasted by itself also stays visible, including the leading space. Switch to Pretty Text to see the outer block’s own opening and closing lines.

**Find and Replace** can change the text in the block, including whole lines. **Copy Block Contents** copies the body exactly as written, without the outer opening and closing lines.

For each shortcut below, release the first key combination before pressing the last key.

| Command | Shortcut | Result |
| --- | --- | --- |
| Create Fixed-Width Block… | <kbd data-command="mono.create">Ctrl+Shift+K, B</kbd> | Marks the selected lines and lets you choose the language |
| Change Block Language… | <kbd data-command="mono.language">Ctrl+Shift+K, L</kbd> | Changes the language used for coloring code. Choose Text to turn coloring off. |
| Copy Block Contents | <kbd data-command="mono.copy">Ctrl+Shift+K, C</kbd> | Copies the visible lines, including indentation |
| Convert Block to Regular Text | <kbd data-command="mono.convert">Ctrl+Shift+K, R</kbd> | Keeps all the lines and removes the block formatting |
| Delete Block | <kbd data-command="mono.delete">Ctrl+Shift+K, X</kbd> | Removes the block and its contents in one undoable edit |

Open **Help → Pretty Text Format Specification** for complete, copyable examples, including text, C++, and JavaScript blocks.

## How Words Are Counted

Spaces, tabs, and em dashes separate words. A slash with an ordinary space on each side also separates words and adds nothing to the count. Hyphens and apostrophes stay with their words. Punctuation on its own can count as a word.

| Text | Words | What the editor counts |
| --- | ---: | --- |
| `moon-lit / sand—bank` | 3 | `moon-lit`, `sand`, and `bank` |
| `the inspector’s hat` | 3 | The apostrophe stays in `inspector’s`. |
| `Crumb 2: :` | 3 | `Crumb`, `2:`, and the second colon |

**Crumb mode.** The **Words** row counts from the start of the header through the end of the body. For the first crumb, that leaves out the collection title. The **total for the manuscript includes the collection title**.

In the [Cranolos example](#writing-crumbs-in-crumb-mode), the first crumb has 11 words. The full line has 15 because `Cranolos - Manolo’s Crumbs` adds four, including the hyphen standing on its own. The average is the total word count divided by the number of recognized crumbs.

**Generic mode.** The same rules apply to spaces, em dashes, and slashes. The slashes in a web address stay in the address. [Manuscript Statistics](#statistics-and-daily-count) counts a title as a paragraph and counts its words, excluding the strokes that mark its level. In tables, the editor counts the words and nonblank paragraphs inside the cells. Borders, padding, and wrapping add no words. Blank lines don’t affect the average.

## Working with several documents

Press <kbd data-command="open">Ctrl+O</kbd> to open a manuscript. If you already have it open, Pretty Writer™ takes you to its tab, even in another window. You can start typing there as soon as the Open dialog closes. Each tab keeps its own Undo history, search, bookmarks, dictionary, selection, and place in the manuscript. The panels follow the active tab.

- **Start a new manuscript.** Choose **File → New File** or **Window → New tab**, press <kbd data-command="new-tab">Ctrl+T</kbd>, click the **+** beside the tabs, or double-click the empty space on the tab bar.
- **Switch tabs.** Press <kbd data-command="next-tab">Ctrl+Tab</kbd> for the next tab or <kbd data-command="previous-tab">Ctrl+Shift+Tab</kbd> for the previous one.
- **Work side by side.** Press <kbd data-command="new-window">Ctrl+Shift+N</kbd> to open a blank window. To move an open manuscript to a window of its own, choose **Window → Move tab to new window**. Its editing history goes with it.
- **Close or reopen a tab.** Press <kbd data-command="close-tab">Ctrl+F4</kbd> to close a tab or <kbd data-command="reopen-closed-tab">Ctrl+Shift+T</kbd> to reopen the most recently closed saved manuscript where you left off. Press <kbd data-command="close-window">Alt+W</kbd> in the writing area to close the window. Pretty Writer™ lists any [unsaved changes](#bookmarks-and-saves) before closing.

**Two shortcuts to watch for.** In the writing area, <kbd data-command="delete-word-or-space">Ctrl+W</kbd> deletes the selection, word, or space at the caret. <kbd data-command="new-crumb">Ctrl+N</kbd> adds a paragraph or crumb at the end of the current manuscript.

By default, the next time you start Pretty Writer™, it restores the windows, tab order, active tab, caret and scroll positions, and any untitled drafts you kept. If a file is missing, the editor identifies it and reopens the other tabs. To change this behavior, open **Settings → Writing** and clear **Restore open windows and tabs at startup**.

The status bar names the file being opened, imported, or exported. When it reopens tabs, Pretty Writer™ shows which tab it’s opening and how many there are. When it renumbers lists, it tells you whether it’s working on one list or the whole manuscript.

### Fit the writing area to your window

By default, Pretty Writer™ centers the manuscript on a wide screen and limits the writing area to 960 pixels. In a narrower window, the manuscript uses all the space between the side panels. If you open a panel or resize the window, the words wrap again. Your selection and your place in the text stay put.

While writing, press <kbd data-command="show-or-hide-navigation">F9</kbd> to show or hide Navigation or <kbd data-command="show-or-hide-synonym-lists">Shift+F9</kbd> to show or hide the **Characters** and **Recurring** panel. You can keep typing in the manuscript without clicking back in the text.

To set your own limit, open **Settings → Writing → Maximum writing area width (pixels)**. Enter a whole number of pixels, or enter zero for **Full pane width**. You can see the result in each open manuscript. Choose **Apply** to keep the width, **OK** to keep it and close Settings, or **Cancel** to restore the previous width.

The setting applies to Writing View and Pretty Text in both writing modes. You can scroll sideways in a wide table or on a long line in Pretty Text without moving the surrounding prose. Changing the width leaves your saved manuscript and exports unchanged.

## Writing and navigation

To move by words, press <kbd data-command="word-right">Ctrl+Right</kbd> or <kbd data-command="word-left">Ctrl+Left</kbd>. In `north—south`, the caret stops on either side of the em dash. Hold Shift to select to the same boundaries.

Use <kbd data-command="previousTitle">Alt+Up</kbd> and <kbd data-command="nextTitle">Alt+Down</kbd> to move between titles in Generic mode or between titles and bodies in Crumb mode. Choosing a title in the outline brings it to the top of the writing area.

In `north—south`, press <kbd data-command="delete-previous-word">Ctrl+Backspace</kbd> just after *south* to delete the word and leave the dash. Press it again to remove the dash. <kbd data-command="delete-next-word">Ctrl+Delete</kbd> works in the other direction.

On a Mac, **Ctrl** means the physical **Control** key and **Alt** means **Option**. The usual **Command** shortcuts also work for New Window, Open, Save, Save As, Find, Select All, Cut, Copy, Paste, Undo, and Redo. <kbd data-command="settings">Command+,</kbd> opens Settings, <kbd data-command="close-window">Command+W</kbd> closes the current window, and <kbd data-command="quit-pretty-writer">Command+Q</kbd> quits the editor through its normal save confirmation.

On a Mac, <kbd data-command="select-by-movement">Control+Shift+Space</kbd> starts a [movement selection](#live-movement-selections). <kbd data-command="add-bookmark">Control+Shift+B</kbd> adds a bookmark, <kbd data-command="bookmarks">Control+Shift+F7</kbd> opens Bookmarks, and <kbd data-command="cw-search-wrap">Control+Shift+W</kbd> toggles Wrap in Find, leaving Option available for typing special characters. On keyboards whose top row controls media, hold **Fn** for function keys such as <kbd data-command="keyboard-shortcuts">F1</kbd>.

| Shortcut | Action |
| --- | --- |
| <kbd data-command="new-crumb">Ctrl+N</kbd> | Append a crumb and start its body, or start a new paragraph at the end in Generic mode |
| <kbd data-command="copy-lowercase-header">Ctrl+1</kbd> | In Crumb mode, copy the lowercase header without moving the caret, for example `crumb 42` |
| <kbd data-command="select-word-at-caret">Ctrl+2</kbd> | Select the word at the cursor, including internal apostrophes and hyphens |
| <kbd data-command="offline-thesaurus">F7</kbd> | Look up the selected text or the word at the cursor in the offline English thesaurus |
| <kbd data-command="dictionary">Ctrl+Shift+L, D</kbd> / <kbd data-command="dictionary-synonyms">Ctrl+Shift+L, S</kbd> / <kbd data-command="thesaurus">Ctrl+Shift+L, T</kbd> | Open the Merriam-Webster dictionary entry / its synonyms / the thesaurus entry |
| <kbd data-command="copy-crumb">Ctrl+Q</kbd> | Copy the current crumb or paragraph without changing your selection. The copy omits the line break and the collection title |
| <kbd data-command="delete-current-crumb">Ctrl+Y</kbd> | Delete the current crumb or paragraph while writing |
| <kbd data-command="delete-word-or-space">Ctrl+W</kbd> | Delete the selection, word, or space at the cursor |
| <kbd data-command="cancel-writing">Escape</kbd> | Clear the text selection and close Find or Replace when open |
| <kbd data-command="previousTitle">Alt+Up</kbd> / <kbd data-command="nextTitle">Alt+Down</kbd> | Previous / next title in Generic mode, or previous / next crumb title or body |
| <kbd data-command="table-next-cell">Tab</kbd> / <kbd data-command="table-previous-cell">Shift+Tab</kbd> | Inside a table, next / previous cell. Outside tables, <kbd data-command="insert-tab">Tab</kbd> inserts a tab character. |
| <kbd data-command="previous-paragraph">Ctrl+Up</kbd> / <kbd data-command="next-paragraph">Ctrl+Down</kbd> | Previous / next nonblank crumb or paragraph, including across table cells |
| <kbd data-command="line-up">Up</kbd> / <kbd data-command="line-down">Down</kbd> | Move up or down one line on screen. Moving below the end marker adds no text. |
| <kbd data-command="line-start">Home</kbd> / <kbd data-command="line-end">End</kbd> | Start / end of the wrapped line |
| <kbd data-command="paragraph-start">Ctrl+Home</kbd> / <kbd data-command="paragraph-end">Ctrl+End</kbd> | Start / end of the current crumb or paragraph |
| <kbd data-command="manuscript-start">Ctrl+Page Up</kbd> / <kbd data-command="manuscript-end">Ctrl+Page Down</kbd> | Start of file / end of last crumb or paragraph |
| Ctrl+Shift with Up, Down, Home, End, Page Up, or Page Down | Extend the selection to the previous or next nonblank paragraph, an end of the paragraph, or an end of the manuscript. Hold Shift to keep the starting point fixed. |
| <kbd data-command="select-by-movement">Ctrl+Space</kbd> | Preview a [movement selection](#live-movement-selections) from the caret. <kbd data-command="movement-accept">Enter</kbd> accepts it |
| <kbd data-command="center-line">Ctrl+Enter</kbd> / <kbd data-command="align-paragraph">Alt+Enter</kbd> | Center the line on screen / place the current crumb or paragraph at the top |
| <kbd data-command="go-to-crumb-number">Ctrl+L</kbd> | Go to a crumb by its header number or, in Generic mode, to a line by its number in the file |
| <kbd data-command="find-plain-text">Ctrl+P</kbd> / <kbd data-command="find-regular-expression">Ctrl+R</kbd> | Start a plain text or regular expression search from the cursor |
| <kbd data-command="insert-symbol">Ctrl+U</kbd> | Choose **Insert → Symbol…** and start typing in Search |
| <kbd data-command="complete-name">F5</kbd> in the writing area | Accept a suggested name ending or open a list of completions |
| <kbd data-command="previous-mention">F6</kbd> / <kbd data-command="next-mention">Shift+F6</kbd> | Previous / next mention of a character, recurring term, or crumb genre |
| <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd> / Ctrl+click | Follow a link, follow the numbered crumb reference, or find the previous mention of the name at that position |
| Ctrl+Shift+click | Find the next mention of the clicked name |
| <kbd data-command="go-back">F2 or Alt+Left</kbd> | Go back to the exact writing position before a jump |
| <kbd data-command="go-forward">Shift+F2 or Alt+Right</kbd> | Go forward in the same history |
| <kbd data-command="next-numbering-warning">F4</kbd> / <kbd data-command="previous-numbering-warning">Shift+F4</kbd> | Next / previous numbering warning, with the expected and actual numbers |
| <kbd data-command="search-visit-history">Ctrl+Shift+3</kbd> / <kbd data-command="search-genres">Ctrl+Shift+4</kbd> | Search Visit history / Genres or Titles |
| <kbd data-command="change-genre-order">Shift+F7</kbd> | Change genre order (name or last number) or title order (document or alphabetical) |
| <kbd data-command="show-or-hide-navigation">F9</kbd> / <kbd data-command="show-or-hide-synonym-lists">Shift+F9</kbd> | Show or hide the navigation panel / the panel for Characters and Recurring |
| <kbd data-command="arrange-panels-and-columns">Ctrl+Shift+F10</kbd> | Arrange panels and columns in the current window |
| <kbd data-command="search-characters">Ctrl+Shift+1</kbd> / <kbd data-command="search-recurring">Ctrl+Shift+2</kbd> | Search Characters / Recurring |
| <kbd data-command="next-spelling-issue">F8</kbd> / <kbd data-command="previous-spelling-issue">Shift+F8</kbd> | Next / previous spelling issue |
| <kbd data-command="manuscript-dictionary">Ctrl+Shift+D</kbd> / <kbd data-command="manuscript-statistics">Ctrl+Shift+I</kbd> | Open Manuscript Dictionary / Manuscript Statistics for the current document |
| <kbd data-command="bold">Ctrl+B</kbd> / <kbd data-command="italics">Ctrl+K</kbd> | Toggle bold / italics |
| <kbd data-command="add-bookmark">Ctrl+Shift+B</kbd> / <kbd data-command="bookmarks">Alt+B</kbd> | Add a bookmark / open Bookmarks (Ctrl+Shift+F7 to open on macOS) |
| <kbd data-command="add-selection-as-character">Ctrl+Shift+C</kbd> | Add the selection directly to Characters |
| <kbd data-command="add-selection-as-recurring">Ctrl+Shift+R</kbd> | Add the selection directly to Recurring |
| <kbd data-command="add-word-at-caret-to-dictionary">Ctrl+Shift+F8</kbd> | Confirm adding a flagged word to this manuscript’s dictionary |
| <kbd data-command="insert-divider">Ctrl+Shift+H</kbd> | Insert a divider |
| <kbd data-command="switchManuscriptView">Ctrl+Shift+F9</kbd> | Switch between Writing View and Pretty Text |
| <kbd data-command="regular-text">Ctrl+Shift+K, 0</kbd> / <kbd data-command="main-title">Ctrl+Shift+K, M</kbd> | Apply Regular Text / Main Title |
| <kbd data-command="title-1">Ctrl+Shift+K, 1</kbd> / <kbd data-command="title-2">Ctrl+Shift+K, 2</kbd> / <kbd data-command="title-3">Ctrl+Shift+K, 3</kbd> / <kbd data-command="title-4">Ctrl+Shift+K, 4</kbd> / <kbd data-command="title-5">Ctrl+Shift+K, 5</kbd> | Apply Title 1 through Title 5, in that order |
| <kbd data-command="continue-list">Ctrl+Shift+Enter</kbd> | Continue the current list |
| <kbd data-command="save">Ctrl+S</kbd> / <kbd data-command="save-as">Ctrl+Shift+S</kbd> | Save / Save As |
| <kbd data-command="undo">Ctrl+Z</kbd> / <kbd data-command="redo">Ctrl+Shift+Z</kbd> | Undo / redo an edit, including a run of typing or repeated presses of Backspace or Delete |
| <kbd data-command="new-window">Ctrl+Shift+N</kbd> / <kbd data-command="close-window">Alt+W</kbd> | Open a new window / close the current window from the writing area |
| **Menu** or **Shift+F10** | Open the [right-click menu](#right-click-menu) at the caret or on the selected object |
| <kbd data-command="commandPalette">Ctrl+Shift+P</kbd> | Open the [Command Palette](#command-palette). The Mac default is Command+Shift+P |
| <kbd data-command="settings">Ctrl+,</kbd> / <kbd data-command="file-menu">F10</kbd> / <kbd data-command="keyboard-shortcuts">F1</kbd> | Settings / File menu / keyboard shortcut editor |
| <kbd data-command="correct-word-at-caret">Ctrl+.</kbd> | Choose a spelling correction for the word at the caret |

Press <kbd data-command="file-menu">F10</kbd> to open the **File** menu. Use the arrow keys to choose a command and press **Enter**. After you save or export a copy, you can resume typing where you left off. To leave a menu without choosing a command, press **Escape**. If the menu bar is still selected, press **Escape** again.

Press <kbd data-command="settings">Ctrl+,</kbd> to open **Settings**. Under **Writing → Appearance**, choose **Follow desktop**, **Light**, or **Dark**. The default writing font is 14-point Noto Serif on BSD and Linux, Georgia on Windows, and Charter on macOS. If the font is missing, the editor uses a system serif font.

The toolbar lets you change font, size, emphasis, and paragraph style or insert a divider. To open the menu beside **Characters** or **Recurring** from the keyboard, move to its button and press <kbd data-command="panel-actions">Space, Enter, or Down</kbd>. Escape closes the menu.

A faint tint of your desktop’s accent color follows the current crumb or paragraph across all its lines. Using a panel or search field leaves the writing colors in place. Switching to another window turns the writing area a softer gray.

**Settings → Writing → Use smart punctuation** is on by default. Straight quotes take opening, closing, or apostrophe form in context. For example, typing `don't` produces `don’t`, `north--south` produces `north—south`, and `Wait...` produces `Wait…`. The conversion finishes when you move the caret, even if you press Left immediately after typing the punctuation. If you press Backspace before the conversion finishes, the editor checks the remaining characters again. Pasted punctuation and text inside fixed-width blocks stay as you entered them.

One Undo reverses a stretch of typing, even if you paused, the editor adjusted the punctuation, or an automatic save took place. Repeated presses of <kbd data-command="delete-previous">Backspace</kbd> or of <kbd data-command="delete-next">Delete</kbd> each form one step as well. Moving the cursor, pressing <kbd data-command="paragraph-break">Enter</kbd>, pasting, or switching between typing and deletion starts another step.

**Settings → Writing → Copy deleted text to the clipboard** is off by default. Turn it on to keep a copy of a selection you delete, a word you remove with <kbd data-command="delete-word-or-space">Ctrl+W</kbd>, or a crumb or paragraph you remove with <kbd data-command="delete-current-crumb">Ctrl+Y</kbd>. Pasting over a selection then puts the displaced passage on the clipboard. Replacing all matches collects the replaced passages in manuscript order.

Backspacing through `goose` one character at a time leaves the clipboard alone. Holding down <kbd data-command="delete-next">Delete</kbd> does too. **Cut** always copies. Your preference carries over when you update Pretty Writer™.

Undo immediately after <kbd data-command="new-crumb">Ctrl+N</kbd> returns the cursor, selection, and view to where they were before you added the new crumb or paragraph. Redo takes you back to the new writing position.

Hover over **Characters**, **Recurring**, **Visit History**, **Genres**, **Titles**, or their search fields to see the available shortcuts. For example, <kbd data-command="add-selection-as-recurring">Ctrl+Shift+R</kbd> adds selected text to Recurring and <kbd data-command="search-recurring">Ctrl+Shift+2</kbd> searches that list.

**Visit History** shows crumb titles or the opening words of paragraphs. An empty crumb title appears as *Untitled*. Choose an entry to return to the cursor position you last used there.

### Right-click menu

Suppose you’re halfway through a sentence and spot the wrong picture farther down the page. Right-click that picture and choose **Edit Image…**. You can leave the caret in your sentence. To open a menu for the caret position or a selected picture, press **Menu** or **Shift+F10**. Press **Escape** to close the menu and return to the same place with your selection intact.

Right-click inside selected text to work on the whole selection. Right-click a word outside it to **Cut** or **Copy** that word. **Paste** replaces the selection if you clicked inside it. Elsewhere, **Paste** inserts the clipboard contents where you clicked. **Undo** and **Redo** always apply to the active manuscript.

| Where you click | What you can do |
| --- | --- |
| Word or selection | Apply bold or italics, create a hyperlink, look up a word in the offline thesaurus, or add a name to Characters or Recurring. For a misspelling, choose a suggested correction or add the word to the manuscript dictionary. |
| Paragraph or title | Add a bookmark or copy the passage’s address. In Generic mode, change the paragraph style or renumber the list you clicked. |
| Crumb | Copy that crumb or its lowercase header, even with the caret in another crumb. |
| Link | Open the link, copy its address, or choose **Edit Hyperlink…**. On a named link, **Remove Hyperlink** keeps the displayed words and their emphasis. A web address typed directly has no separate link to remove. |
| Picture or divider | Edit the picture, copy its stored address, or choose **Delete Image** to remove the picture from the manuscript. The picture file stays on disk. A divider has its own commands to change the line style or delete the divider. |
| Table | Open **Table** to work on the row or column you clicked. On a shared border, the menu offers commands for the entire table. If you click a link or picture in a cell, its commands appear first. |
| Fixed-width block | Change the language, copy the contents, convert the block to regular text, or delete it. Link and picture references inside the block are ordinary text. |
| Blank line or space below the end marker | On a blank line you can insert content. Below the end marker you can search or select the manuscript. Opening or dismissing the menu adds no blank lines. |

In Writing View, **Copy** puts both formatted and plain text on the clipboard, whether you use **Edit → Copy**, <kbd data-command="copy">Ctrl+C</kbd>, the right-click menu, or the Command Palette.

In Pretty Text, **Copy** includes the formatting marks. In read-only Pretty Text you can also select all, find text, start editing, or return to Writing View. Choose **Edit Pretty Text** to cut or paste the source. Choose **Done Editing** to make it read-only again.

### Command Palette

Choose **Tools → Command Palette…** or press <kbd data-command="commandPalette">Ctrl+Shift+P</kbd>. The Mac default is **Command+Shift+P**. You can change the shortcut in [Keyboard Shortcuts](#keyboard-shortcuts), which opens with <kbd data-command="keyboard-shortcuts">F1</kbd>.

Start typing the part you remember. Try `picture` for **Image…** and **Edit Image…**, `hyperlink` to create or edit a link, `column width` for **Table → Change Column Width…**, or `monospace` for fixed-width blocks. You can type part of a menu name, leave off accents, and use any combination of capitals and lowercase letters.

The palette shows the current view above the search field. Each result shows the menu or place where the command works and its current shortcuts, including every step. Commands available at the caret or for your selection come first. Select a dimmed command to see why it’s unavailable. For example, to change a column’s width, place the caret in a cell in that column before opening the palette.

Use **Up** and **Down** to choose a result. Press **Enter**, double-click the result, or choose **Run**. For example, select the words *the ferry schedule* in the manuscript and run **Hyperlink…**. The dialog opens with *the ferry schedule* in **Linked words**. If the manuscript, view, or selection changes before the command runs, Pretty Writer™ stops and explains what changed. **Escape** closes the palette without running a command.

With the search field empty, up to ten recently used commands that work here appear in bold at the top. The rest are in alphabetical order, with unavailable commands last. Pretty Writer™ remembers your recent commands on this computer when you quit.

**Switch Manuscript View** shows where the [Format menu shortcut](#editing-pretty-text-directly) will take you. **Show Writing View** and **Show Pretty Text** always go to the named view, even when you assign each a shortcut of its own.

### Keyboard shortcuts

Press <kbd data-command="keyboard-shortcuts">F1</kbd> or choose **Settings → Keyboard Shortcuts…** or **Help → Keyboard Shortcuts…**. Each row shows the command, its current and default shortcuts, and where you can use it.

Search by command name or filter the list to **Changed** or **Unassigned** commands. To find out what a particular key does, choose **Find by Shortcut…**, press the keys, and choose **Find Command**.

1. Double-click the shortcut you want to replace. Press the keys for the first step together. For example, in `Ctrl+Shift+K, B` the comma means “then.” Press Ctrl, Shift, and K together, release them, choose **Add Step**, then press B. You can record one to four steps. The recorder accepts Tab, Enter, and Escape and waits while you decide what comes next.
2. Choose **Use Shortcut**. To keep the existing shortcut and add another, start with **Add Alternate…**. **Clear** removes the selected shortcut.
3. Review any conflicts. Two commands can share a first step if their next steps differ. If you assign that first step as a complete shortcut, the editor lists the sequences it would displace. **Reassign** removes conflicting assignments.
4. Choose **Apply** to save your shortcuts for your account and use them in all open windows. **Cancel** discards changes you haven’t applied.

**Restore Default** resets one shortcut. **Restore All Defaults…** shows how many commands would change before you confirm.

Where you’re typing matters. <kbd data-command="cw-search-recent">Alt+Down</kbd> opens Recent Searches when you’re in the Find panel. In the manuscript, <kbd data-command="nextTitle">Alt+Down</kbd> goes to the next title, even if the search bar is visible. You can assign ordinary typing keys too. The editor explains when the key would run a command instead of typing a character.

During a sequence the status bar lists the possible next keys. Menus show the preferred shortcut for a command. Hints include the alternatives.

### Insert a Unicode symbol

Choose **Insert → Symbol…** or press <kbd data-command="insert-symbol">Ctrl+U</kbd> to open the symbol picker. Search for `outline heart`, `music`, a symbol itself, or a Unicode number (called a *code point*) such as `U+2661` for ♡. The grid includes emoji, colored shapes such as 🔴 and 🔵, arrows, mathematics, music, and punctuation. Search for `red circle` or `blue circle` to find the colored dots. You can type or paste quotation marks such as `« »` and `‹ ›` directly. The preview shows the symbol in your writing font, along with its name and code point.

<kbd data-command="symbolSearch">Alt+S or Ctrl+F</kbd> focuses Search. <kbd data-command="symbolTheme">Alt+T or Ctrl+T</kbd> opens the theme selector. Press <kbd data-command="symbol-grid-focus">Down</kbd> to enter the grid and browse with the arrows. <kbd data-command="symbolInsert">Enter</kbd> or a double-click inserts the symbol and closes the window. <kbd data-command="symbol-keep-open">Ctrl+Enter</kbd> inserts it and keeps the window open. <kbd data-command="symbolFavorite">Ctrl+D</kbd> toggles a favorite, and <kbd data-command="dialog-close">Escape</kbd> closes the window. Your favorites and recent symbols are available in every document on the same computer. Each symbol is ordinary text you can undo in one step. [Catalog and Unicode data notice](data/symbols.tsv)

### Arrange panels and columns

Use **View → Arrange Panels and Columns** or <kbd data-command="arrange-panels-and-columns">Ctrl+Shift+F10</kbd> in a window with adjustable panels or columns. Select a panel or column, press **Space** to show or hide it, and use the move and size controls to adjust it. The editor remembers the arrangement for each kind of window on that computer. It also remembers the size of a floating window. If you tile two editor windows side by side, each fits the space your desktop gives it.

**View → Restore Default Layouts** returns panels and columns to their original arrangements in all windows. Your writing preferences are stored separately.

### Live movement selections

Use **Navigate → Select by movement** to select text without holding down Shift. Press <kbd data-command="select-by-movement">Ctrl+Space</kbd> in the writing area. Type a command from the table. The status bar shows what you’ve typed, and the selection changes with each keystroke. Press <kbd data-command="movement-accept">Enter</kbd> to keep the selection or <kbd data-command="movement-cancel">Escape</kbd> to restore the original caret and selection.

A number goes **after** the command. For example, type `j` to select down one line in the file, then `2` to extend the selection to the second line below the caret. Press <kbd data-command="movement-backspace">Backspace</kbd> to remove the 2. You can correct an incomplete command or a failed search before pressing <kbd data-command="movement-accept">Enter</kbd>.

A paragraph that wraps across three lines on screen still occupies one line in the file. Use `j` to reach the next paragraph and `gj` to move down just one line on screen.

| Movement command | Selection destination |
| --- | --- |
| `j` / `k` | Next / previous line in the file, at the same character column when it fits |
| `gj` / `gk` | Next / previous line on screen, at the same horizontal position when it fits |
| `h` / `l` | One character left / right |
| `w` / `b` / `e` | Start of the next word / back to the start of a word / through the end of a word |
| `W` / `B` / `E` | Same movements, keeping punctuation with the word until a space, tab, or line break |
| `0` / `^` / `$` | Beginning / first character after indentation / end of the line in the file |
| `gg` / `G` / `G42` | First line / last line / line 42 in the file |
| `f-` / `t-2` | Through the next hyphen / up to the second hyphen. `F` and `T` search backward |
| `;` / `,` | Repeat the last search for a character in its original / opposite direction |
| `qtext` / `Qtext` | Through the entire next / previous literal phrase, ignoring case |

After `q`, typing `t` finds the next *t*. Typing `h` extends the query to *th*. Add `*2` to preview the second occurrence, then press <kbd data-command="movement-accept">Enter</kbd> to accept. `Qth*2` selects through the second preceding *th*. To search for an asterisk, type `\*`, as in `qprice\*2` to find the literal text `price*2`. Use `\\` for a literal backslash. Character finds such as `t-2` can cross paragraph or crumb boundaries.

## Find and replace

In the current manuscript, press <kbd data-command="find-forward">Ctrl+F</kbd> to search forward from the caret or <kbd data-command="find-backward">Ctrl+G</kbd> to search backward. In a plain text search, Pretty Writer™ selects and centers the nearest match as you type. Each additional letter refines the search from the original starting point. <kbd data-command="next-search-match">F3</kbd> repeats the search in the original direction. <kbd data-command="previous-search-match">Shift+F3</kbd> reverses it for one match.

Press <kbd data-command="find-and-replace">Ctrl+H</kbd> to open **Find and Replace**. Press the same shortcut again to switch between **Find** and **Replace with**. Choose **Replace** to change the selected match. To change several matches at once, choose **All…** and review the count and the before-and-after examples. **Cancel** closes the preview without changing the manuscript. **Apply all** makes the changes. One Undo reverses them.

In Writing View, **Apply all** skips matches that cross a table boundary and reports how many it skipped. To change a passage that spans a table and the surrounding text, choose **Format → Pretty Text**, then **Format → Edit Pretty Text**. Find now searches the actual characters, including the table borders. Check the preview before applying the changes.

| Find and Replace controls | Action |
| --- | --- |
| <kbd data-command="find-plain-text">Ctrl+P</kbd> / <kbd data-command="find-regular-expression">Ctrl+R</kbd> / <kbd data-command="go-to-crumb-number">Ctrl+L</kbd> | Find plain text / find a regular expression / go to a line or crumb number |
| <kbd data-command="cw-search-case">Ctrl+M</kbd> / <kbd data-command="cw-search-word">Ctrl+W</kbd> / <kbd data-command="cw-search-wrap">Alt+W</kbd> | Switch **Case**, **Words**, or **Wrap** on or off |
| <kbd data-command="cw-search-recent">Alt+Down</kbd> | Open Recent Searches from the Find panel |
| <kbd data-command="activate-find-field">Enter</kbd> / <kbd data-command="reverse-find-field">Shift+Enter</kbd> in Find | Search in the original / opposite direction |
| <kbd data-command="cw-search-close">Escape</kbd> in Find / <kbd data-command="cancel-writing">Escape</kbd> in the writing area | Close the search bar and clear the text selection |

By default, Find ignores capitalization and **Wrap** is on. A forward search continues from the beginning when it reaches the end. A backward search does the reverse. Select **Case** to distinguish `May` from `may`. Select **Words** to find `may` without also finding `maybe`. Recent searches remember these choices.

A **regular expression** is a pattern that describes the text to find. For example, `“.*”` finds one passage between curly quotation marks on a line. By default, the repeated part matches as little text as possible. Use `(?-U)“.*”` to extend the match through the last closing quote on that line.

To change dates from year-month-day to day/month/year, choose **Regular expression** and enter `(\d{4})-(\d{2})-(\d{2})` in **Find**. The three pairs of parentheses capture the year, month, and day. Enter `\3/\2/\1` in **Replace with** to turn `2026-12-07` into `07/12/2026`. A named group such as `(?<year>\d{4})` can also be reused as `\g<year>`. Check the preview for other dates that match the same pattern.

[Regular expression syntax](https://www.pcre.org/current/doc/html/pcre2syntax.html) · [Guide to writing patterns](https://www.pcre.org/current/doc/html/pcre2pattern.html)

## Characters, Recurring, and spelling

Use **Characters** for people and **Recurring** for other subjects you want to follow through a manuscript. One entry can hold several names for the same person or thing.

Select a word or phrase within one paragraph. Choose **Tools → Add selection as character** (<kbd data-command="add-selection-as-character">Ctrl+Shift+C</kbd>) or **Tools → Add selection as recurring** (<kbd data-command="add-selection-as-recurring">Ctrl+Shift+R</kbd>). Pretty Writer™ reveals the list, selects the entry, and scrolls it to the top without changing the order. You can keep typing in the manuscript. If the name already belongs to an entry, the editor selects that entry.

In Writing View, selecting a bold **Mara Vale** adds the name alone. Selecting `◂Mara Vale▸` in Pretty Text includes the triangles.

**View → Characters** shows or hides the Characters list. It starts hidden in Generic mode and visible in Crumb mode. Each mode remembers your choice. Right-click any entry in Characters or Recurring to edit or delete it, find every occurrence, or insert one of its names at the caret. The menu applies to the entry you clicked, even if a different entry was selected.

**Find a name or insert it.** Press <kbd data-command="search-characters">Ctrl+Shift+1</kbd> to search Characters or <kbd data-command="search-recurring">Ctrl+Shift+2</kbd> to search Recurring. Type part of any name. The first match is highlighted and the other entries stay visible. Use <kbd data-command="panel-up">Up</kbd> and <kbd data-command="panel-down">Down</kbd> to move between matches.

- From the search field or list, press <kbd data-command="terms-find">Enter</kbd> to see passages containing any name in the entry.
- Press <kbd data-command="terms-insert">Ctrl+Enter</kbd>, click the entry, or choose **Insert at caret** from its menu to insert a name. A single name goes straight into the manuscript. For several names, click the one you want or use the arrow keys and <kbd data-command="completion-accept">Enter</kbd>. <kbd data-command="completion-dismiss">Escape</kbd> closes the choice and returns you to the same place.

Finding or inserting clears the list’s search field.

**Manage entries.** In either list, press <kbd data-command="terms-add">Insert</kbd> to add an entry. If you’ve selected text in the document, it appears in the new entry, selected so you can edit or replace it. Otherwise the field opens blank. <kbd data-command="accept-options">Enter</kbd> saves the entry, <kbd data-command="terms-edit">F2</kbd> edits an existing one, and <kbd data-command="terms-remove">Delete</kbd> removes it after confirmation.

On a compact Mac keyboard, <kbd data-command="terms-add">Control+I</kbd> opens Add from either the Characters or Recurring search field or list. **Backspace** (labeled **Delete** on many Macs) removes the selected entry from a list of names, bookmarks, or dictionary words. In a text field it deletes the preceding character.

**Search the navigation panel.** Press <kbd data-command="search-visit-history">Ctrl+Shift+3</kbd> to search **Visit History** or <kbd data-command="search-genres">Ctrl+Shift+4</kbd> to search **Genres** or **Titles**. Choose a visit or title to go to its passage. In **Genres**, press <kbd data-command="append-genre">Enter</kbd> to write the next crumb in the highlighted genre or <kbd data-command="genre-mentions">Ctrl+Enter</kbd> to see every mention of that genre.

In Crumb mode, **Tools → Shuffle genres** gives each open collection its own random order for the session. Filtering, changing tabs, and switching to numerical order and back preserve that order. Clear the option to restore alphabetical order. Select it again for a new shuffle. The numbers in the manuscript stay as written.

In a sidebar, Bookmarks, or the symbol picker, a filled search field shows a **Clear Search** button. From the keyboard, select all (**Ctrl+A**, or **Command+A** on a Mac) and press **Backspace** to clear the field and keep focus there.

**Group alternate names.** Separate names with commas in the Add or Edit dialog. Put double quotes around a name containing a comma. For example, `"Fox, Captain", Red Fox, Captain Fox` gives one character three names. The first determines where the entry appears in alphabetical order. Each group occupies one line in the [Characters or Recurring companion file](#what-travels-with-your-document).

Select **Exclude from autocomplete** to suppress both automatic suggestions and those requested with <kbd data-command="complete-name">F5</kbd> for this entry. You can still find, underline, and insert its names. Spell check still accepts them. This choice travels with the list.

**Complete a name.** Suppose *María* is the only name in your lists that begins with `Mar`. In Writing View, type `Mar` just before a comma. You’ll see `María,` with the caret after the `r`. The two suggested letters, `ía`, appear in the same dim color as a proposed list number. Press <kbd data-command="complete-name">F5</kbd> to accept them. The letters take on the color of your writing and stay in place, even if the name wraps to the next line. One <kbd data-command="undo">Ctrl+Z</kbd> leaves `Mar,`.

To dismiss a suggestion, press <kbd data-command="cancel-writing">Escape</kbd> or move the caret elsewhere. Until you accept the ending, the manuscript still reads `Mar,`. That’s what you’ll find, copy, save, back up, and export. Suggested letters never enter your word count.

By default, automatic suggestions start after three characters. A letter or digit immediately after the caret blocks a suggestion. When several names fit, <kbd data-command="complete-name">F5</kbd> opens a list. Choose with the arrows and <kbd data-command="completion-accept">Enter</kbd>, or dismiss it with <kbd data-command="completion-dismiss">Escape</kbd>.

In **Settings → Terms**, set **Completion** to **Automatic**, **On demand**, or **Off** for each list. Set **Underlining** to **All mentions**, **Current group only**, or **Off** for each list. Both lists share the **Underline color** and **Minimum prefix length**, the number of characters you type before suggestions begin.

**Follow a name.** Put the caret on or immediately after a name. <kbd data-command="previous-mention">F6</kbd> finds the previous mention under any name in the same entry. <kbd data-command="next-mention">Shift+F6</kbd> finds the next. When a name belongs to several entries, you can choose which one to follow.

<kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd> or **Ctrl+click** follows a numbered reference such as `Cranolo 200` in Crumb mode, or goes to the previous mention of a name in either mode. **Ctrl+Shift+click** goes forward. On a Mac, **Command+click** and **Command+Shift+click** also work. Jumps stop at the first or last mention. <kbd data-command="go-back">Alt+Left or F2</kbd> returns you to where you were writing, even if you clicked a word several lines away. <kbd data-command="go-forward">Alt+Right or Shift+F2</kbd> moves forward again.

Names match regardless of capitalization or the use of curly or straight apostrophes. When two names overlap, the longer match wins. If you’ve listed both `Inspector Goose` and `Goose`, “Inspector Goose saluted a goose” has two matches. The results, underlines, and navigation all follow this rule.

Each result shows the matched text in bold in its surrounding passage. Hover over any column in an **Occurrences** row to read its whole paragraph or crumb. The hint wraps to about 70 characters per line and bolds every match for the selected term, including its other names. For a very long paragraph, move the pointer into the hint and scroll to read the rest.

In Crumb mode you can follow or find a genre such as *Night Audit* anywhere it appears. Genres use the underline setting for **Recurring** and stay out of autocomplete.

**Check spelling.** Pretty Writer™ checks American English by default, using Hunspell’s American English dictionary (`en_US`). In Generic mode it checks ordinary prose even when a line resembles a numbered crumb header.

- Press <kbd data-command="correct-word-at-caret">Ctrl+.</kbd> on a flagged word. Choose a correction with the arrows and press **Enter** to replace that occurrence or **Escape** to leave it alone.
- Press <kbd data-command="next-spelling-issue">F8</kbd> to review the next possible mistake. Choose a suggestion or type a correction. You can replace one or all occurrences, ignore the word once or throughout the document, or add it to the manuscript dictionary.
- Press <kbd data-command="add-word-at-caret-to-dictionary">Ctrl+Shift+F8</kbd> on a flagged word to open a confirmation window. Check the spelling. **Add** accepts that spelling throughout this manuscript. **Cancel** or Escape leaves the dictionary unchanged.
- Press <kbd data-command="manuscript-dictionary">Ctrl+Shift+D</kbd> to open **Manuscript Dictionary**. The `.pretty.dictionary.txt` companion file holds one word per line. Matching ignores capitalization.

Spell check accepts complete names in **Characters** and **Recurring**, as well as complete genre names in Crumb mode. To recognize a shorter name on its own, add it as another name in the entry. Straight and curly apostrophes both work in contractions such as `I’m`. Adding `Hedberg` also accepts `Hedberg’s` and `Hedberg's`. Web addresses are skipped. Press <kbd data-command="settings">Ctrl+,</kbd> and use **Writing → Check American English spelling** to switch spell check on or off.

### Links, word selection, and dictionaries

Web addresses appear underlined. **Ctrl+click** opens a link in your browser (**Command+click** also works on a Mac). With the cursor on the address, press <kbd data-command="follow-link-reference-or-mention">Ctrl+Shift+J</kbd>, or choose **Open Link** from the writing area’s context menu. For an address starting with `www.`, Pretty Writer™ supplies `https://`. A sentence-ending comma or period stays in the prose. A closing parenthesis that belongs to the address stays with the link.

Double-click or press <kbd data-command="select-word-at-caret">Ctrl+2</kbd> to select a word. In `notwithstanding—not`, either word can be selected separately, and double-clicking the em dash selects the dash itself. Internal punctuation stays with words such as `O’Brien` and `well-read`.

Press <kbd data-command="offline-thesaurus">F7</kbd> to look up the selection or the word at the cursor in the offline English thesaurus. Scroll through the alternatives by meaning, choose one with the arrow keys, and press <kbd data-command="thesaurusReplace">Enter</kbd> to replace the original wording in one undo step. <kbd data-command="thesaurus-copy">Ctrl+C</kbd> copies the alternative, <kbd data-command="thesaurusQuery">Ctrl+L</kbd> looks up another word, and <kbd data-command="dialog-close">Escape</kbd> closes the window. If you look up another word in the same window, **Replace** still applies to the original passage. Check the wording beside **Replace** first.

Select a phrase or put the cursor on a word. Press <kbd data-command="dictionary">Ctrl+Shift+L, D</kbd> for the dictionary, <kbd data-command="dictionary-synonyms">Ctrl+Shift+L, S</kbd> for the entry’s synonyms, or <kbd data-command="thesaurus">Ctrl+Shift+L, T</kbd> for the thesaurus. Release the first combination before pressing the second key. You can also choose a destination under **Tools → Look Up in Merriam-Webster**. These commands send the selected term to Merriam-Webster. The built-in thesaurus and spelling tools work offline.

## Statistics and daily count

<kbd data-command="manuscript-statistics">Ctrl+Shift+I</kbd> opens **Manuscript Statistics** for the current tab. It shows the number of crumbs or nonblank paragraphs, the total word count, and the average words per crumb or paragraph to two decimal places. <kbd data-command="statistics-copy">Ctrl+C</kbd> copies all three figures with their labels and your usual thousands separators. You can move or resize the window. Pretty Writer™ remembers your choice when you reopen Manuscript Statistics, subject to your desktop’s window placement rules.

In Generic mode, the daily counter shows the change in your word count. Add 100 words and cut 120, and the counter shows −20. In Crumb mode, it counts the new crumbs you wrote today that are still in the manuscript. Pretty Writer™ remembers each manuscript’s count on this computer and starts a new count when the local date changes.

To correct today’s figure, choose **Tools → Set Today’s Count…**, enter a whole number, and press <kbd data-command="set-count">Enter</kbd>. Generic mode accepts negative numbers. **Reset to Zero** enters zero for you to confirm. Further edits, including Undo, count from the figure you set.

## Bookmarks and saves

**Mark a passage.** Press <kbd data-command="add-bookmark">Ctrl+Shift+B</kbd> to bookmark the current line. Choose a category and give the bookmark a name, or press <kbd data-command="bookmark-store">Enter</kbd> to use the next number in the last category. Press <kbd data-command="bookmarks">Alt+B</kbd> (Ctrl+Shift+F7 by default on a Mac) to search your bookmarks as a tree or a list. Each bookmark shows its line number and the crumb title or opening words of the paragraph. A category with one bookmark takes you straight to it.

Insert a paragraph above a bookmarked line 200 and the bookmark moves to 201. Delete the bookmarked line and the bookmark moves to the following line. At the end of the manuscript it moves to the last remaining line, or line 1 in an empty document. Undo and Redo move bookmarks with the edit.

To move a bookmark yourself, place the caret in the new paragraph or crumb, open **Bookmarks**, select the bookmark, and choose **Move**. Its name and category stay the same. Hover over any button for an explanation.

For `Harbor.pretty.txt`, Pretty Writer™ saves bookmarks in `Harbor.pretty.bookmarks.json` beside the manuscript. The surrounding words help locate a bookmarked passage after you edit the manuscript in another program. If those clues disappear, the editor uses the saved line number or the nearest remaining line. **Save As** copies the [companion files](#what-travels-with-your-document) under the new name.

**Save while typing.** A dot before a tab’s name means the manuscript or a companion has unsaved changes. Choose **File → Save** or press <kbd data-command="save">Ctrl+S</kbd> to save now.

Under **Settings → Writing**, **Automatically save local manuscripts** and **Automatically save cloud manuscripts** are both on by default. Each has its own **Save interval (seconds)**, initially 300 seconds (five minutes). The shortest interval is one second for local manuscripts and 60 seconds for cloud manuscripts.

Each manuscript’s interval starts with its first unsaved edit. When a save is due, Pretty Writer™ waits briefly for a pause. If you keep typing, it saves between edits. You can keep working throughout.

For a named manuscript, automatic saves update the file you opened. For an untitled manuscript, they keep a recovery draft on this computer. Use **Save** to choose a permanent name and folder.

**Compare with the original.** By default, **Settings → Writing → Make a backup before editing** creates a dated `.bak` copy beside an existing manuscript when you open it. For a cloud manuscript, Pretty Writer™ asks the drive to copy the version you opened. Look in the provider’s app or website for the dated `.bak` file beside your manuscript. **Open…** lists only manuscripts. The copy used for comparison on this computer lasts only for the editing session.

Check **Cloud details…** if the drive can’t confirm the backup. A startup backup contains the manuscript text. Keep independent copies of any companion files and pictures you need.

Choose **Tools → Compare with startup backup…** to review changed passages. The backup appears on the left and the current manuscript on the right. The comparison is read-only. Use <kbd data-command="backup-next">F3</kbd> and <kbd data-command="backup-previous">Shift+F3</kbd> to move through changes, <kbd data-command="backup-reload">F5</kbd> to refresh the comparison after editing, and <kbd data-command="dialog-close">Escape</kbd> to close it.

**Close a tab, a window, or Pretty Writer™.** If changes are still waiting to be saved, **Unsaved Changes** lists the affected manuscripts.

- **Save and Close** is the default. It saves your latest edits before closing. If you close an untitled tab, choose a filename. If you close a window with **Restore open windows and tabs at startup** on, the dialog lists the untitled manuscripts that will reopen as drafts. If you cancel the filename dialog or a save fails, the manuscript stays open.
- **Discard and Close** discards only changes since the last successful save. **Edits already saved automatically stay in the named manuscript.** A discarded untitled draft will not reopen. If you edit a manuscript after the dialog opens, Pretty Writer™ keeps it open so you can review the new edits.
- **Keep Editing** takes you back to the same place with your selection intact. Pressing **Escape** or closing the dialog does the same.

**If a save fails**, leave the tab open. The warning names the affected file and tells you whether Pretty Writer™ saved a recovery draft. If another process has locked the file, wait for that process to finish and try **Save** again. If you lack permission to write in the folder, use **File → Save As…** to save somewhere you can write. The warning clears when the manuscript saves successfully. A dot on the tab means more edits are waiting to be saved.

**Keep both versions after a local conflict.** If another program changes a manuscript you have open on this computer’s disk, Pretty Writer™ preserves that program’s changes. Choose **File → Save As…** and enter a different filename to keep your edits too.

**After an unexpected exit**, Pretty Writer™ reopens available recovery drafts at startup. Review each recovered draft and choose **File → Save As…** to give it a name.

## About the Author

Alfredo Llaquet-Alsina is a BSD enthusiast and a writer. His literary work is freely available at [www.TheCrumbs.org](https://www.thecrumbs.org/).

## Nerd Section

The [Pretty Text v2 reference](docs/Pretty-Text-Format.txt) gives the exact rules for reading and writing a manuscript. In Pretty Writer™ Help, the link opens the built-in reference. Select **Show Pretty Text source** to see the entire specification in plain text.

The [source for Pretty Writer™ 0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/tree/v0.11.0) includes the editor, tests, and instructions the project uses to build each package. The [maintenance guide](BETTER_AGENTS.md) describes the source files and records design decisions and test results. You can [build the editor yourself](#build-and-run-from-source) or [check a download](#verify-a-download) against the published checksums.

### Source and testing

The C11 code recognizes crumb headers, counts words, and handles files and backups. The C++17 editor uses Qt 6 Widgets. Each open manuscript has its own editing history and save queue. The editor, outline, and document converters share the code that interprets Pretty Text. The [Qt resource list](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/data/prettywriter.qrc) shows which files the build embeds in the program, including this guide, the format reference, the symbol catalog, the artwork, and the license notices.

[The manuscript tests](https://github.com/AlfredoLlaquet/prettywriterapp/tree/v0.11.0/tests/regression) start with ten illustrated manuscripts. Each one exercises a different part of the editor. For instance, the radio play has a cue sheet whose columns depend on spaces. The test copies those five lines and checks every space. It then checks that the caption below the cue sheet stayed out of the copy. After editing each manuscript, the test undoes the changes, saves the manuscript, reopens it, and compares every byte with the original.

Each manuscript also goes through **File → Export…** in all seven formats. The [export test](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/tests/regression/manuscript_copies.py) records which manuscript produced each copy. The [page checks](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/tests/regression/office_copies.py) use LibreOffice Writer for Word and OpenDocument copies and Poppler to render the pages. The [web and text checks](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/tests/regression/web_copies.py) open HTML in Firefox, read Markdown with Pandoc, cmark, and markdown-it, and compare the bytes in the two text formats. The tests check spacing and formatting separately from the 58,415 characters of text.

A PDF can look right and still give you the wrong text when you copy a passage. In eight of the ten test manuscripts, a paragraph continued on the next page and Qt drew a line from the preceding page again above the top margin. The margin hid the ink. A program reading the PDF could still recover both copies of the line. Pretty Writer™ now uses the position of each line to draw it on the correct page. We compared the 52 pages before and after the change. Every rendered pixel and link matched, and the extracted text contained each line once.

The [cloud storage tests](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/tests/qt/test-cloudprovider.cpp) simulate Google Drive and Proton Drive. They count requests when you open, save and reopen a manuscript. They also check startup backups, missing replies, cancellation, delayed uploads and recovery of a manuscript with its pictures and companion files. Google Drive uses `files.copy` and Proton Drive CLI uses `filesystem copy` for the startup backup. The tests use no live accounts.

The [manuscript tests for 0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655805402) passed for all ten test manuscripts and their 70 exports. All 30 original files remained unchanged. We checked Word documents in LibreOffice Writer. We did not test Microsoft Word.

Pretty Writer™ 0.11.0 passed the [installation tests](https://github.com/AlfredoLlaquet/prettywriterapp/actions/runs/52655807465) on FreeBSD 14.4, 14.5 and 15.1, OpenBSD 8.0, Linux with Flatpak, macOS 15 on Intel and Apple silicon, Windows Server 2025 on x64, and Windows 11 on Arm. Windows 10 was not tested. See the [publication record](BETTER_AGENTS.md#0110-publication-record) for exact installer sizes and checksums.

### How the editor works

**Saving while you type.** The first unsaved edit starts the [save interval](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/src/qt/livesaveschedule.h). When the interval expires, the editor checks whether you’ve paused for at least 300 milliseconds. If you keep typing, it waits up to five more seconds for a pause. Between completed edits, the editor takes a copy of the text and the matching companion data. [DocumentStore](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/src/qt/documentstore.cpp) writes that copy in the background. A successful save covers only the revision it wrote. Anything you typed in the meantime still counts as unsaved.

**Text and pictures.** Writing View maps the characters you see to their positions in the manuscript. Mouse clicks, caret movement, selections, input methods, and screen readers use that correspondence. Formatting marks take up no space. A picture occupies one selectable position. Inside a fixed-width block, the editor displays the literal characters. Switching to Pretty Text reveals the underlying manuscript and preserves the same Undo history.

The editor measures the available width in logical pixels after allowing for the window frame, open panels, and scrollbar. It divides any excess over your width limit between the two side margins. The text padding falls inside the limit. The editor uses the same rectangle to draw a picture, select it, and move the caret around it. The gap around a wrapped picture is a percentage of the regular writing font’s height, even beside a title.

**Suggestions and contrast.** To complete a name, the editor adds the proposed ending to a temporary copy of the visible text. Qt’s `QTextLayout` lays out the letters you typed and the proposed ending together, including any line break. The editor dims the ending when it draws the letters. This keeps the letters on the same baseline when you accept a suggestion in a paragraph, a title, or a table cell, including beside a picture.

Suggested endings and list numbers use the same [contrast calculation](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/src/qt/editorcolors.h). Against the paper at the caret, the theme’s suggestion color must reach 4.5:1 and stay at or below 85% of the regular text contrast. Otherwise the editor blends the text color with the paper color, aiming two-thirds of the way from 1:1 to the regular text contrast. At 6:1 or above for regular text, the minimum for a suggestion is 4.5:1. The link to TheCrumbs.org uses the same text color as the rest of the status bar. It gains an underline only when you point to it. A border shows keyboard focus.

**Fonts in exported documents.** Pretty Text records title levels and emphasis. Your account settings supply the writing and title fonts. The converters use those fonts in either view. DOCX and ODT record the font families in the document, and HTML declares them for the body and headings. PDF export checks whether the writing font and the font faces used in titles permit embedding and subsetting. Subsetting means including only the characters the document uses.

**Commands.** The menu bar, shortcuts, right-click menu, and [Command Palette](#command-palette) share a list of commands. For example, **Copy paragraph** and **Copy crumb** both use the identifier `copy-crumb`. The palette saves identifiers under `commands/recent` in your account’s `settings.ini`. With the search field empty, it shows up to ten recent commands that work at the current position. During a search, available commands come first. Within each group, exact names come before matches at the beginning of words, then matches inside words. The full menu path and command name break ties.

### Runtime dependencies and platform support

Qt 6 provides the windows, text layout, networking, and XML support. KDE Syntax Highlighting supplies the language definitions for fixed-width blocks. GLib and GIO handle file operations and most character conversions. Pretty Writer™ supplies its own MacRoman table because some systems reject the name and others disagree about two characters. The tests compare the encoded bytes with Python’s `mac_roman` table. Pretty Writer™ itself needs no Python installation for the conversion. The editor uses libarchive to read and write document archives. Hunspell checks American English spelling. The built-in MyThes reader looks up words in the English thesaurus. Both word tools work offline once their data files are installed.

| Package | Expected compatibility | How Pretty Writer™ reads text from a PDF |
| --- | --- | --- |
| FreeBSD | amd64, starting at 14.4 in the 14.x series and 15.1 in the 15.x series | The `pdftotext` program from `poppler-utils` |
| OpenBSD | 8.0 on amd64, built with the OpenBSD ports infrastructure | The `pdftotext` program from `poppler-utils` |
| Linux | x86_64 with Flatpak and the KDE 6.11 runtime | The Flatpak includes `pdftotext` |
| macOS | macOS 15 or later on Apple silicon or Intel | Apple’s PDFKit framework |
| Windows | Windows 10 version 1903 or later and Windows 11 on x64, including x64 emulation on Windows 11 on Arm | The separate `prettywriter-pdftext.exe` program uses Poppler |

FreeBSD’s package manager installs the spelling dictionary and thesaurus. The OpenBSD, Linux, macOS, and Windows packages include both. On FreeBSD and Linux, the editor can use Wayland or X11. The Linux application ID is `org.thecrumbs.PrettyWriter`. For scripts and symbols that appear as empty boxes, install a font that contains the missing characters.

### Plain text file format

Pretty Writer™ saves both Generic and Crumb manuscripts as **UTF-8 without a byte order mark**. Accents, curly quotes, and symbols such as ♫ are part of the text. If a manuscript starts with a UTF-8 byte order mark, the editor leaves it out when saving. With **Make a backup before editing** enabled, the startup backup retains the original bytes, including that mark.

A physical line ends at a line break in the file or at the end of the file. The first physical line determines the mode. A `//` outside a web address selects Crumb mode. A blank first line or a line containing only `https://www.thecrumbs.org/` selects Generic mode. To open a collection that starts with `Crumb 1:` in Crumb mode, put the collection title and `//` before that header. The mode shown in the status bar changes as you edit the first line.

An ordinary paragraph or a crumb occupies one physical line. A table row can occupy several lines, plus the lines for its borders. Wrapping a line on screen leaves the file unchanged. Blank lines survive at the beginning, in the middle, and at the end. An empty manuscript saves as an empty file. The last line can end with or without a line break. The [storage code](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/src/storage.c) keeps track of individual line endings so it can preserve a mixture of line feeds, carriage returns, and carriage return–line feed pairs where possible.

Each boundary of a fixed-width block occupies exactly 100 Unicode code points and starts with an ordinary space. A labeled opening begins with a space, a heavy stroke, and a language name in square brackets. The name can contain 1 to 95 code points. The [Pretty Text v2 reference](docs/Pretty-Text-Format.txt) gives the exact padding. Count code points for a block boundary and display columns for a table. A combining accent, for example, adds a code point without necessarily adding a column.

Normally, a closing line matches the most recent unmatched opening. Everything inside a matched outer pair is literal text, including any examples of inner blocks. If a line in the example would change which boundaries match, the editor can put `@block-lines=N` immediately before the opening. The count is valid only when the closing line follows exactly `N` physical lines of content. An empty block has zero lines of content. A single blank line counts as one. An invalid count is ordinary text. The editor updates the count and the body in the same Undo step.

### Reproducing word counts

To count a saved collection named `Crumbs.txt`, open a terminal in its folder on FreeBSD, Linux, or macOS and run the following command.

~~~sh
sed -e '1s@//@ @' -e 's/—/ /g' -e 's@ / @ @g' Crumbs.txt | wc -w
~~~

On the first line, `sed` replaces the first literal `//` with a space. On every line it replaces each em dash with a space, then replaces each nonoverlapping sequence of a space, a slash, and a space with one space. Finally, `wc -w` counts the words. The whole collection includes its title. To count the first crumb alone, start at its header, omit the collection title and separator, and apply only the last two substitutions.

The [word counter](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/src/crumb.c) follows the platform’s rules for whitespace. FreeBSD and macOS examine the remaining UTF-8 bytes individually. On Linux with glibc and a UTF-8 locale, the counter examines whole characters and follows GNU `wc` rules. Windows uses the FreeBSD 15 `C.UTF-8` rules regardless of the display language. Unusual Unicode characters can therefore produce different totals. When [counting words in Generic mode](#how-words-are-counted), the editor also recognizes titles, dividers, block boundaries, and table cells. Counting the raw file with `wc` includes formatting that the editor leaves out.

### Build and run from source

Install Git and the tools listed for [FreeBSD](#build-on-freebsd), [OpenBSD](#build-on-openbsd), [Linux](#build-on-linux), [macOS](#build-on-macos), or [Windows](#build-on-windows). Then open a terminal as your regular account in the folder where you keep source code. On Windows, use the **MSYS2 UCRT64** terminal. These commands get the [0.11.0 release](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0) and enter its source folder.

~~~sh
git clone --branch v0.11.0 --depth 1 https://github.com/AlfredoLlaquet/prettywriterapp.git prettywriterapp-0.11.0
cd prettywriterapp-0.11.0
~~~

Git may say that you have a *detached HEAD*. That means the checkout is fixed at the release tag. To build a later release, use its tag and a new folder name in the commands above. Follow the build instructions in that release’s README.

The [CMake build](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/CMakeLists.txt) requires CMake 3.21 or later, a C11 compiler, a C++17 compiler, Qt 6.4 or later in the Qt 6 series, and KDE Frameworks 6 Syntax Highlighting built for a compatible Qt version. Run the build commands in the folder containing `CMakeLists.txt`. On FreeBSD and Linux, the [Makefile](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/Makefile) also works with FreeBSD make and GNU make.

Run the tests from a desktop session where test windows can receive keyboard focus. Save anything you need from the clipboard first, since the tests replace its contents. Run each command in order and check for errors before continuing.

With testing enabled, CTest runs the native test programs. On BSD and Linux it also runs a Python script that checks imported and exported documents. The script needs Python 3, DejaVu Sans and DejaVu Serif, and Poppler’s `pdftotext` and `pdftohtml`. The `--output-on-failure` option prints the output of any test that fails. The alternative `make check` runs the native tests and builds the program the Python script uses. To run the format checks after `make check`, use `python3 tests/regression/formats.py ./tests/qt/test-formats-regression build/format-evidence`.

The [smoke test](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/src/qt/packagesmoke.cpp) opens a window and uses temporary files. It checks Help, artwork, licenses, the symbol catalog, syntax highlighting, spelling, and the thesaurus. It also opens Statistics and the keyboard shortcut list, saves a recovered draft, checks the MacRoman bytes for `Café` in both text formats, copies a block, exports and reads a PDF, opens a manuscript named `Capítol 風.txt`, compares a backup byte for byte, and checks saved text and companion files. On macOS and Windows it also checks for JPEG, GIF, and HTTPS support. A successful test exits with status zero. Running the program without `--smoke-test` opens the editor for writing.

#### Build on FreeBSD

On FreeBSD, the base system supplies the compilers, make, and libarchive. Install the remaining tools, libraries, dictionaries, and fonts as root.

~~~sh
pkg install git cmake ninja pkgconf python3 glib qt6-base qt6-wayland kf6-syntax-highlighting \
  hunspell en-hunspell en-mythes poppler-utils dejavu noto-emoji
~~~

Using your regular account, [get the release source](#build-and-run-from-source) and run these commands in the source folder.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/prettywriter --version
./build/prettywriter --smoke-test
./build/prettywriter
~~~

For a personal installation, run `cmake --install build --prefix "$HOME/.local"` and start `"$HOME/.local/bin/prettywriter"`. For a system-wide installation, run `cmake --install build --prefix /usr/local` as root. Keep a manual installation separate from any copy managed by `pkg`.

To make a native package on amd64, run `python3 packaging/unix/build.py --build-dir build packages`. The [package builder](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/packaging/unix/build.py) selects FreeBSD 14 or 15 from the host system, checks the executable’s version, and writes the package to `packages`.

With base make, run `make`, `make check`, and `./prettywriter` in the source folder. Use `make install PREFIX="$HOME/.local"` for a personal installation or `make install` as root for a system-wide installation.

#### Build on OpenBSD

On OpenBSD 8.0, make sure the base system, compiler tools, and X Window System sets are installed. Install these packages as root.

~~~sh
pkg_add git cmake-core ninja qt6-qtbase kf6-syntax-highlighting glib2 libarchive hunspell poppler-utils python3
~~~

Using your regular account, [get the release source](#build-and-run-from-source). In the source folder, use the following commands to locate Qt, build the editor, and install it under your home directory. Like the OpenBSD port, this build omits the test programs. The editor itself includes the smoke test.

~~~sh
qt_dir=$(pkg_info -L qt6-qtbase | sed -n 's|/Qt6Config\.cmake$||p' | head -n 1)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DQt6_DIR="$qt_dir" -DBUILD_TESTING=OFF
cmake --build build --parallel 2
cmake --install build --prefix "$HOME/.local"
~~~

The following commands download the American English dictionary and thesaurus, check their SHA-256 values, and install the data and notices beside your personal copy.

~~~sh
python3 packaging/shared/stage.py --destination build/word-data
install -d "$HOME/.local/share/prettywriter" "$HOME/.local/share/doc/prettywriter/third-party"
cp -R build/word-data/dictionaries build/word-data/thesaurus "$HOME/.local/share/prettywriter/"
cp -R build/word-data/third-party/MyThes build/word-data/third-party/SCOWL "$HOME/.local/share/doc/prettywriter/third-party/"
"$HOME/.local/bin/prettywriter" --smoke-test
"$HOME/.local/bin/prettywriter"
~~~

To build a package with the OpenBSD ports infrastructure, use the [port supplied with 0.11.0](https://github.com/AlfredoLlaquet/prettywriterapp/tree/v0.11.0/packaging/openbsd/port) and a matching OpenBSD 8.0 ports tree. The [package build](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/.github/workflows/openbsd.yml) verifies `ports.tar.gz` against the signed `SHA256.sig` using the OpenBSD 8.0 base key. It puts the port in `/usr/ports/mystuff/editors/prettywriter` and places [prettywriter-0.11.0.tar.xz](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/prettywriter-0.11.0.tar.xz) in `/usr/ports/distfiles`. That archive includes the dictionary and thesaurus. In the port directory, `make package` builds the package and `make show=PKGFILE` prints its path.

#### Build on Linux

On Debian 13, install the build tools, Qt platform plugins, dictionaries, fonts, and PDF utilities as root. Other distributions use different package names.

~~~sh
apt-get update
apt-get install git ca-certificates build-essential cmake ninja-build pkgconf python3 qt6-base-dev qt6-qpa-plugins qt6-wayland \
  libkf6syntaxhighlighting-dev libglib2.0-dev libarchive-dev libhunspell-dev hunspell-en-us mythes-en-us \
  poppler-utils libxcb-cursor0 fonts-dejavu-core fonts-noto-core fonts-noto-color-emoji
~~~

Using your regular account, [get the release source](#build-and-run-from-source) and run these commands in the source folder. This installs the native editor for your account.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
cmake --install build --prefix "$HOME/.local"
"$HOME/.local/bin/prettywriter" --smoke-test
"$HOME/.local/bin/prettywriter"
~~~

To build the Linux Flatpak on x86_64, install `flatpak`, `flatpak-builder`, `ostree`, and `xz-utils` as well. From the Git checkout, run the following as your regular account.

~~~sh
flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
flatpak install --user flathub org.kde.Platform//6.11 org.kde.Sdk//6.11
bash packaging/flatpak/build.sh "$PWD/../prettywriter-packages"
~~~

The [Flatpak build script](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/packaging/flatpak/build.sh) takes the source from the checked-out Git commit. Uncommitted changes stay out of the bundle. Look in `prettywriter-packages` beside the source folder for `PrettyWriter-0.11.0-Linux-x86_64.flatpak` and the matching source archive.

#### Build on macOS

Use a native Terminal session on an Apple silicon or Intel Mac running macOS 15 or later. Install the Xcode Command Line Tools with `xcode-select --install` if needed. With Homebrew available, install the build tools and libraries.

~~~sh
brew install cmake ninja pkgconf glib hunspell libarchive python@3.12
~~~

[Get the release source](#build-and-run-from-source). In the source folder, create a Python environment for the Qt installer. These commands download Qt 6.8.3 and build KDE Syntax Highlighting 6.13.0 against that copy of Qt.

~~~sh
"$(brew --prefix python@3.12)/bin/python3.12" -m venv build/aqt
build/aqt/bin/python -m pip install 'aqtinstall==3.3.0'
build/aqt/bin/aqt install-qt mac desktop 6.8.3 clang_64 --archives qtbase --outputdir "$PWD/build/Qt"
qt="$PWD/build/Qt/6.8.3/macos"
build/aqt/bin/python packaging/macos/highlighting.py "$qt" "$PWD/build"
~~~

In the same Terminal window, build the editor for your Mac’s processor. The app goes in `build/installed`.

~~~sh
archive=$(brew --prefix libarchive)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$qt;$PWD/build/kde" \
  -DLibArchive_INCLUDE_DIR="$archive/include" -DLibArchive_LIBRARY="$archive/lib/libarchive.dylib" \
  -DCMAKE_OSX_ARCHITECTURES="$(uname -m)" -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0
cmake --build build --parallel 2
cmake --install build --prefix "$PWD/build/installed"
~~~

Still in that window, copy the required libraries, Qt plugins, and dictionaries into the app. Sign the local copy, verify it, run the tests, and open the editor.

~~~sh
app="$PWD/build/installed/Pretty Writer™.app"
resources="$app/Contents/Resources"
build/aqt/bin/python packaging/macos/bundle.py prepare "$app" "$qt" "$PWD/build/brew-runtime.txt" "$PWD/build/kde/lib/libKF6SyntaxHighlighting.6.dylib"
build/aqt/bin/python packaging/shared/stage.py --destination "$resources"
build/aqt/bin/python packaging/macos/bundle.py sign "$app"
build/aqt/bin/python packaging/macos/bundle.py verify "$app" "$(uname -m)"
LC_ALL=en_US.UTF-8 DICPATH="$resources/dictionaries" PRETTYWRITER_THESAURUS_DIR="$resources/thesaurus" \
  QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
"$app/Contents/MacOS/Pretty Writer™" --smoke-test
open "$app"
~~~

The [macOS release build](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/.github/workflows/macos.yml) builds each architecture separately, combines both in a universal app, and makes a disk image. The local commands above produce a single native app with an ad hoc signature. On Intel, Homebrew may have to compile some dependencies. The release workflow uses [a snapshot with prebuilt Intel packages](https://github.com/Homebrew/homebrew-core/commit/45664e46330aca20130f0859d9909dec26ae9ae3) on a fresh build machine.

#### Build on Windows

Open an up-to-date **MSYS2 UCRT64** terminal. Install Git and the 64-bit build tools and libraries. The shell expands the names in braces into individual package names.

~~~sh
pacman -S --needed git \
  mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,qt6-base,syntax-highlighting,glib2,libarchive,poppler,poppler-data,hunspell,python}
~~~

[Get the release source](#build-and-run-from-source) in that terminal. In the source folder, build the editor, its PDF reader, and the tests. The following commands assemble a local copy in `build/stage`, including the libraries, Qt plugins, Poppler data, and American English dictionaries.

~~~sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
cmake --install build --prefix "$(cygpath -m "$PWD/build/stage")"
python packaging/windows/deploy.py build/stage "$(cygpath -m "$MINGW_PREFIX")"
python packaging/shared/stage.py --destination build/stage
~~~

The tests run from `build`, so give them the paths to the dictionaries in `build/stage`. Run these commands in the same UCRT64 terminal.

~~~sh
export DICPATH="$(cygpath -m "$PWD/build/stage/dictionaries")"
export PRETTYWRITER_THESAURUS_DIR="$(cygpath -m "$PWD/build/stage/thesaurus")"
QT_QPA_PLATFORM=windows QT_FORCE_STDERR_LOGGING=1 ctest --test-dir build --output-on-failure
./build/stage/prettywriter.exe --smoke-test
./build/stage/prettywriter.exe
~~~

Keep the contents of `build/stage` together. The [Windows release build](https://github.com/AlfredoLlaquet/prettywriterapp/blob/v0.11.0/.github/workflows/windows.yml) also collects the corresponding library sources and licenses and uses Inno Setup to create the per-account installer.

### Verify a download

Download [SHA256SUMS](https://github.com/AlfredoLlaquet/prettywriterapp/releases/download/v0.11.0/SHA256SUMS) and the package you want from the [same release](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0). Keep the original filenames. Before installing, open `SHA256SUMS` in a text editor. Find the line ending with the exact name of your download. The 64 characters at the start of that line are the expected SHA-256 checksum.

Open a terminal in the download folder. On Windows, open PowerShell there. Run the command for your download. For a newer release, get `SHA256SUMS` from that release and substitute the complete name of the file you downloaded in the command below.

| Download | Command |
| --- | --- |
| FreeBSD 14.x | `sha256 -q prettywriter-0.11.0-FreeBSD-14-amd64.pkg` |
| FreeBSD 15.x | `sha256 -q prettywriter-0.11.0-FreeBSD-15-amd64.pkg` |
| OpenBSD 8.0 | `sha256 -q prettywriter-0.11.0.tgz` |
| Linux | `sha256sum PrettyWriter-0.11.0-Linux-x86_64.flatpak` |
| macOS | `shasum -a 256 PrettyWriter-0.11.0-macOS-Universal.dmg` |
| Windows | `(Get-FileHash -Algorithm SHA256 .\PrettyWriter-0.11.0-Windows-x64-Setup.exe).Hash` |

Copy the 64-character checksum from the terminal. In your text editor, turn off **Match case** and use **Find** to search `SHA256SUMS` for the whole checksum. The match must be on the line for your download. If the filename is missing from the list or the values differ, **do not install the download**. Download the package and checksum list again from the same release and repeat the check.

With the [GitHub command-line program](https://cli.github.com/manual/gh_attestation_verify) installed, you can also check whether GitHub’s signed build record for this repository covers your copy of `SHA256SUMS`. Run the following in the folder containing the checksum list.

~~~sh
gh attestation verify SHA256SUMS --repo AlfredoLlaquet/prettywriterapp
~~~

On FreeBSD, `pkg info prettywriter` shows the installed package details. Run `pkg query '%At %Av' prettywriter` to see the source commit recorded by the release build. Run `pkg check -s prettywriter` to compare the installed files with the checksums in the local package database.

### License and warranty

The [GNU General Public License, version 3 only](LICENSE) (GPL-3.0-only) covers the original Pretty Writer™ software and its documentation. The [Pretty Text v2 specification](docs/Pretty-Text-Format.txt) and its examples are licensed under Creative Commons Attribution 4.0 International (CC BY 4.0). The BSD first badge carries its own CC0 dedication. You retain the rights to your writing.

**Disclaimer of warranty and liability**

Pretty Writer™ is provided free of charge, as is, without warranty of any kind. The software may contain defects that result in data loss, file corruption, or other damage. Users are responsible for maintaining independent backups of their manuscripts. To the fullest extent permitted by applicable law, the copyright holder accepts no liability for damages arising from the use of Pretty Writer™.

**Pretty Writer™**\
Copyright © 2026 Alfredo Llaquet-Alsina.

The software license does not grant permission to use the Pretty Writer™ name or logo as branding for derivative products. All trademark rights are reserved to the extent permitted by law.

### Licenses and credits

**Help → Licenses** opens the component list, project license, format license, and notices for the artwork, Unicode data, and MyThes reader. Choose **View License** in **About Pretty Writer™** for the full software license. The About command is in the **Help** menu on BSD, Linux, and Windows and in the **Pretty Writer™** menu on macOS. Both the notices and the license are available offline.

The FreeBSD and OpenBSD packages install the project notices in `/usr/local/share/doc/prettywriter`. The Flatpak keeps them in `/app/share/doc/prettywriter` inside the application’s sandbox. On Windows, look beside `prettywriter.exe`. On macOS, look in `Pretty Writer™.app/Contents/Resources`. The [third-party notices](NOTICE.md) identify the components and their licenses. The [0.11.0 release](https://github.com/AlfredoLlaquet/prettywriterapp/releases/tag/v0.11.0) lists the matching source archives. For an archive split into numbered parts, check each part against `SHA256SUMS` and join the parts in numerical order before unpacking.
